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
    ok = ok && (entry_iapx_encode(host_lanes, extent, &written, &floors, error) != 0);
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
        record->parent_members = ok ? entry_parent_member_count(&written.parent, &side) : 0ULL;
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

static int entry_member_filed(void *context, const char *name, unsigned long long name_length,
                              const unsigned char *bytes, unsigned long long count)
{
    const EntryParentFolder *const folder = (const EntryParentFolder *)context;
    char path[ENTRY_PATH_CAPACITY];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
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
           ENGINE_IO(entry_directories_make(path, 0, &made) != 0, path, folder->error) &&
           ENGINE_IO(platform_file_written(path, bytes, count) != 0, path, folder->error);
}

int entry_parent_filed(const EngineView *view, const char *folder, EngineError *error)
{
    EntryParentFolder filed = {folder, error};
    return entry_parent_members(&view->parent, &view->side, view->elements, view->count, entry_member_filed, &filed,
                                error);
}
