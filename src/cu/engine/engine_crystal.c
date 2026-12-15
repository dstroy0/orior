// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_crystal.c: one crystal by its path: a source ingested into it, its load, its view, and its parent written
// again. The engine's set calls name a crystal by its set and its sample; arto names it by a path of its own. Both
// run these. One body thus writes, checks and reads a crystal
#include "../../../includes/platform/platform.h"
#include "engine_crystal.h"
#include "memoria_operor/memoria_operor.h"

int entry_crystal_ingest(const EntryCrystalIngest *ingest)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    record->placed = 1ULL;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    unsigned long long lane_offset = 0ULL;
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = sizeof(parent), .val = 0);
    EngineSourceRequest source;
    source.path = ingest->source;
    source.member = ingest->member;
    source.axes = ingest->axes;
    source.channel = ingest->channel;
    source.side = &side;
    source.lane_offset = &lane_offset;
    source.parent = &parent;
    source.error = error;
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *host_lanes = NULL;
    char construction[ENTRY_PATH_CAPACITY];
    int ok = ENGINE_CHECK(engine_source_read(&source, extent, &host_lanes) == 0L, ingest->source, error,
                          ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(krep_construction_path(construction, sizeof(construction), ingest->crystal) != 0,
                          ingest->crystal, error, ENGINE_ERROR_REQUEST);
    side.lane_offset = lane_offset;
    source.side = NULL;
    record->source_read = ok ? 1ULL : 0ULL;
    const unsigned long long lanes = ok ? entry_lanes(extent) : 0ULL;
    ok = ok && ENGINE_CHECK(lanes != 0ULL, extent, error, ENGINE_ERROR_REQUEST);

    EngineStream written;
    unsigned int floors = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = sizeof(written), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
    ok = ok &&
         (entry_iapx_encode(host_lanes, extent, entry_parent_planes(parent.element), &written, &floors, error) != 0);
    written.lane_offset = lane_offset;
    written.leaves = side.leaves;
    written.parent = parent;
    ok = ok && entry_seal_make(host_lanes, &written, &side, &seal, error);
    // A construction set left at the path by an earlier crystal would sit beside this one, and fail against its seal.
    // The ingest thus takes it away before it writes the pair
    if (ok)
    {
        (void)platform_file_removed(construction);
    }
    const KrepCrystalRequest write = {ingest->crystal, &written, &seal, error};
    ok = ok && (krep_crystal_write(&write) != 0) &&
         ((side.leaves == 0ULL) || (krep_construction_write(construction, &side, error) != 0));
    record->crystal_written = ok ? 1ULL : 0ULL;

    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
    EngineSideBytes back;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back, .bytes = sizeof(back), .val = 0);
    EngineSeal back_seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back_seal, .bytes = sizeof(back_seal), .val = 0);
    unsigned long long pixels_differ = 0ULL;
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_cleared(lanes, sizeof(unsigned short), platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY)
           : NULL;
    ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE);
    const KrepCrystalRequest read = {ingest->crystal, &file, &back_seal, error};
    ok = ok && krep_crystal_read(&read) &&
         ((file.leaves == 0ULL) || (krep_construction_read(construction, file.leaves, &back, error) != 0)) &&
         ENGINE_CHECK((EMBED_CALL(memor.cmp, MemoriaCfg, .src = file.extent, .other = extent,
                                  .bytes = sizeof(extent)) == 0) &&
                          (file.chunks == written.chunks) && (file.bits == written.bits) &&
                          (file.lane_offset == written.lane_offset) && (file.leaves == written.leaves) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file.parent, .other = &written.parent,
                                      .bytes = sizeof(file.parent)) == 0) &&
                          entry_signum_same(&back_seal.roots[ENGINE_SEAL_SAMPLE], &seal.roots[ENGINE_SEAL_SAMPLE]),
                      &file, error, ENGINE_ERROR_LOGIC) &&
         entry_crystal_verify(&file, &back, &back_seal, host_lanes, rebuilt, record, error) &&
         ENGINE_CHECK(entry_side_same(&back, &side), &back, error, ENGINE_ERROR_LOGIC);
    krep_crystal_release(&file);
    krep_side_release(&back);
    krep_seal_release(&back_seal);
    // The crystal read back from disk and rebuilt, against the lanes the source gave. The code counts the pixels
    // only where the two are not one block of bytes
    if (ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_lanes, .other = rebuilt,
                          .bytes = (size_t)lanes * sizeof(unsigned short)) != 0))
    {
        for (size_t pixel = 0u; pixel < (size_t)lanes; pixel += 1u)
        {
            pixels_differ += (host_lanes[pixel] != rebuilt[pixel]) ? 1ULL : 0ULL;
        }
    }
    ok = ok && ENGINE_CHECK(pixels_differ == 0ULL, &pixels_differ, error, ENGINE_ERROR_LOGIC);
    // Where the parent's format has a bridge, the ingest writes the parent again from the crystal read back. Each
    // member's bytes and CRC-32 must be the source's. A crystal stays only where its parent comes back byte for byte
    if (ok && entry_parent_bridged(&written.parent, &side))
    {
        const unsigned long long element_bytes = KREP_PARENT_ELEMENT_BYTES(written.parent.element);
        const unsigned long long count = lanes / entry_parent_planes(written.parent.element);
        unsigned char *const elements = (unsigned char *)platform_cell_taken(
            (size_t)(count * element_bytes) + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = ENGINE_CHECK(elements != NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
             entry_parent_elements(rebuilt, &written, elements, count * element_bytes, error) &&
             entry_parent_members(&written.parent, &side, elements, count, NULL, NULL, error);
        record->parent_members = ok ? side.leaves : 0ULL;
        platform_cell_released(elements, platform_place_g_program_owner);
    }
    // the rebuilt lanes go back first: they lie above the source lanes on the temporary tier, and a release at
    // the top trims the tier
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    platform_cell_released(host_lanes, platform_place_g_program_owner);
    record->floors = floors;
    record->crystal_bytes = krep_crystal_bytes(&written, &seal);
    record->construction_bytes = krep_construction_bytes(&side);
    record->raw_bytes = lanes * 2ULL;
    record->root = seal.roots[ENGINE_SEAL_SAMPLE];
    record->pixels_differ = pixels_differ;
    krep_side_release(&side);
    krep_seal_release(&seal);
    if (ok == 0)
    {
        (void)platform_file_removed(ingest->crystal);
        (void)platform_file_removed(construction);
        return 0;
    }
    record->sealed = 1ULL;
    return 1;
}

int entry_crystal_loaded(const char *crystal, EngineStream *head, unsigned short **volume, EngineSignum *root,
                         EngineSideBytes *side, EngineSampleRecord *record, EngineError *error)
{
    *volume = NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = root, .bytes = sizeof(*root), .val = 0);
    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
    EngineSideBytes read_side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read_side, .bytes = sizeof(read_side), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
    const KrepCrystalRequest read = {crystal, &file, &seal, error};
    char construction[ENTRY_PATH_CAPACITY];
    int ok = krep_crystal_read(&read);
    // a caller that asks for the members reads the construction set too, and the seal checks it with the crystal
    ok = ok && ((side == NULL) || (file.leaves == 0ULL) ||
                (ENGINE_CHECK(krep_construction_path(construction, sizeof(construction), crystal) != 0, crystal, error,
                              ENGINE_ERROR_REQUEST) &&
                 (krep_construction_read(construction, file.leaves, &read_side, error) != 0)));
    const unsigned long long lanes = ok ? entry_lanes(file.extent) : 0ULL;
    unsigned short *const rebuilt = ok ? (unsigned short *)platform_cell_taken((size_t)lanes * sizeof(unsigned short),
                                                                               platform_place_g_program_owner, 0)
                                       : NULL;
    ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         entry_crystal_verify(&file, (side != NULL) ? &read_side : NULL, &seal, NULL, rebuilt, record, error);
    // the release takes the stream's offsets and bytes and sets them to NULL, and so the head keeps the words alone
    krep_crystal_release(&file);
    krep_seal_release(&seal);
    if (ok == 0)
    {
        platform_cell_released(rebuilt, platform_place_g_program_owner);
        krep_side_release(&read_side);
        return 0;
    }
    *head = file;
    *volume = rebuilt;
    *root = record->root;
    if (side != NULL)
    {
        *side = read_side;
        side->lane_offset = file.lane_offset;
    }
    return 1;
}

void engine_side_release(EngineSideBytes *side)
{
    krep_side_release(side);
}

void engine_view_release(EngineView *view)
{
    if (view == NULL)
    {
        return;
    }
    platform_cell_released(view->elements, platform_place_g_program_owner);
    engine_side_release(&view->side);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = sizeof(*view), .val = 0);
}

int entry_view_opened(const char *crystal, EngineView *view, EngineSampleRecord *record, int *loaded,
                      EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = sizeof(*view), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
    unsigned short *lanes = NULL;
    int placed[4];
    *loaded = entry_crystal_loaded(crystal, &head, &lanes, &view->root, &view->side, record, error);
    int ok = *loaded && entry_parent_shape(&head, &view->rank, view->sizes, view->axes, placed, error);
    view->parent = head.parent;
    view->element_bytes = KREP_PARENT_ELEMENT_BYTES(head.parent.element);
    view->element_type = (EngineElementType)KREP_PARENT_ELEMENT_TYPE(head.parent.element);
    view->count = ok ? (entry_lanes(head.extent) / entry_parent_planes(head.parent.element)) : 0ULL;
    const unsigned long long bytes = view->count * view->element_bytes;
    view->elements =
        ok ? (unsigned char *)platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(view->elements != NULL, &view->elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_parent_elements(lanes, &head, view->elements, bytes, error);
    platform_cell_released(lanes, platform_place_g_program_owner);
    if (ok == 0)
    {
        engine_view_release(view);
    }
    return ok;
}

typedef struct
{
    const char *folder;
    EngineError *error;
} EntryParentFolder;

// 1 where a member's name stays under the folder. No name from a crystal may write outside it. The call thus refuses a
// name that starts at a root or a drive, or that has a part ".."
static int entry_member_name_kept(const char *name, unsigned long long length)
{
    int kept = (length != 0ULL) && (name[0] != '/') && (name[0] != '\\');
    unsigned long long part = 0ULL;
    for (unsigned long long at = 0ULL; kept && (at <= length); at += 1ULL)
    {
        const int end = (at == length) || (name[at] == '/') || (name[at] == '\\');
        kept = (at == length) || ((name[at] != ':') && (name[at] != '\0'));
        kept = kept && !(end && ((at - part) == 2ULL) && (name[part] == '.') && (name[part + 1ULL] == '.'));
        part = end ? (at + 1ULL) : part;
    }
    return kept;
}

// The path of a member under the folder into `path`, its folders made. 1, or 0 with the error set
static int entry_member_placed(const EntryParentFolder *folder, const char *name, unsigned long long name_length,
                               char *path, size_t capacity)
{
    VerbaLinea line = mmgr_line_over(path, capacity);
    mmgr_line_put(&line, folder->folder);
    mmgr_line_ch(&line, '/');
    for (unsigned long long at = 0ULL; at < name_length; at += 1ULL)
    {
        mmgr_line_ch(&line, name[at]);
    }
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    unsigned int made = 0u;
    return ENGINE_CHECK(entry_member_name_kept(name, name_length) && formed, name, folder->error,
                        ENGINE_ERROR_REQUEST) &&
           ENGINE_IO(entry_directories_make(path, 0, &made) != 0, path, folder->error);
}

static int entry_member_filed(void *context, const char *name, unsigned long long name_length,
                              const unsigned char *bytes, unsigned long long count)
{
    const EntryParentFolder *const folder = (const EntryParentFolder *)context;
    char path[ENTRY_PATH_CAPACITY];
    return entry_member_placed(folder, name, name_length, path, sizeof(path)) &&
           ENGINE_IO(platform_file_written(path, bytes, count) != 0, path, folder->error);
}

int entry_parent_filed(const EngineView *view, const char *folder, EngineError *error)
{
    EntryParentFolder filed = {folder, error};
    return entry_parent_members(&view->parent, &view->side, view->elements, view->count, entry_member_filed, &filed,
                                error);
}

int entry_shard_images(const char *source, unsigned long long *count, EngineError *error)
{
    *count = 0ULL;
    const int fits = entry_ends(source, ".fits") || entry_ends(source, ".fit") || entry_ends(source, ".fts");
    const FitsImagesRequest images = {source, entry_ingest_tools(), NULL, 0ULL, count, error};
    return !fits || (fits_images(&images) == 0L);
}

int entry_is_shard(const char *path)
{
    KrepFileRead read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = sizeof(read), .val = 0);
    unsigned int format = 0u;
    const int shard = (krep_file_taken(&read, path) != 0) && (krep_head_read(&read, KREP_TYPE_SHARD) != 0) &&
                      (krep_limbs_read(&read, &format, 1u) != 0) && (format == KSH_FORMAT_PARTS);
    krep_file_given(&read);
    return shard;
}

// The crystal of the image unit at `place` of the shard's parent. The call codes it, seals it against the parent's
// construction set and puts it in a cell of its own as the shard keeps it. It then reads the crystal from that cell,
// rebuilds it against the image, and puts it on the shard after the parts before it. `part_bytes` and `part_crc` take
// its bytes and their CRC-32, which the read back checks. Its elements go to the parent's writer. The crystal's cell
// and the image's lanes and elements go back before the next image
static int entry_shard_crystal(const EntryCrystalIngest *ingest, unsigned long long place, const EngineSideBytes *side,
                               FitsShardWriter *writer, unsigned long long *part_bytes, unsigned long long *part_crc,
                               EngineSignum *root, unsigned long long *raw_bytes)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    char member[32];
    VerbaLinea named = mmgr_line_over(member, sizeof(member));
    mmgr_line_decimal(&named, place, 1u);
    const int formed = mmgr_line_ok(&named);
    (void)mmgr_line_finish(&named);
    unsigned long long lane_offset = 0ULL;
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = sizeof(parent), .val = 0);
    EngineSourceRequest source;
    source.path = ingest->source;
    source.member = member;
    source.axes = ingest->axes;
    source.channel = ingest->channel;
    source.side = NULL;
    source.lane_offset = &lane_offset;
    source.parent = &parent;
    source.error = error;
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *host_lanes = NULL;
    int ok = ENGINE_CHECK(formed, member, error, ENGINE_ERROR_LOGIC) &&
             ENGINE_CHECK(engine_source_read(&source, extent, &host_lanes) == 0L, ingest->source, error,
                          ENGINE_ERROR_REQUEST);
    const unsigned long long lanes = ok ? entry_lanes(extent) : 0ULL;
    ok =
        ok && ENGINE_CHECK((lanes != 0ULL) && (parent.format == KREP_PARENT_FITS), extent, error, ENGINE_ERROR_REQUEST);
    // the coder keeps the offsets and the stream as its own cells for its next call, and so the shard keeps a copy
    EngineStream written;
    unsigned int floors = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = sizeof(written), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
    ok = ok &&
         (entry_iapx_encode(host_lanes, extent, entry_parent_planes(parent.element), &written, &floors, error) != 0);
    written.lane_offset = lane_offset;
    written.leaves = side->leaves;
    written.parent = parent;
    ok = ok && entry_seal_make(host_lanes, &written, side, &seal, error);
    const unsigned long long bytes = ok ? krep_crystal_bytes(&written, &seal) : 0ULL;
    unsigned char *const cell =
        ok ? (unsigned char *)platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(cell != NULL, &cell, error, ENGINE_ERROR_RESOURCE);
    VerbaLinea line = mmgr_line_over((char *)cell, (size_t)bytes + 1u);
    ok = ok && krep_crystal_put(&line, &written, &seal, error) &&
         ENGINE_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == bytes), &line, error, ENGINE_ERROR_LOGIC);
    record->crystal_written = ok ? 1ULL : 0ULL;

    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
    EngineSeal back_seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back_seal, .bytes = sizeof(back_seal), .val = 0);
    KrepFileRead read = {cell, bytes, 0ULL, 0};
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_cleared(lanes, sizeof(unsigned short), platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY)
           : NULL;
    ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         krep_crystal_parse(&read, &file, &back_seal, error) &&
         ENGINE_CHECK(
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = file.extent, .other = extent, .bytes = sizeof(extent)) == 0) &&
                 (file.chunks == written.chunks) && (file.bits == written.bits) &&
                 (file.lane_offset == written.lane_offset) && (file.leaves == written.leaves) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file.parent, .other = &written.parent,
                             .bytes = sizeof(file.parent)) == 0) &&
                 entry_signum_same(&back_seal.roots[ENGINE_SEAL_SAMPLE], &seal.roots[ENGINE_SEAL_SAMPLE]),
             &file, error, ENGINE_ERROR_LOGIC) &&
         entry_crystal_verify(&file, side, &back_seal, host_lanes, rebuilt, record, error) &&
         ENGINE_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_lanes, .other = rebuilt,
                                 .bytes = (size_t)lanes * sizeof(unsigned short)) == 0,
                      rebuilt, error, ENGINE_ERROR_LOGIC);
    krep_crystal_release(&file);
    krep_seal_release(&back_seal);
    const KrepShardPart part = {KSH_PART_CRYSTAL, cell, bytes, 0ULL};
    ok = ok && (krep_shard_appended(ingest->crystal, &part, error) != 0);
    *part_bytes = bytes;
    *part_crc = ok ? zip_crc32(cell, bytes) : 0ULL;
    platform_cell_released(cell, platform_place_g_program_owner);
    // the source lanes go back before the call takes the elements: the elements and the writer's span then reach no
    // higher than the lanes did
    platform_cell_released(host_lanes, platform_place_g_program_owner);
    const unsigned long long count = ok ? (lanes / entry_parent_planes(parent.element)) : 0ULL;
    const unsigned long long element_bytes = count * KREP_PARENT_ELEMENT_BYTES(parent.element);
    unsigned char *const elements =
        ok ? (unsigned char *)platform_cell_taken((size_t)element_bytes + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(elements != NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_parent_elements(rebuilt, &written, elements, element_bytes, error);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    ok = ok && (fits_shard_leaf(writer, elements, element_bytes, error) == 0L);
    platform_cell_released(elements, platform_place_g_program_owner);
    record->floors = (floors > record->floors) ? floors : record->floors;
    *root = seal.roots[ENGINE_SEAL_SAMPLE];
    *raw_bytes += lanes * 2ULL;
    krep_seal_release(&seal);
    return ok;
}

int entry_shard_ingest(const EntryCrystalIngest *ingest)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    record->placed = 1ULL;
    unsigned long long count = 0ULL;
    FitsImagesRequest images = {ingest->source, entry_ingest_tools(), NULL, 0ULL, &count, error};
    int ok = ENGINE_CHECK((fits_images(&images) == 0L) && (count >= 2ULL), ingest->source, error, ENGINE_ERROR_REQUEST);
    const size_t cells = (size_t)count + 1u;
    unsigned long long *const places = ok ? (unsigned long long *)platform_cell_cleared(
                                                cells, sizeof(unsigned long long), platform_place_g_program_owner, 0)
                                          : NULL;
    unsigned long long *const part_bytes =
        ok ? (unsigned long long *)platform_cell_cleared(cells, sizeof(unsigned long long),
                                                         platform_place_g_program_owner, 0)
           : NULL;
    unsigned long long *const part_crc = ok ? (unsigned long long *)platform_cell_cleared(
                                                  cells, sizeof(unsigned long long), platform_place_g_program_owner, 0)
                                            : NULL;
    EngineSignum *const roots =
        ok ? (EngineSignum *)platform_cell_cleared(cells, sizeof(EngineSignum), platform_place_g_program_owner, 0)
           : NULL;
    ok = ok && ENGINE_CHECK((places != NULL) && (part_bytes != NULL) && (part_crc != NULL) && (roots != NULL), &places,
                            error, ENGINE_ERROR_RESOURCE);
    images.places = places;
    images.capacity = count;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    const FitsShardRequest shard = {ingest->source, entry_ingest_tools(), places, count, &side, error};
    ok = ok && (fits_images(&images) == 0L) && (fits_shard_side(&shard) == 0L);
    record->source_read = ok ? 1ULL : 0ULL;
    // the writer takes each image's elements as its crystal checks, and the parent's CRC-32 with them
    FitsShardWriter writer;
    ok = ok && (fits_shard_begun(&writer, &side, NULL, 0ULL, NULL, NULL, error) == 0L) &&
         (krep_shard_begun(ingest->crystal, error) != 0);
    unsigned long long raw_bytes = 0ULL;
    for (unsigned long long image = 0ULL; ok && (image < count); image += 1ULL)
    {
        ok = entry_shard_crystal(ingest, places[image], &side, &writer, &part_bytes[image], &part_crc[image],
                                 &roots[image], &raw_bytes);
    }
    const long long whole = ok ? fits_shard_ended(&writer, error) : -1LL;
    ok = ok && ENGINE_CHECK((whole >= 0LL) && ((unsigned long long)whole == side.member_bytes[0]), &writer, error,
                            ENGINE_ERROR_LOGIC);
    record->parent_members = ok ? 1ULL : 0ULL;
    // the construction set follows the crystals, a part of its own as the .kcs file beside a crystal is
    const unsigned long long construction = ok ? krep_construction_bytes(&side) : 0ULL;
    unsigned char *const set =
        ok ? (unsigned char *)platform_cell_taken((size_t)construction + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(set != NULL, &set, error, ENGINE_ERROR_RESOURCE);
    VerbaLinea line = mmgr_line_over((char *)set, (size_t)construction + 1u);
    ok = ok && krep_construction_put(&line, &side, error) &&
         ENGINE_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == construction), &line, error,
                      ENGINE_ERROR_LOGIC);
    const KrepShardPart construction_part = {KSH_PART_CONSTRUCTION, set, construction, 0ULL};
    ok = ok && (krep_shard_appended(ingest->crystal, &construction_part, error) != 0) &&
         (krep_shard_ended(ingest->crystal, error) != 0);
    if (ok)
    {
        part_bytes[count] = construction;
        part_crc[count] = zip_crc32(set, construction);
    }
    platform_cell_released(set, platform_place_g_program_owner);
    // The shard read back from its file must hold each part's kind, bytes and CRC-32 as the ingest checked them. Each
    // part comes from the disk alone, and the check holds one part at a time
    unsigned long long back = 0ULL;
    KrepShardPart *const got =
        ok ? (KrepShardPart *)platform_cell_cleared(cells, sizeof(KrepShardPart), platform_place_g_program_owner, 0)
           : NULL;
    ok = ok && ENGINE_CHECK(got != NULL, &got, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(ingest->crystal, got, cells, &back, error) != 0) &&
         ENGINE_CHECK(back == (count + 1ULL), &back, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long part = 0ULL; ok && (part <= count); part += 1ULL)
    {
        const unsigned long long kind = (part < count) ? KSH_PART_CRYSTAL : KSH_PART_CONSTRUCTION;
        ok = ENGINE_CHECK((got[part].kind == kind) && (got[part].count == part_bytes[part]), &got[part], error,
                          ENGINE_ERROR_LOGIC);
        unsigned char *const bytes =
            ok ? (unsigned char *)platform_cell_taken((size_t)got[part].count + 1u, platform_place_g_program_owner, 0)
               : NULL;
        ok = ok && ENGINE_CHECK(bytes != NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(ingest->crystal, &got[part], bytes, error) != 0) &&
             ENGINE_CHECK(zip_crc32(bytes, got[part].count) == part_crc[part], &got[part], error, ENGINE_ERROR_LOGIC);
        platform_cell_released(bytes, platform_place_g_program_owner);
    }
    platform_cell_released(got, platform_place_g_program_owner);
    ok = ok && entry_set_root(roots, count, &record->root, error);
    unsigned long long crystal_bytes = 0ULL;
    for (unsigned long long image = 0ULL; (part_bytes != NULL) && (image < count); image += 1ULL)
    {
        crystal_bytes += part_bytes[image];
    }
    record->crystal_bytes = crystal_bytes;
    record->construction_bytes = construction;
    record->raw_bytes = raw_bytes;
    platform_cell_released(roots, platform_place_g_program_owner);
    platform_cell_released(part_crc, platform_place_g_program_owner);
    platform_cell_released(part_bytes, platform_place_g_program_owner);
    platform_cell_released(places, platform_place_g_program_owner);
    krep_side_release(&side);
    if (ok == 0)
    {
        (void)platform_file_removed(ingest->crystal);
        return 0;
    }
    record->sealed = 1ULL;
    return 1;
}

// The crystal `part` of the shard at `shard` read from the disk, checked against its seal and the construction set
// `side`, and rebuilt. Its elements go to the parent's writer. Its bytes, lanes and elements go back before the next
// crystal
static int entry_shard_loaded(const char *shard, const KrepShardPart *part, const EngineSideBytes *side,
                              FitsShardWriter *writer, EngineSignum *root, EngineSampleRecord *record,
                              EngineError *error)
{
    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = sizeof(file), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = sizeof(seal), .val = 0);
    unsigned char *const bytes =
        (unsigned char *)platform_cell_taken((size_t)part->count + 1u, platform_place_g_program_owner, 0);
    KrepFileRead crystal = {bytes, part->count, 0ULL, 0};
    // the parse copies what it keeps, and so the part's bytes go back at once
    int ok = ENGINE_CHECK(bytes != NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(shard, part, bytes, error) != 0) &&
             (krep_crystal_parse(&crystal, &file, &seal, error) != 0);
    platform_cell_released(bytes, platform_place_g_program_owner);
    ok = ok && ENGINE_CHECK((file.leaves == side->leaves) && (file.parent.format == KREP_PARENT_FITS), &file, error,
                            ENGINE_ERROR_LOGIC);
    const unsigned long long lanes = ok ? entry_lanes(file.extent) : 0ULL;
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_taken((size_t)lanes * sizeof(unsigned short),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : NULL;
    // every crystal's seal holds the roots of the one construction set, and so each checks it
    ok = ok && ENGINE_CHECK(rebuilt != NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         entry_crystal_verify(&file, side, &seal, NULL, rebuilt, record, error);
    *root = record->root;
    const unsigned long long count = ok ? (lanes / entry_parent_planes(file.parent.element)) : 0ULL;
    const unsigned long long element_bytes = count * KREP_PARENT_ELEMENT_BYTES(file.parent.element);
    unsigned char *const elements =
        ok ? (unsigned char *)platform_cell_taken((size_t)element_bytes + 1u, platform_place_g_program_owner, 0) : NULL;
    ok = ok && ENGINE_CHECK(elements != NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_parent_elements(rebuilt, &file, elements, element_bytes, error);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    ok = ok && (fits_shard_leaf(writer, elements, element_bytes, error) == 0L);
    platform_cell_released(elements, platform_place_g_program_owner);
    krep_crystal_release(&file);
    krep_seal_release(&seal);
    return ok;
}

// the parent's file a shard writes one span at a time, each after the last
typedef struct
{
    char path[ENTRY_PATH_CAPACITY];
    EngineError *error;
} EntryShardFile;

static int entry_shard_appended(void *context, const unsigned char *bytes, unsigned long long count)
{
    const EntryShardFile *const file = (const EntryShardFile *)context;
    return ENGINE_IO(platform_file_appended(file->path, bytes, count) != 0, file->path, file->error);
}

int entry_shard_filed(const char *shard, const char *folder, EngineSampleRecord *record, EngineError *error)
{
    // the tags alone give the parts, and each part comes from the disk as the load reaches it
    unsigned long long count = 0ULL;
    int ok = (krep_shard_indexed(shard, NULL, 0ULL, &count, error) != 0) &&
             ENGINE_CHECK(count >= 2ULL, &count, error, ENGINE_ERROR_LOGIC);
    const size_t cells = (size_t)count + 1u;
    KrepShardPart *const parts =
        ok ? (KrepShardPart *)platform_cell_cleared(cells, sizeof(KrepShardPart), platform_place_g_program_owner, 0)
           : NULL;
    EngineSignum *const roots =
        ok ? (EngineSignum *)platform_cell_cleared(cells, sizeof(EngineSignum), platform_place_g_program_owner, 0)
           : NULL;
    unsigned long long indexed = 0ULL;
    ok = ok && ENGINE_CHECK((parts != NULL) && (roots != NULL), &parts, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(shard, parts, count, &indexed, error) != 0) &&
         ENGINE_CHECK(indexed == count, &indexed, error, ENGINE_ERROR_LOGIC);
    // the crystals come first, one for each image in the parent's order, and the construction set last
    const unsigned long long images = count - 1ULL;
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        ok = ENGINE_CHECK(parts[part].kind == ((part < images) ? KSH_PART_CRYSTAL : KSH_PART_CONSTRUCTION),
                          &parts[part], error, ENGINE_ERROR_LOGIC);
    }
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = sizeof(side), .val = 0);
    unsigned char *const set_bytes =
        ok ? (unsigned char *)platform_cell_taken((size_t)parts[images].count + 1u, platform_place_g_program_owner, 0)
           : NULL;
    KrepFileRead set = {set_bytes, ok ? parts[images].count : 0ULL, 0ULL, 0};
    ok = ok && ENGINE_CHECK(set_bytes != NULL, &set_bytes, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_part_read(shard, &parts[images], set_bytes, error) != 0) &&
         (krep_construction_parse(&set, images, &side, error) != 0);
    platform_cell_released(set_bytes, platform_place_g_program_owner);
    // The parent goes to its file one span at a time as each crystal gives its image. The load thus holds one image
    // and never the whole file. The writer checks the CRC-32 over the spans, and a file that fails it goes
    const unsigned long long whole = ok ? side.member_bytes[0] : 0ULL;
    EntryShardFile file;
    file.error = error;
    const EntryParentFolder filed = {folder, error};
    const int to_file = ok && (folder != NULL);
    // only a file the load made goes on a failure, since a path that failed its checks may name another
    const int made = to_file &&
                     entry_member_placed(&filed, side.names, side.name_start[1], file.path, sizeof(file.path)) &&
                     ENGINE_IO(platform_file_written(file.path, file.path, 0ULL) != 0, file.path, error);
    ok = ok && (!to_file || made);
    FitsShardWriter writer;
    ok =
        ok && (fits_shard_begun(&writer, &side, NULL, 0ULL, to_file ? entry_shard_appended : NULL, &file, error) == 0L);
    for (unsigned long long image = 0ULL; ok && (image < images); image += 1ULL)
    {
        ok = entry_shard_loaded(shard, &parts[image], &side, &writer, &roots[image], record, error);
    }
    const long long written = ok ? fits_shard_ended(&writer, error) : -1LL;
    ok = ok && ENGINE_CHECK((written >= 0LL) && ((unsigned long long)written == whole), &side.member_bytes[0], error,
                            ENGINE_ERROR_LOGIC);
    if (made && (ok == 0))
    {
        (void)platform_file_removed(file.path);
    }
    ok = ok && entry_set_root(roots, images, &record->root, error);
    record->parent_members = ok ? 1ULL : 0ULL;
    platform_cell_released(roots, platform_place_g_program_owner);
    platform_cell_released(parts, platform_place_g_program_owner);
    krep_side_release(&side);
    return ok;
}
