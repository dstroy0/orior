// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_crystal.c: one crystal by its path: a source ingested into it, its load, its view, and its parent written
// again. The engine's set calls name a crystal by its set and its sample; arto names it by a path of its own. Both
// run these. One body thus writes, checks and reads a crystal
#include "entry_crystal.h"
#include "../../base/error_frame/error_note.h"
#include "../../file_defs/kcr/tower_level.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "entry_names.h"
#include "memoria_operor/memoria_operor.h"

// the head words of `head` that no code sets, put on `stream`: the lane offset, the leaves, the parent and the basis
static void entry_head_words(EngineStream *stream, const EngineStream *head)
{
    stream->lane_offset = head->lane_offset;
    stream->leaves = head->leaves;
    stream->parent = head->parent;
    stream->basis = head->basis;
}

// The forms that `prefer` codes for the lanes of `head`, whose ranks hold where `keys` holds keys. The words are the
// form of every element, and they code where no other form of the set holds. The size codes each form of the set. The
// encode and the decode code the one whose coder runs over the fewer lanes. The ranks code fewer lanes where the
// element takes few values. They then code and decode faster too (the ledger)
static unsigned int entry_forms_coded(EntryPrefer prefer, const EngineStream *head, const EntryRankKeys *keys)
{
    const unsigned int allowed = (prefer.forms == 0u) ? (unsigned int)ENTRY_FORMS_ALL : prefer.forms;
    const int words = (allowed & ENTRY_FORMS_OF_WORDS) != 0u;
    if ((keys->keys == EMBED_NULL) || ((allowed & ENTRY_FORM_RANKS) == 0u))
    {
        return ENTRY_FORM_WORDS;
    }
    if ((words == 0) || (prefer.goal != ENTRY_GOAL_SIZE))
    {
        const int fewer =
            (entry_ranks_lanes(head->extent, head->parent.element, keys->count) < entry_lanes(head->extent));
        return ((words == 0) || fewer) ? (unsigned int)ENTRY_FORM_RANKS : (unsigned int)ENTRY_FORM_WORDS;
    }
    return (unsigned int)ENTRY_FORM_WORDS | (unsigned int)ENTRY_FORM_RANKS;
}

// The forms of the words that entry_iapx_formed codes under `prefer`, the tower among them where the set names it. The
// size codes each form of the set. The encode and the decode keep the tower, and the other forms code only where the
// set names no tower
static unsigned int entry_word_forms(EntryPrefer prefer)
{
    const unsigned int allowed = (prefer.forms == 0u) ? (unsigned int)ENTRY_FORMS_ALL : prefer.forms;
    const unsigned int words = allowed & ENTRY_FORMS_OF_WORDS;
    return ((prefer.goal == ENTRY_GOAL_SIZE) || ((words & ENTRY_FORM_WORDS) == 0u)) ? words : ENTRY_FORM_WORDS;
}

// The forms of the words left after a first pass of the flat form alone (entry_batch_formed). The stream of that pass
// may stay where the set names the tower or the flat form
static unsigned int entry_forms_after_flat(unsigned int word_forms)
{
    const unsigned int stays =
        ((word_forms & (ENTRY_FORM_WORDS | ENTRY_FORM_FLAT)) != 0u) ? (unsigned int)ENTRY_FORM_WORDS : 0u;
    return (word_forms & (ENTRY_FORM_BYTES | ENTRY_FORM_RAW)) | stays;
}

// The stream of `lanes` in the forms that `prefer` codes, the one kept in `written`, `cells` and `floors`. `head`
// gives the extent and the head words that no code sets. Where two forms code, the least bytes against `base` stay.
// The words take their least form first (entry_iapx_formed), and then the ranks weigh against it. A stream on a basis
// keeps its words. The lanes and the seal stay the same in each form.
//
// A batch codes the words on the device, and then `coded` is 1, as `written` and `cells` already hold their stream. A
// batch can also code the byte form ahead, after its pass of the flat form. Then `ahead` holds it, else EMBED_NULL. The
// form that stays goes in `kept`. 1, or 0 with the error set
static int entry_formed(const unsigned short *lanes, const EngineStream *head, EntryPrefer prefer,
                        const unsigned long long *base, int coded, const EntryBytesAhead *ahead,
                        CompressionCells *cells, EngineStream *written, unsigned int *floors, unsigned int *kept,
                        EngineError *error)
{
    const unsigned int planes = entry_parent_planes(head->parent.element);
    const unsigned int allowed = (prefer.forms == 0u) ? (unsigned int)ENTRY_FORMS_ALL : prefer.forms;
    EntryRankKeys keys;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &keys, .bytes = EMBED_SIZEOF(keys), .val = 0);
    int ok = (planes < 2u) || (head->basis != 0ULL) || ((allowed & ENTRY_FORM_RANKS) == 0u) ||
             entry_ranks_keyed(lanes, head->extent, head->parent.element, &keys, error);
    const unsigned int forms = ok ? entry_forms_coded(prefer, head, &keys) : 0u;
    if (ok && (coded == 0) && ((forms & ENTRY_FORM_WORDS) != 0u))
    {
        ok = entry_iapx_encode(lanes, head->extent, planes, cells, written, floors, error);
    }
    // the form that the batch's pass left in the stream stays (entry_batch_formed)
    const unsigned long long passed = KREP_BASIS_FORM(written->basis);
    entry_head_words(written, head);
    written->basis = (ahead != EMBED_NULL) ? KREP_BASIS_FORMED(written->basis, passed) : written->basis;
    *kept = ENTRY_FORM_WORDS;
    // the words take their least form before the ranks weigh against them
    const unsigned int word_forms =
        (ahead == EMBED_NULL) ? entry_word_forms(prefer) : entry_forms_after_flat(entry_word_forms(prefer));
    ok = ok && (((forms & ENTRY_FORM_WORDS) == 0u) ||
                entry_iapx_formed(lanes, planes, word_forms, ahead, cells, written, kept, error));
    if (ok && ((forms & ENTRY_FORM_RANKS) != 0u))
    {
        CompressionCells rank_cells;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &rank_cells, .bytes = EMBED_SIZEOF(rank_cells), .val = 0);
        EngineStream ranked;
        unsigned int rank_floors = 0u;
        ok = entry_ranks_encode(lanes, head->extent, head->parent.element, &keys, &rank_cells, &ranked, &rank_floors,
                                error);
        entry_head_words(&ranked, head);
        // the ranks stay where the rule chose them alone, or where they are the fewer bytes of the two
        if (ok && (((forms & ENTRY_FORM_WORDS) == 0u) ||
                   (krep_crystal_bytes(&ranked, base) < krep_crystal_bytes(written, base))))
        {
            const CompressionCells words_cells = *cells;
            *cells = rank_cells;
            rank_cells = words_cells;
            *written = ranked;
            *floors = rank_floors;
            *kept = ENTRY_FORM_RANKS;
        }
        compression_cells_release(&rank_cells);
    }
    entry_ranks_released(&keys);
    return ok;
}

int entry_crystal_ingest(const EntryCrystalIngest *ingest)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    record->placed = 1ULL;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    unsigned long long lane_offset = 0ULL;
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = EMBED_SIZEOF(parent), .val = 0);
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
    unsigned short *host_lanes = EMBED_NULL;
    char construction[ENTRY_PATH_CAPACITY];
    const unsigned long long read_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(engine_source_read(&source, extent, &host_lanes) == 0L, ingest->source, error,
                          ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(krep_construction_path(construction, EMBED_SIZEOF(construction), ingest->crystal) != 0,
                          ingest->crystal, error, ENGINE_ERROR_REQUEST);
    entry_phase_timed(ENTRY_PHASE_READ, read_begun);
    side.lane_offset = lane_offset;
    source.side = EMBED_NULL;
    record->source_read = ok ? 1ULL : 0ULL;
    const unsigned long long lanes = ok ? entry_lanes(extent) : 0ULL;
    ok = ok && ENGINE_CHECK(lanes != 0ULL, extent, error, ENGINE_ERROR_REQUEST);

    EngineStream written;
    unsigned int floors = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = EMBED_SIZEOF(written), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
    // the stream lies in these cells until the crystal is on the disk, and the check reads it back from there
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head.extent, .src = extent, .bytes = EMBED_SIZEOF(head.extent));
    head.lane_offset = lane_offset;
    head.leaves = side.leaves;
    head.parent = parent;
    unsigned int kept = 0u;
    ok = ok && entry_formed(host_lanes, &head, ingest->prefer, EMBED_NULL, 0, EMBED_NULL, &cells, &written, &floors,
                            &kept, error);
    record->forms |= kept;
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
    compression_cells_release(&cells);

    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
    EngineSideBytes back;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back, .bytes = EMBED_SIZEOF(back), .val = 0);
    EngineSeal back_seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back_seal, .bytes = EMBED_SIZEOF(back_seal), .val = 0);
    unsigned long long pixels_differ = 0ULL;
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_cleared(lanes, EMBED_SIZEOF(unsigned short),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(rebuilt != EMBED_NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE);
    const KrepCrystalRequest read = {ingest->crystal, &file, &back_seal, error};
    ok = ok && krep_crystal_read(&read) &&
         ((file.leaves == 0ULL) || (krep_construction_read(construction, file.leaves, &back, error) != 0)) &&
         ENGINE_CHECK((EMBED_CALL(memor.cmp, MemoriaCfg, .src = file.extent, .other = extent,
                                  .bytes = EMBED_SIZEOF(extent)) == 0) &&
                          (file.chunks == written.chunks) && (file.bits == written.bits) &&
                          (file.lane_offset == written.lane_offset) && (file.leaves == written.leaves) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file.parent, .other = &written.parent,
                                      .bytes = EMBED_SIZEOF(file.parent)) == 0) &&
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
                          .bytes = (embed_word)lanes * EMBED_SIZEOF(unsigned short)) != 0))
    {
        for (embed_word pixel = 0u; pixel < (embed_word)lanes; pixel += 1u)
        {
            pixels_differ += (host_lanes[pixel] != rebuilt[pixel]) ? 1ULL : 0ULL;
        }
    }
    ok = ok && ENGINE_CHECK(pixels_differ == 0ULL, &pixels_differ, error, ENGINE_ERROR_LOGIC);
    // Where the parent's format has a bridge, the ingest writes the parent again from the crystal read back. Each
    // member's bytes and CRC-32 must be the source's. A crystal stays only where its parent comes back byte for byte
    const unsigned long long back_begun = platform_clock_ns();
    if (ok && entry_parent_bridged(&written.parent, &side))
    {
        const unsigned long long element_bytes = KREP_PARENT_ELEMENT_BYTES(written.parent.element);
        const unsigned long long count = lanes / entry_parent_planes(written.parent.element);
        unsigned char *const elements = (unsigned char *)platform_cell_taken(
            (embed_word)(count * element_bytes) + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = ENGINE_CHECK(elements != EMBED_NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
             entry_parent_elements(rebuilt, &written, elements, count * element_bytes, error) &&
             entry_parent_members(&written.parent, &side, elements, count, EMBED_NULL, EMBED_NULL, error);
        record->parent_members = ok ? side.leaves : 0ULL;
        platform_cell_released(elements, platform_place_g_program_owner);
    }
    entry_phase_timed(ENTRY_PHASE_WRITE_BACK, back_begun);
    // the rebuilt lanes go back first: they lie above the source lanes on the temporary tier, and a release at
    // the top trims the tier
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    platform_cell_released(host_lanes, platform_place_g_program_owner);
    record->floors = floors;
    record->crystal_bytes = krep_crystal_bytes(&written, EMBED_NULL);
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
    *volume = EMBED_NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = root, .bytes = EMBED_SIZEOF(*root), .val = 0);
    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
    EngineSideBytes read_side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read_side, .bytes = EMBED_SIZEOF(read_side), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
    const KrepCrystalRequest read = {crystal, &file, &seal, error};
    char construction[ENTRY_PATH_CAPACITY];
    int ok = krep_crystal_read(&read);
    // a caller that asks for the members reads the construction set too, and the seal checks it with the crystal
    ok = ok && ((side == EMBED_NULL) || (file.leaves == 0ULL) ||
                (ENGINE_CHECK(krep_construction_path(construction, EMBED_SIZEOF(construction), crystal) != 0, crystal,
                              error, ENGINE_ERROR_REQUEST) &&
                 (krep_construction_read(construction, file.leaves, &read_side, error) != 0)));
    const unsigned long long lanes = ok ? entry_lanes(file.extent) : 0ULL;
    // the caller takes the lanes and gives them back before its call returns: a cell of the temporary tier
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(rebuilt != EMBED_NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         entry_crystal_verify(&file, (side != EMBED_NULL) ? &read_side : EMBED_NULL, &seal, EMBED_NULL, rebuilt, record,
                              error);
    // the release takes the stream's offsets and bytes and sets them to EMBED_NULL, and so the head keeps the words
    // alone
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
    if (side != EMBED_NULL)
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
    if (view == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(view->elements, platform_place_g_program_owner);
    engine_side_release(&view->side);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = EMBED_SIZEOF(*view), .val = 0);
}

int entry_view_opened(const char *crystal, EngineView *view, EngineSampleRecord *record, int *loaded,
                      EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = EMBED_SIZEOF(*view), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    unsigned short *lanes = EMBED_NULL;
    int placed[4];
    *loaded = entry_crystal_loaded(crystal, &head, &lanes, &view->root, &view->side, record, error);
    int ok = *loaded && entry_parent_shape(&head, &view->rank, view->sizes, view->axes, placed, error);
    view->parent = head.parent;
    view->element_bytes = KREP_PARENT_ELEMENT_BYTES(head.parent.element);
    view->element_type = (EngineElementType)KREP_PARENT_ELEMENT_TYPE(head.parent.element);
    view->count = ok ? (entry_lanes(head.extent) / entry_parent_planes(head.parent.element)) : 0ULL;
    const unsigned long long bytes = view->count * view->element_bytes;
    // The view keeps its elements from its open to engine_view_release, across the calls of its reader. No call holds
    // that life, and so they go on the persistent tier
    view->elements = ok ? (unsigned char *)platform_cell_taken((embed_word)bytes + 1u, platform_place_g_program_owner,
                                                               PLATFORM_TIER_PERSISTENT)
                        : EMBED_NULL;
    ok = ok && ENGINE_CHECK(view->elements != EMBED_NULL, &view->elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_parent_elements(lanes, &head, view->elements, bytes, error);
    platform_cell_released(lanes, platform_place_g_program_owner);
    if (ok == 0)
    {
        engine_view_release(view);
    }
    return ok;
}

// The folder that a bridge writes its parent's files into. `filed` counts the members written, and so names the next
// one in the word to `heard`
typedef struct
{
    const char *folder;
    EngineError *error;
    const EntryFileHeard *heard;
    unsigned long long filed;
} EntryParentFolder;

// 1 where a member's name stays under the folder. No name from a crystal may write outside it. The call thus refuses a
// name that starts at a root, or that has a part "..". A colon stays. Linux takes it in a name. The Windows bridge
// writes it as another character (entry_names.h), and there it names no drive or stream
static int entry_member_name_kept(const char *name, unsigned long long length)
{
    int kept = (length != 0ULL) && !engine_name_parts(name[0]);
    unsigned long long part = 0ULL;
    for (unsigned long long at = 0ULL; kept && (at <= length); at += 1ULL)
    {
        const int end = (at == length) || engine_name_parts(name[at]);
        kept = (at == length) || (name[at] != '\0');
        kept = kept && !(end && ((at - part) == 2ULL) && (name[part] == '.') && (name[part + 1ULL] == '.'));
        part = end ? (at + 1ULL) : part;
    }
    return kept;
}

// The path of a member under the folder into `path`, its folders made. 1, or 0 with the error set
static int entry_member_placed(const EntryParentFolder *folder, const char *name, unsigned long long name_length,
                               char *path, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(path, capacity);
    mmgr_line_put(&line, folder->folder);
    mmgr_line_ch(&line, '/');
    for (unsigned long long at = 0ULL; at < name_length; at += 1ULL)
    {
        unsigned char placed[3];
        const unsigned int bytes = engine_name_placed(name, name_length, at, placed);
        for (unsigned int one = 0u; one < bytes; one += 1u)
        {
            mmgr_line_ch(&line, (char)placed[one]);
        }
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
    EntryParentFolder *const folder = (EntryParentFolder *)context;
    char path[ENTRY_PATH_CAPACITY];
    const unsigned long long member = folder->filed;
    folder->filed += 1ULL;
    return entry_member_placed(folder, name, name_length, path, EMBED_SIZEOF(path)) &&
           ENGINE_IO(platform_file_written(path, bytes, count) != 0, path, folder->error) &&
           ((folder->heard == EMBED_NULL) || folder->heard->placed(folder->heard->context, member, 0ULL, count));
}

int entry_parent_filed(const EngineView *view, const char *folder, const EntryFileHeard *heard, EngineError *error)
{
    EntryParentFolder filed = {folder, error, heard, 0ULL};
    return entry_parent_members(&view->parent, &view->side, view->elements, view->count, entry_member_filed, &filed,
                                error);
}

// The files of a construction set: each leaf's member by its name and bytes. A shard of a FITS or TIFF parent writes
// it as one file, the first member, and so `files` is 1 there. A zarr store's shard writes each member
static int entry_side_listed(const EngineSideBytes *side, unsigned long long files, EntryParentFile each, void *context,
                             EngineError *error)
{
    int ok = ENGINE_CHECK((files != 0ULL) && (files <= side->leaves), side, error, ENGINE_ERROR_REQUEST);
    for (unsigned long long leaf = 0ULL; ok && (leaf < files); leaf += 1ULL)
    {
        const char *const name = side->names + side->name_start[leaf];
        const unsigned long long length = side->name_start[leaf + 1ULL] - side->name_start[leaf];
        // the bridge refuses a name that leaves its folder, and so the list names no file that the bridge never writes
        ok = ENGINE_CHECK(entry_member_name_kept(name, length), name, error, ENGINE_ERROR_REQUEST) &&
             each(context, name, length, side->member_bytes[leaf]);
    }
    return ok;
}

// A shard's files: its construction set, the last part, read as entry_shard_filed reads it
static int entry_shard_listed(const char *shard, EntryParentFile each, void *context, EngineError *error)
{
    unsigned long long count = 0ULL;
    unsigned int parent = 0u;
    int ok = (krep_shard_indexed(shard, &parent, EMBED_NULL, 0ULL, &count, error) != 0) &&
             ENGINE_CHECK(count >= 1ULL, &count, error, ENGINE_ERROR_LOGIC);
    // the parts and the construction set end with this call: cells of the temporary tier
    KrepShardPart *const parts =
        ok ? (KrepShardPart *)platform_cell_cleared((embed_word)count, EMBED_SIZEOF(KrepShardPart),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long indexed = 0ULL;
    ok = ok && ENGINE_CHECK(parts != EMBED_NULL, &parts, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(shard, EMBED_NULL, parts, count, &indexed, error) != 0) &&
         ENGINE_CHECK((indexed == count) && (parts[count - 1ULL].kind == KSH_PART_CONSTRUCTION), &indexed, error,
                      ENGINE_ERROR_LOGIC);
    const unsigned long long set_count = ok ? parts[count - 1ULL].count : 0ULL;
    unsigned char *const set_bytes =
        ok ? (unsigned char *)platform_cell_taken((embed_word)set_count + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    KrepFileRead set = {set_bytes, set_count, 0ULL, 0};
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    unsigned long long leaves = 0ULL;
    ok = ok && ENGINE_CHECK(set_bytes != EMBED_NULL, &set_bytes, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_part_read(shard, &parts[count - 1ULL], set_bytes, error) != 0) &&
         (krep_construction_counted(&set, &leaves, error) != 0) &&
         (krep_construction_parse(&set, leaves, &side, error) != 0) &&
         entry_side_listed(&side, (parent == KREP_PARENT_ZARR) ? side.leaves : 1ULL, each, context, error);
    platform_cell_released(set_bytes, platform_place_g_program_owner);
    platform_cell_released(parts, platform_place_g_program_owner);
    krep_side_release(&side);
    return ok;
}

int entry_parent_listed(const char *crystal, EntryParentFile each, void *context, EngineError *error)
{
    if (entry_is_shard(crystal))
    {
        return entry_shard_listed(crystal, each, context, error);
    }
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EngineSignum root;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    char construction[ENTRY_PATH_CAPACITY];
    // a crystal with no leaves has no construction set and no member, and so no bridge writes a file of it
    int ok = (krep_crystal_head(crystal, &head, &root, error) != 0) &&
             ENGINE_CHECK(head.leaves != 0ULL, crystal, error, ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(krep_construction_path(construction, EMBED_SIZEOF(construction), crystal) != 0, crystal,
                          error, ENGINE_ERROR_REQUEST) &&
             (krep_construction_read(construction, head.leaves, &side, error) != 0);
    ok = ok && ENGINE_CHECK(entry_parent_bridged(&head.parent, &side), crystal, error, ENGINE_ERROR_REQUEST) &&
         entry_side_listed(&side, side.leaves, each, context, error);
    krep_crystal_release(&head);
    krep_side_release(&side);
    return ok;
}

// The tile side of an image of `extent` under `lanes_most`. The side is 0 where the image's lanes are within the
// bound, and 0 where not even a tile of one row and one column is. Else it is the largest power of two that fits. Its
// square times the axes above y and the element's planes must be within the bound
static unsigned long long entry_tile_side(const EngineArrayExtent *extent, unsigned long long lanes_most)
{
    if ((lanes_most == 0ULL) || (extent->rank < 2u))
    {
        return 0ULL;
    }
    // a lane of the tile is one plane of one element, and a tile takes every plane and every axis above y
    unsigned long long above = entry_parent_planes(KREP_PARENT_ELEMENT(extent->element_bytes, 0u));
    for (unsigned int axis = 0u; (above <= lanes_most) && (axis < (extent->rank - 2u)); axis += 1u)
    {
        above = (extent->sizes[axis] <= (lanes_most / above)) ? (above * extent->sizes[axis]) : (lanes_most + 1ULL);
    }
    const unsigned long long rows = extent->sizes[extent->rank - 2u];
    const unsigned long long columns = extent->sizes[extent->rank - 1u];
    const unsigned long long room = (above <= lanes_most) ? (lanes_most / above) : 0ULL;
    // the image is within the bound where its rows times its columns are within the room
    if ((room == 0ULL) || ((rows != 0ULL) && (columns <= (room / rows))))
    {
        return 0ULL;
    }
    unsigned long long side = 1ULL;
    while (((side * 2ULL) <= (room / (side * 2ULL))))
    {
        side *= 2ULL;
    }
    return side;
}

// Each image's tile side at `places` into `sides`, from its extent and `lanes_most`. `tiled` takes 1 where one is not 0
static int entry_shard_sides(const char *source, const unsigned long long *places, unsigned long long count,
                             unsigned long long lanes_most, unsigned long long *sides, int *tiled, EngineError *error)
{
    *tiled = 0;
    int ok = 1;
    for (unsigned long long image = 0ULL; ok && (image < count); image += 1ULL)
    {
        char member[32];
        VerbaLinea named = mmgr_line_over(member, EMBED_SIZEOF(member));
        mmgr_line_decimal(&named, places[image], 1u);
        ok = ENGINE_CHECK(mmgr_line_ok(&named), member, error, ENGINE_ERROR_LOGIC);
        (void)mmgr_line_finish(&named);
        EngineArrayExtent extent;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
        const EngineDescribeRequest describe = {source, member, entry_ingest_tools(), &extent, error};
        ok = ok && (fits_describe(&describe) == 0L);
        sides[image] = ok ? entry_tile_side(&extent, lanes_most) : 0ULL;
        *tiled |= (sides[image] != 0ULL) ? 1 : 0;
    }
    return ok;
}

// The axes word `axes` of -a on the axes of a grid's `extent`. It names each axis, with t and z above y and x, and the
// grid cuts the last two. 1 where it does so, and the extent's axes then take its letters. 0 where it does not, and
// the extent stays as it is
static int entry_grid_axes(const char *axes, EngineArrayExtent *extent)
{
    const unsigned int rank = extent->rank;
    const embed_word stated = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = axes, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    int fits = (rank >= 2u) && (stated == rank) && (axes[rank - 2u] == 'y') && (axes[rank - 1u] == 'x');
    for (unsigned int axis = 0u; fits && ((axis + 2u) < rank); axis += 1u)
    {
        fits = (axes[axis] == 't') || (axes[axis] == 'z');
    }
    for (unsigned int axis = 0u; fits && (axis < rank); axis += 1u)
    {
        extent->axes[axis] = axes[axis];
    }
    return fits;
}

// The grid of the TIFF array at `source` under `lanes_most`. `*tiled` takes 1 where the array takes one, and
// `side`, where not EMBED_NULL, takes the construction set of the grid. The construction set holds its bytes for the
// whole run: the file less its chunks and each chunk's part. The grid thus takes only the lanes of the budget past
// those bytes. `axes`, where not EMBED_NULL, is the axes word of -a. 1, or 0 with the error set
static int entry_tiff_grid(const char *source, const char *axes, unsigned long long lanes_most, EngineSideBytes *side,
                           int *tiled, EngineError *error)
{
    *tiled = 0;
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {source, EMBED_NULL, entry_ingest_tools(), &extent, error};
    const int ok =
        (lanes_most == 0ULL) || ENGINE_CHECK(tiff_describe(&describe) == 0L, source, error, ENGINE_ERROR_REQUEST);
    // A tile's head names each axis as t, z, y or x: the file's own names, or those of -a. An array with another axis
    // goes whole. A stack of pages that names no axis goes whole. An array whose axes word does not end in y and x
    // goes whole.
    int named = ok && (lanes_most != 0ULL) && ((axes == EMBED_NULL) || entry_grid_axes(axes, &extent));
    for (unsigned int axis = 0u; named && (axis < extent.rank); axis += 1u)
    {
        const char letter = extent.axes[axis];
        named = (letter == 't') || (letter == 'z') || (letter == 'y') || (letter == 'x');
    }
    const unsigned long long tile_side = named ? entry_tile_side(&extent, lanes_most) : 0ULL;
    if (tile_side == 0ULL)
    {
        return ok;
    }
    // The construction set and the levels of the derived pages hold their bytes for the whole run, and the grid takes
    // the rest. Where that leaves no row of chunks, the overviews keep their own bytes and the levels go
    unsigned long long cut_side = 0ULL;
    unsigned long long held = 0ULL;
    unsigned long long left = 0ULL;
    for (unsigned int derive = 1u; cut_side == 0ULL; derive -= 1u)
    {
        const TiffShardRequest request = {source, entry_ingest_tools(), tile_side, side, tiled, error, derive};
        if (tiff_shard_side(&request) != 0L)
        {
            return 0;
        }
        if ((side == EMBED_NULL) || (*tiled == 0))
        {
            return 1;
        }
        const unsigned long long working = tiff_grid_working(side, 0ULL);
        held = krep_construction_held(side) + working;
        const unsigned long long held_lanes = (held + ENTRY_TILE_LANE_BYTES - 1ULL) / ENTRY_TILE_LANE_BYTES;
        left = (held_lanes < lanes_most) ? (lanes_most - held_lanes) : 0ULL;
        cut_side = (left != 0ULL) ? entry_tile_side(&extent, left) : 0ULL;
        if ((cut_side != 0ULL) || (working == 0ULL) || (derive == 0u))
        {
            break;
        }
        krep_side_release(side);
    }
    // a group of pages holds the samples of the lanes left, each sample a lane for each plane of its element
    const unsigned long long page_room = left / entry_parent_planes(KREP_PARENT_ELEMENT(extent.element_bytes, 0u));
    const int cut = (cut_side != 0ULL) && (tiff_grid_cut(side, cut_side, page_room, error) == 0L);
    if (!cut)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, source);
        mmgr_line_put(&engine_note.line, ": the construction set of ");
        mmgr_line_decimal(&engine_note.line, held, 1u);
        mmgr_line_put(&engine_note.line, " bytes leaves the budget no room for a row of the file's chunks\n");
        engine_note_written(&engine_note);
    }
    return ENGINE_CHECK(cut, side, error, ENGINE_ERROR_RESOURCE);
}

int entry_shard_images(const char *source, const char *axes, unsigned long long lanes_most, unsigned long long *count,
                       int *tiled, EngineError *error)
{
    *count = 0ULL;
    *tiled = 0;
    // A zarr store's shard holds each image whole, or as its tiles where the image passes the budget
    if (entry_parent_format(source) == KREP_PARENT_ZARR)
    {
        EntryZarrStore store;
        const int ok = entry_zarr_store(source, EMBED_NULL, &store, error);
        int fits = 1;
        for (unsigned int array = 0u; ok && (lanes_most != 0ULL) && (array < store.count); array += 1u)
        {
            const EngineArrayExtent *const extent = &store.layouts[array].extent;
            unsigned long long lanes = entry_parent_planes(KREP_PARENT_ELEMENT(extent->element_bytes, 0u));
            for (unsigned int axis = 0u; axis < extent->rank; axis += 1u)
            {
                lanes *= ((int)axis == store.arrays[array].channel_axis) ? 1ULL : extent->sizes[axis];
            }
            fits = fits && (lanes <= lanes_most);
        }
        *count = ok ? store.images : 0ULL;
        *tiled = !fits;
        entry_zarr_store_release(&store);
        return ok;
    }
    // a TIFF holds one array, which a shard takes only as a grid
    if (entry_parent_format(source) == KREP_PARENT_TIFF)
    {
        const int ok = entry_tiff_grid(source, axes, lanes_most, EMBED_NULL, tiled, error);
        *count = (*tiled != 0) ? 1ULL : 0ULL;
        return ok;
    }
    const int fits = entry_ends(source, ".fits") || entry_ends(source, ".fit") || entry_ends(source, ".fts");
    FitsImagesRequest images = {source, entry_ingest_tools(), EMBED_NULL, 0ULL, count, error};
    if (!fits || (fits_images(&images) != 0L))
    {
        return !fits;
    }
    if ((lanes_most == 0ULL) || (*count == 0ULL))
    {
        return 1;
    }
    const embed_word cells = (embed_word)*count + 1u;
    unsigned long long *const places = (unsigned long long *)platform_cell_cleared(
        cells, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const sides = (unsigned long long *)platform_cell_cleared(
        cells, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    images.places = places;
    images.capacity = *count;
    const int ok =
        ENGINE_CHECK((places != EMBED_NULL) && (sides != EMBED_NULL), &places, error, ENGINE_ERROR_RESOURCE) &&
        (fits_images(&images) == 0L) && entry_shard_sides(source, places, *count, lanes_most, sides, tiled, error);
    platform_cell_released(sides, platform_place_g_program_owner);
    platform_cell_released(places, platform_place_g_program_owner);
    return ok;
}

int entry_is_shard(const char *path)
{
    KrepFileRead read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    unsigned int format = 0u;
    const int shard = (krep_file_taken(&read, path) != 0) && (krep_head_read(&read, KREP_TYPE_SHARD) != 0) &&
                      (krep_limbs_read(&read, &format, 1u) != 0) && (format == KSH_FORMAT_PARTS);
    krep_file_given(&read);
    return shard;
}

// The writer of a shard's parent, by the parent's format. Each writes the file again a tile at a time from the
// construction set, and checks its CRC-32 over the pieces in the file's order. A FITS parent also takes whole images
// as leaves, and a TIFF parent is one grid. A zarr parent is a store of files. Its writer takes whole images alone,
// each an array at one channel, and writes each file whole
typedef struct
{
    unsigned int parent;
    FitsShardWriter fits;
    TiffShardWriter tiff;
    ZarrShardWriter zarr;
    // The base of the shard's crystals (kcr.h): all 0 until the first crystal, then its head's words. The ingest takes
    // them from the first crystal it puts, and a load from the first crystal it reads (entry_base_taken)
    unsigned long long base[KREP_CRYSTAL_HEAD_WORDS];
    unsigned long long crystals;
    // The ingest of a zarr image reads its tiles from the array's folder, `zarr_root`, by its layout. A load reads none
    const ZarrLayout *zarr_layout;
    char zarr_root[ENGINE_PATH_CAPACITY];
    // the ingest's cursor of the chunk it reads, which keeps the chunk's decode open from one tile to the next
    ZarrCursor *zarr_cursor;
} EntryShardWriter;

// The crystal `stream` counted, after its put and its read. The first went against a base of all 0, and each later one
// goes against its words. The parts of a shard go and come in their order, and so the first counted is the shard's
static void entry_base_taken(EntryShardWriter *writer, const EngineStream *stream)
{
    if (writer->crystals == 0ULL)
    {
        krep_crystal_words(stream, writer->base);
    }
    writer->crystals += 1ULL;
}

static int entry_writer_begun(EntryShardWriter *writer, unsigned int parent, const EngineSideBytes *side,
                              FitsShardSink sink, void *context, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer, .bytes = EMBED_SIZEOF(*writer), .val = 0);
    writer->parent = parent;
    if (parent == KREP_PARENT_TIFF)
    {
        return tiff_shard_begun(&writer->tiff, side, sink, context, entry_ingest_tools()->each, error) == 0L;
    }
    return ENGINE_CHECK(parent == KREP_PARENT_FITS, &parent, error, ENGINE_ERROR_LOGIC) &&
           (fits_shard_begun(&writer->fits, side, EMBED_NULL, 0ULL, sink, context, error) == 0L);
}

// 1 where `leaf` of the parent is a grid. A TIFF parent's one leaf always is
static int entry_writer_gridded(const EntryShardWriter *writer, const EngineSideBytes *side, unsigned long long leaf)
{
    return (writer->parent == KREP_PARENT_TIFF) || (fits_leaf_grid(side, leaf) != 0ULL);
}

// the crystals of `leaf` of a parent of the format `parent`: a whole image's one, or a grid's tiles less its constant
// ones
static unsigned long long entry_leaf_crystals(unsigned int parent, const EngineSideBytes *side, unsigned long long leaf)
{
    return (parent == KREP_PARENT_TIFF) ? tiff_leaf_crystals(side, leaf) : fits_leaf_crystals(side, leaf);
}

// The next leaf, a grid, begun. A TIFF parent's grid begins with the writer
static int entry_writer_grid(EntryShardWriter *writer, EngineError *error)
{
    return (writer->parent == KREP_PARENT_TIFF) || (fits_shard_grid(&writer->fits, error) == 0L);
}

// the count of tiles of the grid the writer is in. A zarr image's grid comes from zarr_shard_tiles
static unsigned long long entry_writer_tiles(const EntryShardWriter *writer)
{
    if (writer->parent == KREP_PARENT_ZARR)
    {
        return writer->zarr.grid.tiles;
    }
    return (writer->parent == KREP_PARENT_TIFF) ? tiff_grid_tiles(&writer->tiff.grid)
                                                : (writer->fits.grid.tiles_y * writer->fits.grid.tiles_x);
}

// 1 where `tile` of the writer's grid holds one value throughout, which the record alone gives back. A zarr grid has
// no such tile
static int entry_writer_constant(const EntryShardWriter *writer, unsigned long long tile)
{
    if (writer->parent == KREP_PARENT_ZARR)
    {
        return 0;
    }
    return (writer->parent == KREP_PARENT_TIFF) ? (writer->tiff.grid.kinds[tile] == TIFF_GRID_CONSTANT)
                                                : (writer->fits.grid.kinds[tile] == FITS_GRID_CONSTANT);
}

// The extent of the zarr tile `ahead` tiles after the writer's next tile, and the bytes of its elements. The extent
// keeps each axis of the array but its c axis, with the array's letters
static void entry_zarr_tile_extent(const EntryShardWriter *writer, unsigned long long ahead, EngineArrayExtent *extent,
                                   unsigned long long *bytes)
{
    unsigned long long low[ENGINE_ARRAY_RANK];
    unsigned long long high[ENGINE_ARRAY_RANK];
    zarr_shard_tile_box(&writer->zarr, ahead, low, high);
    const EngineArrayExtent *const array = &writer->zarr_layout->extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = extent, .bytes = EMBED_SIZEOF(*extent), .val = 0);
    extent->element_bytes = array->element_bytes;
    extent->element_type = array->element_type;
    *bytes = array->element_bytes;
    for (unsigned int axis = 0u; axis < array->rank; axis += 1u)
    {
        if (axis == writer->zarr.grid.channel_axis)
        {
            continue;
        }
        extent->sizes[extent->rank] = high[axis] - low[axis];
        extent->axes[extent->rank] = array->axes[axis];
        extent->rank += 1u;
        *bytes *= high[axis] - low[axis];
    }
}

// the extent of the tile `ahead` tiles after the writer's next tile, and the bytes of its elements
static void entry_writer_tile_extent(const EntryShardWriter *writer, unsigned long long ahead,
                                     EngineArrayExtent *extent, unsigned long long *bytes)
{
    if (writer->parent == KREP_PARENT_ZARR)
    {
        entry_zarr_tile_extent(writer, ahead, extent, bytes);
        return;
    }
    if (writer->parent == KREP_PARENT_TIFF)
    {
        tiff_grid_tile_extent(&writer->tiff.grid, writer->tiff.tile + ahead, extent, bytes);
        return;
    }
    fits_grid_tile_extent(&writer->fits.grid, writer->fits.tile + ahead, extent, bytes);
}

// The cells that a tiled zarr image holds across many tiles, taken before the writer's next tile. The cursor takes
// its cells on the chunk of that tile, then the writer takes them for each chunk that streams from it. The cursor's
// cells of its chunk before go back first. They then lie under the cells of each tile, and leave no hole as the tiles
// give theirs back. 1, or 0 with the error set
static int entry_zarr_ahead_opened(EntryShardWriter *writer, EngineError *error)
{
    unsigned long long low[ENGINE_ARRAY_RANK];
    unsigned long long high[ENGINE_ARRAY_RANK];
    zarr_shard_tile_box(&writer->zarr, 0ULL, low, high);
    const ZarrReadRequest read = {
        writer->zarr_root, writer->zarr_layout, entry_ingest_tools(), 0ULL, 0ULL, EMBED_NULL, 0ULL, low, high};
    zarr_cursor_opened(writer->zarr_cursor, &read);
    return zarr_shard_ahead_opened(&writer->zarr, error) == 0L;
}

// the elements of the tile `ahead` tiles after the writer's next tile, read from the parent's file at `source` into
// `out`
static int entry_writer_tile_read(const EntryShardWriter *writer, unsigned long long ahead, const char *source,
                                  unsigned char *out, EngineError *error)
{
    if (writer->parent == KREP_PARENT_ZARR)
    {
        // a zarr tile is a box of its array, which the read takes from the array's folder alone
        unsigned long long low[ENGINE_ARRAY_RANK];
        unsigned long long high[ENGINE_ARRAY_RANK];
        zarr_shard_tile_box(&writer->zarr, ahead, low, high);
        EngineArrayExtent extent;
        unsigned long long bytes = 0ULL;
        entry_zarr_tile_extent(writer, ahead, &extent, &bytes);
        const ZarrReadRequest read = {
            writer->zarr_root, writer->zarr_layout, entry_ingest_tools(), 0ULL, 0ULL, out, bytes, low, high};
        const long long got =
            (writer->zarr_cursor != EMBED_NULL) ? zarr_cursor_read(writer->zarr_cursor, &read) : zarr_read(&read);
        return ENGINE_CHECK(got == (long long)bytes, writer->zarr_root, error, ENGINE_ERROR_REQUEST);
    }
    return (writer->parent == KREP_PARENT_TIFF) ? (tiff_grid_tile_read(&writer->tiff.grid, source, entry_ingest_tools(),
                                                                       writer->tiff.tile + ahead, out, error) == 0L)
                                                : (fits_grid_tile_read(&writer->fits.grid, source, entry_ingest_tools(),
                                                                       writer->fits.tile + ahead, out, error) == 0L);
}

// The writer's next tile from its `elements`, or EMBED_NULL for a constant tile, and its next leaf where `tile` is 0. A
// TIFF parent takes no leaf outside its grid
static int entry_writer_put(EntryShardWriter *writer, int tile, unsigned char *elements, unsigned long long count,
                            EngineError *error)
{
    if (writer->parent == KREP_PARENT_TIFF)
    {
        return ENGINE_CHECK(tile != 0, writer, error, ENGINE_ERROR_LOGIC) &&
               (tiff_shard_tile(&writer->tiff, elements, count, error) == 0L);
    }
    if (writer->parent == KREP_PARENT_ZARR)
    {
        return (tile != 0) ? (zarr_shard_tile(&writer->zarr, elements, count, error) == 0L)
                           : (zarr_shard_image(&writer->zarr, elements, count, error) == 0L);
    }
    return (tile != 0) ? (fits_shard_tile(&writer->fits, elements, count, error) == 0L)
                       : (fits_shard_leaf(&writer->fits, elements, count, error) == 0L);
}

// The writer's end where `ok`: the bytes after its last piece, and the file's bytes, or -1. Every cell the writer
// holds goes, ended or not. A FITS writer lets its grid's cell go before its end, and a TIFF writer after
static long long entry_writer_ended(EntryShardWriter *writer, int ok, EngineError *error)
{
    if (writer->parent == KREP_PARENT_TIFF)
    {
        const long long whole = ok ? tiff_shard_ended(&writer->tiff, error) : -1LL;
        tiff_shard_released(&writer->tiff);
        return whole;
    }
    if (writer->parent == KREP_PARENT_ZARR)
    {
        const long long whole = ok ? zarr_shard_ended(&writer->zarr, error) : -1LL;
        zarr_shard_released(&writer->zarr);
        return whole;
    }
    fits_shard_released(&writer->fits);
    return ok ? fits_shard_ended(&writer->fits, error) : -1LL;
}

// The crystal of `host_lanes`, an image of the shard's parent or a tile of one, of `extent` with the head `written`
// holds: its parent and lane offset. The call codes it, seals it against the parent's construction set and puts it in
// a cell of its own as the shard keeps it. It then reads the crystal from that cell, rebuilds it against the lanes,
// and puts it on the shard after the parts before it. `part_bytes` and `part_crc` take its bytes and their CRC-32,
// which the read back checks. The lanes go back, and `*rebuilt` takes the rebuilt lanes, a temporary cell of the
// caller's to give back
static int entry_shard_part(const EntryCrystalIngest *ingest, const EngineSideBytes *side, EntryShardWriter *writer,
                            unsigned short *host_lanes, EngineStream *written, unsigned short **rebuilt,
                            unsigned long long *part_bytes, unsigned long long *part_crc, EngineSignum *root)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    *rebuilt = EMBED_NULL;
    const unsigned long long lanes = entry_lanes(written->extent);
    const unsigned long long lane_offset = written->lane_offset;
    const EngineParent parent = written->parent;
    const unsigned long long basis = written->basis;
    unsigned long long extent[4];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = written->extent, .bytes = EMBED_SIZEOF(extent));
    unsigned int floors = 0u;
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
    // the part's own cells hold the stream until the shard's cell takes a copy. A part on a worker of its own then
    // shares no cell with another
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head.extent, .src = extent, .bytes = EMBED_SIZEOF(head.extent));
    head.lane_offset = lane_offset;
    head.leaves = side->leaves;
    head.parent = parent;
    head.basis = basis;
    unsigned int kept = 0u;
    int ok = ENGINE_CHECK(lanes != 0ULL, extent, error, ENGINE_ERROR_REQUEST) &&
             entry_formed(host_lanes, &head, ingest->prefer, writer->base, 0, EMBED_NULL, &cells, written, &floors,
                          &kept, error);
    record->forms |= kept;
    ok = ok && entry_seal_make(host_lanes, written, side, &seal, error);
    const unsigned long long bytes = ok ? krep_crystal_bytes(written, writer->base) : 0ULL;
    // the crystal's bytes end with this call: a cell of the temporary tier
    unsigned char *const cell =
        ok ? (unsigned char *)platform_cell_taken((embed_word)bytes + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(cell != EMBED_NULL, &cell, error, ENGINE_ERROR_RESOURCE);
    VerbaLinea line = mmgr_line_over((char *)cell, (embed_word)bytes + 1u);
    ok = ok && krep_crystal_put(&line, written, &seal, writer->base, error) &&
         ENGINE_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == bytes), &line, error, ENGINE_ERROR_LOGIC);
    record->crystal_written = ok ? 1ULL : 0ULL;
    compression_cells_release(&cells);

    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
    EngineSeal back_seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &back_seal, .bytes = EMBED_SIZEOF(back_seal), .val = 0);
    KrepFileRead read = {cell, bytes, 0ULL, 0};
    unsigned short *const again =
        ok ? (unsigned short *)platform_cell_cleared(lanes, EMBED_SIZEOF(unsigned short),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(again != EMBED_NULL, &again, error, ENGINE_ERROR_RESOURCE) &&
         krep_crystal_parse(&read, &file, &back_seal, writer->base, error) &&
         entry_seal_shared(side, &back_seal, error) &&
         ENGINE_CHECK((EMBED_CALL(memor.cmp, MemoriaCfg, .src = file.extent, .other = extent,
                                  .bytes = EMBED_SIZEOF(extent)) == 0) &&
                          (file.chunks == written->chunks) && (file.bits == written->bits) &&
                          (file.lane_offset == written->lane_offset) && (file.leaves == written->leaves) &&
                          (file.basis == written->basis) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file.parent, .other = &written->parent,
                                      .bytes = EMBED_SIZEOF(file.parent)) == 0) &&
                          entry_signum_same(&back_seal.roots[ENGINE_SEAL_SAMPLE], &seal.roots[ENGINE_SEAL_SAMPLE]),
                      &file, error, ENGINE_ERROR_LOGIC) &&
         entry_crystal_verify(&file, side, &back_seal, host_lanes, again, record, error) &&
         ENGINE_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_lanes, .other = again,
                                 .bytes = (embed_word)lanes * EMBED_SIZEOF(unsigned short)) == 0,
                      again, error, ENGINE_ERROR_LOGIC);
    krep_crystal_release(&file);
    krep_seal_release(&back_seal);
    const KrepShardPart part = {KSH_PART_CRYSTAL, cell, bytes, 0ULL};
    ok = ok && (krep_shard_appended(ingest->crystal, &part, error) != 0);
    if (ok)
    {
        entry_base_taken(writer, written);
    }
    *part_bytes = bytes;
    *part_crc = ok ? zip_crc32(cell, bytes) : 0ULL;
    platform_cell_released(cell, platform_place_g_program_owner);
    // the source lanes go back before the caller takes the elements: the elements and the writer's span then reach no
    // higher than the lanes did
    platform_cell_released(host_lanes, platform_place_g_program_owner);
    record->floors = (floors > record->floors) ? floors : record->floors;
    *root = seal.roots[ENGINE_SEAL_SAMPLE];
    krep_seal_release(&seal);
    if (!ok)
    {
        platform_cell_released(again, platform_place_g_program_owner);
        return 0;
    }
    *rebuilt = again;
    return 1;
}

// The rebuilt lanes of a part put back as its parent's elements and handed to the writer. A whole image goes as its
// leaf, and a tile of a grid as the grid's next tile. The lanes and the elements go back
static int entry_shard_handed(const EngineStream *written, unsigned short *rebuilt, EntryShardWriter *writer, int tile,
                              EngineError *error)
{
    const unsigned long long lanes = entry_lanes(written->extent);
    const unsigned long long count = lanes / entry_parent_planes(written->parent.element);
    const unsigned long long element_bytes = count * KREP_PARENT_ELEMENT_BYTES(written->parent.element);
    // the elements end with this call: a cell of the temporary tier
    unsigned char *const elements = (unsigned char *)platform_cell_taken(
        (embed_word)element_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // A zarr image is one channel of its array, and the writer places each chunk by its record. Its elements are thus
    // those of the array with a c axis 1 long, as the parent's shape gives them for one channel
    EngineStream image = *written;
    image.parent.channels = (written->parent.format == KREP_PARENT_ZARR) ? 1ULL : written->parent.channels;
    int ok = ENGINE_CHECK(elements != EMBED_NULL, &elements, error, ENGINE_ERROR_RESOURCE) &&
             entry_parent_elements(rebuilt, &image, elements, element_bytes, error);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    const unsigned long long back_begun = platform_clock_ns();
    ok = ok && entry_writer_put(writer, tile, elements, element_bytes, error);
    entry_phase_timed(ENTRY_PHASE_WRITE_BACK, back_begun);
    platform_cell_released(elements, platform_place_g_program_owner);
    return ok;
}

// The crystal of the image `member` names in the shard's parent at `channel`, read whole. Its elements go to the
// parent's writer as the next leaf or image
static int entry_shard_crystal(const EntryCrystalIngest *ingest, const char *member, unsigned int channel,
                               const EngineSideBytes *side, EntryShardWriter *writer, unsigned long long *part_bytes,
                               unsigned long long *part_crc, EngineSignum *root, unsigned long long *raw_bytes)
{
    EngineError *const error = ingest->error;
    unsigned long long lane_offset = 0ULL;
    EngineParent parent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parent, .bytes = EMBED_SIZEOF(parent), .val = 0);
    EngineSourceRequest source;
    source.path = ingest->source;
    source.member = member;
    source.axes = ingest->axes;
    source.channel = channel;
    source.side = EMBED_NULL;
    source.lane_offset = &lane_offset;
    source.parent = &parent;
    source.error = error;
    EngineStream written;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &written, .bytes = EMBED_SIZEOF(written), .val = 0);
    unsigned short *host_lanes = EMBED_NULL;
    const unsigned long long read_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(engine_source_read(&source, written.extent, &host_lanes) == 0L, ingest->source, error,
                          ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(parent.format == writer->parent, &parent, error, ENGINE_ERROR_REQUEST);
    entry_phase_timed(ENTRY_PHASE_READ, read_begun);
    if (!ok)
    {
        platform_cell_released(host_lanes, platform_place_g_program_owner);
        return 0;
    }
    written.lane_offset = lane_offset;
    written.parent = parent;
    *raw_bytes += entry_lanes(written.extent) * 2ULL;
    unsigned short *rebuilt = EMBED_NULL;
    return entry_shard_part(ingest, side, writer, host_lanes, &written, &rebuilt, part_bytes, part_crc, root) &&
           entry_shard_handed(&written, rebuilt, writer, 0, error);
}

// A grid tile's head in the crystal's words: its lanes' extent over t z y x, its parent of the format `parent` and
// its lane offset. The source read (engine_source_read) gives the same head for an image of the tile's extent.
// The return is 1, or 0 where an axis is not t, z, y or x
static int entry_tile_head(const EngineArrayExtent *extent, unsigned int parent, EngineStream *head, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = head, .bytes = EMBED_SIZEOF(*head), .val = 0);
    head->parent.format = parent;
    head->parent.element = KREP_PARENT_ELEMENT(extent->element_bytes, extent->element_type);
    head->parent.channels = 1ULL;
    int ok = (extent->rank != 0u) && (extent->rank <= 4u);
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        head->extent[target] = 1ULL;
    }
    for (unsigned int axis = 0u; ok && (axis < extent->rank); axis += 1u)
    {
        const char letter = extent->axes[axis];
        head->parent.axes |= (unsigned long long)(unsigned char)letter << (8u * axis);
        const int target = (letter == 't') ? 0 : (letter == 'z') ? 1 : (letter == 'y') ? 2 : (letter == 'x') ? 3 : -1;
        ok = target >= 0;
        head->extent[(target >= 0) ? target : 0] = extent->sizes[axis];
    }
    // a wide element's planes lie along t, each a tower of its own (engine_source_read)
    head->extent[0] *= entry_parent_planes(head->parent.element);
    head->lane_offset = (extent->element_type == ENGINE_ELEMENT_SIGNED) ? 0x8000ULL : 0ULL;
    return ENGINE_CHECK(ok, extent, error, ENGINE_ERROR_REQUEST);
}

// The lanes of the tile `ahead` tiles after the writer's next tile, as a crystal of it counts them
static unsigned long long entry_tile_lanes(const EntryShardWriter *writer, unsigned long long ahead)
{
    EngineArrayExtent extent;
    unsigned long long bytes = 0ULL;
    entry_writer_tile_extent(writer, ahead, &extent, &bytes);
    const unsigned long long element = KREP_PARENT_ELEMENT(extent.element_bytes, extent.element_type);
    return (bytes / extent.element_bytes) * entry_parent_planes(element);
}

// The tile `ahead` tiles after the writer's next tile, read from the parent's file by its rows. `written` takes its
// head, and `*host_lanes` its lanes in a new cell on the tier `tier`. `raw_bytes` counts its lanes. 1, or 0 with the
// error set, and the call then keeps no cell
static int entry_tile_read(const EntryCrystalIngest *ingest, const EntryShardWriter *writer, unsigned long long ahead,
                           int tier, EngineStream *written, unsigned short **host_lanes, unsigned long long *raw_bytes)
{
    EngineError *const error = ingest->error;
    EngineArrayExtent extent;
    unsigned long long bytes = 0ULL;
    entry_writer_tile_extent(writer, ahead, &extent, &bytes);
    int ok = entry_tile_head(&extent, writer->parent, written, error);
    const unsigned long long lanes = ok ? entry_lanes(written->extent) : 0ULL;
    // the lanes first and the file's bytes above them, which go back first, and so the temporary tier ends level
    unsigned short *const taken =
        ok ? (unsigned short *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, tier)
           : EMBED_NULL;
    unsigned char *const elements =
        (taken != EMBED_NULL) ? (unsigned char *)platform_cell_taken(
                                    (embed_word)bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                              : EMBED_NULL;
    const unsigned long long read_begun = platform_clock_ns();
    ok = ok &&
         ENGINE_CHECK((taken != EMBED_NULL) && (elements != EMBED_NULL), &elements, error, ENGINE_ERROR_RESOURCE) &&
         entry_writer_tile_read(writer, ahead, ingest->source, elements, error) &&
         entry_parent_lanes(elements, bytes, written, taken, error);
    entry_phase_timed(ENTRY_PHASE_READ, read_begun);
    platform_cell_released(elements, platform_place_g_program_owner);
    if (!ok)
    {
        platform_cell_released(taken, platform_place_g_program_owner);
        return 0;
    }
    *raw_bytes += lanes * 2ULL;
    *host_lanes = taken;
    return 1;
}

// The crystal of the grid's next tile, read from the parent's file by its rows. Its elements go to the writer as that
// tile
static int entry_shard_tile(const EntryCrystalIngest *ingest, const EngineSideBytes *side, EntryShardWriter *writer,
                            unsigned long long *part_bytes, unsigned long long *part_crc, EngineSignum *root,
                            unsigned long long *raw_bytes)
{
    EngineStream written;
    unsigned short *host_lanes = EMBED_NULL;
    if (!entry_tile_read(ingest, writer, 0ULL, PLATFORM_TIER_TEMPORARY, &written, &host_lanes, raw_bytes))
    {
        return 0;
    }
    unsigned short *rebuilt = EMBED_NULL;
    return entry_shard_part(ingest, side, writer, host_lanes, &written, &rebuilt, part_bytes, part_crc, root) &&
           entry_shard_handed(&written, rebuilt, writer, 1, ingest->error);
}

// The raw bytes of a constant tile of the grid, as a crystal of it would count its lanes
static unsigned long long entry_tile_raw(const EntryShardWriter *writer)
{
    return entry_tile_lanes(writer, 0ULL) * 2ULL;
}

// The tiles of one batch of a grid at most, whose large floors one launch of the device codes
#define ENTRY_BATCH_TILES 16u

// The bytes that a tile of a batch holds on the host for each of its lanes while other tiles of the batch work. Its
// source lanes take 2 and its encode's room 2. Its byte form takes 2 (entry_batch_formed). Its crystal takes 2, and
// the crystal that the read back parses 2
#define ENTRY_BATCH_LANE_BYTES 10ULL

// The planes of a tile at most, one slot of the device to each: an element of 8 bytes has 4 (entry_parent_planes)
#define ENTRY_BATCH_PLANES 4u

// the slots of one launch at most
#define ENTRY_BATCH_SLOTS (ENTRY_BATCH_TILES * ENTRY_BATCH_PLANES)

// One tile of a batch from its read to its hand to the writer. A constant tile holds nothing, and goes to the writer
// in its place. The cells of a tile are on the persistent tier, as they last across the work of the other tiles. The
// check of the read back builds the fresh seal, and the tile keeps it from the check's open to its close
typedef struct
{
    int constant;
    int opened;
    EngineStream written;
    unsigned short *host_lanes;
    CompressionCells cells;
    CompressionPending pending;
    unsigned int floors;
    EngineSeal seal;
    unsigned char *crystal;
    unsigned long long bytes;
    EngineStream file;
    EngineSeal back_seal;
    EngineSeal fresh;
} EntryBatchTile;

// The tiles that one batch of the grid holds at most on the host. A tile of `lanes` lanes takes
// ENTRY_TILE_LANE_BYTES a lane while it works, and each other tile of the batch ENTRY_BATCH_LANE_BYTES. The budget is
// `lanes_most` lanes at ENTRY_TILE_LANE_BYTES each
static unsigned int entry_batch_most(unsigned long long lanes_most, unsigned long long lanes)
{
    const unsigned long long others =
        ((lanes != 0ULL) && (lanes_most > lanes))
            ? (((lanes_most - lanes) * ENTRY_TILE_LANE_BYTES) / (lanes * ENTRY_BATCH_LANE_BYTES))
            : 0ULL;
    return (others >= (ENTRY_BATCH_TILES - 1u)) ? ENTRY_BATCH_TILES : (unsigned int)(others + 1ULL);
}

// Every cell that the tile holds back to its pool, and the tile then holds none
static void entry_batch_dropped(EntryBatchTile *tile)
{
    compression_pending_released(&tile->pending);
    compression_cells_release(&tile->cells);
    if (tile->opened != 0)
    {
        krep_seal_release(&tile->fresh);
        tile->opened = 0;
    }
    krep_crystal_release(&tile->file);
    krep_seal_release(&tile->back_seal);
    krep_seal_release(&tile->seal);
    platform_cell_released(tile->crystal, platform_place_g_program_owner);
    platform_cell_released(tile->host_lanes, platform_place_g_program_owner);
    tile->crystal = EMBED_NULL;
    tile->host_lanes = EMBED_NULL;
}

// The read, the lift and the begin of the code of the tile `ahead` tiles after the writer's next tile. The large
// floors of the code wait in the slots of the device. 1, or 0 with the error set
static int entry_batch_begun(const EntryCrystalIngest *ingest, const EngineSideBytes *side,
                             const EntryShardWriter *writer, unsigned long long ahead, EntryBatchTile *tile,
                             unsigned long long *raw_bytes)
{
    EngineError *const error = ingest->error;
    if (!entry_tile_read(ingest, writer, ahead, PLATFORM_TIER_PERSISTENT, &tile->written, &tile->host_lanes, raw_bytes))
    {
        return 0;
    }
    EngineStream *const written = &tile->written;
    const unsigned long long lanes = entry_lanes(written->extent);
    const unsigned long long lane_offset = written->lane_offset;
    const EngineParent parent = written->parent;
    const unsigned long long basis = written->basis;
    unsigned long long extent[4];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = written->extent, .bytes = EMBED_SIZEOF(extent));
    const unsigned int planes = entry_parent_planes(parent.element);
    int *const coefficients = (int *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok =
        ENGINE_CHECK((lanes != 0ULL) && (planes <= ENTRY_BATCH_PLANES), extent, error, ENGINE_ERROR_REQUEST) &&
        entry_iapx_lifted(tile->host_lanes, extent, planes, coefficients, &tile->floors, error) &&
        entry_iapx_code_begun(coefficients, extent, planes, &tile->cells, written, &tile->pending, error);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    written->lane_offset = lane_offset;
    written->leaves = side->leaves;
    written->parent = parent;
    written->basis = basis;
    return ok;
}

// whether the forms of a tile's words code in its batch's pass: a tile of samples, on no basis
static int entry_batch_formable(const EntryBatchTile *tile)
{
    return (tile->constant == 0) && (KREP_BASIS_RULE(tile->written.basis) == TOWER_LEVEL_NONE);
}

// The first pass of the forms of the words of each tile of a batch, after their code on the device. The workers of
// kcr's ring code each tile's byte form. This thread codes each tile's flat form meanwhile. The byte forms then wait in
// `ahead` for the last pass (entry_formed).
//
// The byte forms are in the cell `*codes`, and the caller gives it back after the seals. The pass runs where the set of
// the words holds the flat form or the byte form, and then `*ran` is 1. 1, or 0 with the error set
static int entry_batch_formed(const EntryCrystalIngest *ingest, EntryBatchTile *batch, unsigned int count,
                              unsigned char **codes, EntryBytesAhead *ahead, int *ran)
{
    EngineError *const error = ingest->error;
    const unsigned int word_forms = entry_word_forms(ingest->prefer);
    const int bytes = (word_forms & ENTRY_FORM_BYTES) != 0u;
    *codes = EMBED_NULL;
    *ran = (word_forms & (ENTRY_FORM_FLAT | ENTRY_FORM_BYTES)) != 0u;
    if (*ran == 0)
    {
        return 1;
    }
    CompressionBytesInput inputs[ENTRY_BATCH_TILES];
    unsigned int inputs_count = 0u;
    unsigned long long room = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ahead[at].code = EMBED_NULL;
        ahead[at].length = ~0ULL;
        if (bytes && entry_batch_formable(&batch[at]))
        {
            const unsigned long long raw = 2ULL * entry_lanes(batch[at].written.extent);
            // Explicit cast reads the lanes as their bytes, low byte first, as this host orders them
            inputs[inputs_count].in = (const unsigned char *)batch[at].host_lanes;
            inputs[inputs_count].count = raw;
            inputs[inputs_count].out = EMBED_NULL;
            inputs[inputs_count].length = room;
            inputs_count += 1u;
            room += compression_bytes_bound(raw);
        }
    }
    // the byte forms of the batch end after the seals, inside the ingest's call: a cell of the temporary tier
    *codes = (room != 0ULL) ? (unsigned char *)platform_cell_taken((embed_word)room, platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY)
                            : EMBED_NULL;
    int ok = (room == 0ULL) || ENGINE_CHECK(*codes != EMBED_NULL, codes, error, ENGINE_ERROR_RESOURCE);
    // each input's room starts at the place in its length
    for (unsigned int input = 0u; ok && (input < inputs_count); input += 1u)
    {
        inputs[input].out = *codes + inputs[input].length;
    }
    CompressionBytesPending pending = {EMBED_NULL};
    ok = ok && compression_bytes_begun(inputs, inputs_count, &pending, error);
    const unsigned int first = word_forms & (ENTRY_FORM_WORDS | ENTRY_FORM_FLAT);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        EntryBatchTile *const one = &batch[at];
        unsigned int kept = 0u;
        ok = !entry_batch_formable(one) ||
             entry_iapx_formed(one->host_lanes, entry_parent_planes(one->written.parent.element), first, EMBED_NULL,
                               &one->cells, &one->written, &kept, error);
    }
    // the end runs after a failure too, as its workers read the lanes and write the cell of the codes
    const unsigned long long bytes_begun = platform_clock_ns();
    ok = compression_bytes_ended(&pending, error) && ok;
    entry_phase_timed(ENTRY_PHASE_BYTES, bytes_begun);
    unsigned int input = 0u;
    for (unsigned int at = 0u; ok && bytes && (at < count); at += 1u)
    {
        if (entry_batch_formable(&batch[at]))
        {
            ahead[at].code = inputs[input].out;
            ahead[at].length = inputs[input].length;
            input += 1u;
        }
    }
    return ok;
}

// The tile's code ended, then its seal, and its crystal put in a cell of its own as the shard keeps it. The crystal
// read back from that cell opens its check, and its decode begins in the slots of the device. `ahead`, where not
// EMBED_NULL, holds the tile's byte form after its batch's pass of the forms (entry_batch_formed). 1, or 0 with the
// error set
static int entry_batch_sealed(const EntryCrystalIngest *ingest, const EngineSideBytes *side, EntryShardWriter *writer,
                              EntryBatchTile *tile, const EntryBytesAhead *ahead)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    EngineStream *const written = &tile->written;
    unsigned long long extent[4];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = written->extent, .bytes = EMBED_SIZEOF(extent));
    // The batch coded the words on the device before this call, whatever the goal. The head names no form, as the
    // batch's pass can leave a form other than the tower in the stream
    EngineStream head = *written;
    head.basis = KREP_BASIS_FORMED(head.basis, (unsigned long long)KREP_FORM_TOWER);
    unsigned int kept = 0u;
    int ok = entry_formed(tile->host_lanes, &head, ingest->prefer, writer->base, 1, ahead, &tile->cells, written,
                          &tile->floors, &kept, error) &&
             entry_seal_make(tile->host_lanes, written, side, &tile->seal, error);
    record->forms |= kept;
    tile->bytes = ok ? krep_crystal_bytes(written, writer->base) : 0ULL;
    // The tile holds its crystal until its batch drops it, inside the ingest's call. It outlasts this call, and so it
    // is on the persistent tier
    tile->crystal = ok ? (unsigned char *)platform_cell_taken((embed_word)tile->bytes + 1u,
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                       : EMBED_NULL;
    ok = ok && ENGINE_CHECK(tile->crystal != EMBED_NULL, &tile->crystal, error, ENGINE_ERROR_RESOURCE);
    VerbaLinea line = mmgr_line_over((char *)tile->crystal, (embed_word)tile->bytes + 1u);
    ok = ok && krep_crystal_put(&line, written, &tile->seal, writer->base, error) &&
         ENGINE_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == tile->bytes), &line, error,
                      ENGINE_ERROR_LOGIC);
    record->crystal_written = ok ? 1ULL : 0ULL;
    compression_cells_release(&tile->cells);
    KrepFileRead read = {tile->crystal, tile->bytes, 0ULL, 0};
    EngineStream *const file = &tile->file;
    ok = ok && krep_crystal_parse(&read, file, &tile->back_seal, writer->base, error);
    if (ok)
    {
        entry_base_taken(writer, written);
    }
    ok = ok && entry_seal_shared(side, &tile->back_seal, error) &&
         ENGINE_CHECK(
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = file->extent, .other = extent, .bytes = EMBED_SIZEOF(extent)) ==
              0) &&
                 (file->chunks == written->chunks) && (file->bits == written->bits) &&
                 (file->lane_offset == written->lane_offset) && (file->leaves == written->leaves) &&
                 (file->basis == written->basis) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &file->parent, .other = &written->parent,
                             .bytes = EMBED_SIZEOF(file->parent)) == 0) &&
                 entry_signum_same(&tile->back_seal.roots[ENGINE_SEAL_SAMPLE], &tile->seal.roots[ENGINE_SEAL_SAMPLE]),
             file, error, ENGINE_ERROR_LOGIC) &&
         entry_crystal_opened(file, side, &tile->back_seal, &tile->fresh, record, error);
    tile->opened = ok;
    return ok && entry_iapx_decode_begun(file, &tile->pending, error);
}

// The tile's decode ended after the launch, its lanes rebuilt and checked against its seal and its source lanes. Its
// crystal then goes on the shard after the parts before it, and its elements go to the writer. `part_bytes` and
// `part_crc` take the crystal's bytes and their CRC-32, and `root` its sample root. The tile's cells go back. 1, or 0
// with the error set
static int entry_batch_ended(const EntryCrystalIngest *ingest, EntryShardWriter *writer, EntryBatchTile *tile,
                             unsigned long long *part_bytes, unsigned long long *part_crc, EngineSignum *root)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    const unsigned long long lanes = entry_lanes(tile->written.extent);
    unsigned short *const again = (unsigned short *)platform_cell_cleared(
        lanes, EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok =
        ENGINE_CHECK(again != EMBED_NULL, &again, error, ENGINE_ERROR_RESOURCE) &&
        entry_iapx_decode_ended(&tile->file, &tile->pending, tile->host_lanes, again, &record->voxels_differ, error);
    if (ok != 0)
    {
        tile->opened = 0;
        ok = entry_crystal_closed(&tile->file, &tile->back_seal, &tile->fresh, again, record, error) &&
             ENGINE_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = tile->host_lanes, .other = again,
                                     .bytes = (embed_word)lanes * EMBED_SIZEOF(unsigned short)) == 0,
                          again, error, ENGINE_ERROR_LOGIC);
    }
    const KrepShardPart part = {KSH_PART_CRYSTAL, tile->crystal, tile->bytes, 0ULL};
    ok = ok && (krep_shard_appended(ingest->crystal, &part, error) != 0);
    *part_bytes = tile->bytes;
    *part_crc = ok ? zip_crc32(tile->crystal, tile->bytes) : 0ULL;
    record->floors = (tile->floors > record->floors) ? tile->floors : record->floors;
    *root = tile->seal.roots[ENGINE_SEAL_SAMPLE];
    entry_batch_dropped(tile);
    if (!ok)
    {
        platform_cell_released(again, platform_place_g_program_owner);
        return 0;
    }
    return entry_shard_handed(&tile->written, again, writer, 1, error);
}

// The `tiles` tiles of a grid on the device, in batches. Each batch reads, lifts and begins the code of its tiles,
// and one launch codes the large floors of them all. Each tile's crystal then seals, puts and begins its decode, and
// one launch decodes the large floors of them all. Each tile then ends its decode and goes to the writer, in the
// grid's order. A batch takes tiles while the host's budget and the room of the device for a lift hold.
//
// `crystal` counts the crystals, and `part_bytes`, `part_crc` and `roots` take each one's bytes, CRC-32 and sample
// root. 1, or 0 with the error set
static int entry_shard_grid(const EntryCrystalIngest *ingest, const EngineSideBytes *side, EntryShardWriter *writer,
                            unsigned long long tiles, unsigned long long *part_bytes, unsigned long long *part_crc,
                            EngineSignum *roots, unsigned long long *crystal, unsigned long long *raw_bytes)
{
    EngineError *const error = ingest->error;
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    EntryBatchTile batch[ENTRY_BATCH_TILES];
    void *launch[ENTRY_BATCH_SLOTS];
    // the construction set holds its part of the budget for the whole run. A TIFF grid's working bytes and a zarr
    // image's streamed chunks also hold theirs, as entry_tiff_grid counts them
    const unsigned long long held = krep_construction_held(side) +
                                    ((writer->parent == KREP_PARENT_TIFF) ? tiff_grid_working(side, 0ULL) : 0ULL) +
                                    ((writer->parent == KREP_PARENT_ZARR) ? zarr_shard_working(side) : 0ULL);
    const unsigned long long held_lanes = (held + ENTRY_TILE_LANE_BYTES - 1ULL) / ENTRY_TILE_LANE_BYTES;
    const unsigned long long left = (held_lanes < ingest->lanes_most) ? (ingest->lanes_most - held_lanes) : 0ULL;
    int ok = 1;
    unsigned long long tile = 0ULL;
    while (ok && (tile < tiles))
    {
        // A zarr chunk that streams takes its cells before the batch reads a tile, and so they lie under the batch's
        // cells. A batch then ends before a tile that starts such a chunk
        const int zarr = writer->parent == KREP_PARENT_ZARR;
        ok = !zarr || entry_zarr_ahead_opened(writer, error);
        const unsigned long long open = zarr ? zarr_shard_tiles_open(&writer->zarr) : ENTRY_BATCH_TILES;
        const unsigned int fits = entry_batch_most(left, entry_tile_lanes(writer, 0ULL));
        // Explicit cast: the count is below ENTRY_BATCH_TILES on this side, an unsigned int
        const unsigned int most = (open < fits) ? (unsigned int)open : fits;
        unsigned int count = 0u;
        unsigned long long widest = 0ULL;
        int room = 1;
        while (ok && room && (count < most) && ((tile + count) < tiles))
        {
            EntryBatchTile *const one = &batch[count];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = one, .bytes = EMBED_SIZEOF(*one), .val = 0);
            one->constant = entry_writer_constant(writer, tile + count);
            const unsigned long long lanes = entry_tile_lanes(writer, count);
            widest = (!one->constant && (lanes > widest)) ? lanes : widest;
            *raw_bytes += one->constant ? (lanes * 2ULL) : 0ULL;
            ok = one->constant || entry_batch_begun(ingest, side, writer, count, one, raw_bytes);
            count += 1u;
            // the next tile's lift takes the device's room beside the slots that the batch holds
            room = one->constant || ((tile + count) >= tiles) ||
                   entry_device_room(entry_tile_lanes(writer, count) * ENTRY_DEVICE_LANE_BYTES);
        }
        unsigned int filled = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            filled = compression_pending_slots(&batch[at].pending, launch, filled, ENTRY_BATCH_SLOTS);
        }
        const unsigned long long code_begun = platform_clock_ns();
        ok = ok && ENGINE_CHECK(slots->ran(launch, filled), launch, error, ENGINE_ERROR_RESOURCE);
        entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
        // every code ends before the decodes begin, and so their slots go back first
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            EntryBatchTile *const one = &batch[at];
            ok = ok && (one->constant ||
                        entry_iapx_code_ended(one->written.extent, entry_parent_planes(one->written.parent.element),
                                              &one->cells, &one->written, &one->pending, error));
            compression_pending_released(&one->pending);
        }
        // the first pass of the words' forms, its byte forms on the workers of a ring beside its flat forms
        unsigned char *codes = EMBED_NULL;
        EntryBytesAhead ahead[ENTRY_BATCH_TILES];
        int ran = 0;
        ok = ok && entry_batch_formed(ingest, batch, count, &codes, ahead, &ran);
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            EntryBatchTile *const one = &batch[at];
            ok = one->constant || entry_batch_sealed(ingest, side, writer, one, (ran != 0) ? &ahead[at] : EMBED_NULL);
            // a decode that leaves the device no room for a lower decodes at once at its end
            if (ok && !one->constant && (one->pending.state != EMBED_NULL) &&
                !entry_device_room(widest * ENTRY_DEVICE_LANE_BYTES))
            {
                compression_pending_released(&one->pending);
            }
        }
        platform_cell_released(codes, platform_place_g_program_owner);
        filled = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            filled = compression_pending_slots(&batch[at].pending, launch, filled, ENTRY_BATCH_SLOTS);
        }
        const unsigned long long decode_begun = platform_clock_ns();
        ok = ok && ENGINE_CHECK(slots->ran(launch, filled), launch, error, ENGINE_ERROR_RESOURCE);
        entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            EntryBatchTile *const one = &batch[at];
            if (ok && one->constant)
            {
                ok = entry_writer_put(writer, 1, EMBED_NULL, 0ULL, error);
            }
            else if (ok)
            {
                ok = entry_batch_ended(ingest, writer, one, &part_bytes[*crystal], &part_crc[*crystal],
                                       &roots[*crystal]);
                *crystal += 1ULL;
            }
            else
            {
                entry_batch_dropped(one);
            }
        }
        tile += count;
    }
    return ok;
}

// The construction set of a FITS parent's shard: `*places` takes a cell of the place of each image unit, and
// `*images_count` their count. Each image over the budget goes as a grid. 1, or 0 with the error set
static int entry_fits_shard_side(const EntryCrystalIngest *ingest, unsigned long long **places,
                                 unsigned long long *images_count, EngineSideBytes *side)
{
    EngineError *const error = ingest->error;
    FitsImagesRequest images = {ingest->source, entry_ingest_tools(), EMBED_NULL, 0ULL, images_count, error};
    int ok = ENGINE_CHECK(fits_images(&images) == 0L, ingest->source, error, ENGINE_ERROR_REQUEST);
    const embed_word image_cells = (embed_word)*images_count + 1u;
    // The places last until the ingest ends, on the persistent tier. The sides end with this call, on the temporary
    // tier
    *places = ok ? (unsigned long long *)platform_cell_cleared(image_cells, EMBED_SIZEOF(unsigned long long),
                                                               platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                 : EMBED_NULL;
    unsigned long long *const sides =
        ok ? (unsigned long long *)platform_cell_cleared(image_cells, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK((*places != EMBED_NULL) && (sides != EMBED_NULL), places, error, ENGINE_ERROR_RESOURCE);
    images.places = *places;
    images.capacity = *images_count;
    int tiled = 0;
    ok = ok && (fits_images(&images) == 0L) &&
         entry_shard_sides(ingest->source, *places, *images_count, ingest->lanes_most, sides, &tiled, error) &&
         ENGINE_CHECK((*images_count >= 2ULL) || (tiled != 0), ingest->source, error, ENGINE_ERROR_REQUEST);
    const FitsShardRequest shard = {ingest->source, entry_ingest_tools(), *places, *images_count, side, error, sides};
    ok = ok && (fits_shard_side(&shard) == 0L);
    platform_cell_released(sides, platform_place_g_program_owner);
    return ok;
}

// The crystals an ingest put on a shard: their count, and the bytes and CRC-32 of each part. One cell past the
// crystals is for the construction set. `roots` holds each crystal's sample root, and `raw_bytes` the lanes' bytes
typedef struct
{
    unsigned long long count;
    unsigned long long *part_bytes;
    unsigned long long *part_crc;
    const EngineSignum *roots;
    unsigned long long raw_bytes;
} EntryShardParts;

// The construction set `side` put on the shard after its crystals, and the shard ended, where `ok`. The record takes
// the shard's root and its bytes. 1, or 0 with the error set
static int entry_shard_closed(const EntryCrystalIngest *ingest, const EngineSideBytes *side,
                              const EntryShardParts *parts, int ok)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    const unsigned long long count = parts->count;
    unsigned long long *const part_bytes = parts->part_bytes;
    unsigned long long *const part_crc = parts->part_crc;
    const embed_word cells = (embed_word)count + 1u;
    // the construction set follows the crystals, a part of its own as the .kcs file beside a crystal is
    const unsigned long long construction = ok ? krep_construction_bytes(side) : 0ULL;
    // the set, the index read back and each part's bytes end with this call: cells of the temporary tier
    unsigned char *const set =
        ok ? (unsigned char *)platform_cell_taken((embed_word)construction + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(set != EMBED_NULL, &set, error, ENGINE_ERROR_RESOURCE);
    VerbaLinea line = mmgr_line_over((char *)set, (embed_word)construction + 1u);
    ok = ok && krep_construction_put(&line, side, error) &&
         ENGINE_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == construction), &line, error,
                      ENGINE_ERROR_LOGIC);
    const KrepShardPart construction_part = {KSH_PART_CONSTRUCTION, set, construction, 0ULL};
    ok = ok && (krep_shard_appended(ingest->crystal, &construction_part, error) != 0);
    // the end runs where the shard failed too, and takes away a sealed shard beside its place
    ok = (krep_shard_ended(ingest->crystal, ok, error) != 0) && ok;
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
        ok ? (KrepShardPart *)platform_cell_cleared(cells, EMBED_SIZEOF(KrepShardPart), platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(got != EMBED_NULL, &got, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(ingest->crystal, EMBED_NULL, got, cells, &back, error) != 0) &&
         ENGINE_CHECK(back == (count + 1ULL), &back, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long part = 0ULL; ok && (part <= count); part += 1ULL)
    {
        const unsigned long long kind = (part < count) ? KSH_PART_CRYSTAL : KSH_PART_CONSTRUCTION;
        ok = ENGINE_CHECK((got[part].kind == kind) && (got[part].count == part_bytes[part]), &got[part], error,
                          ENGINE_ERROR_LOGIC);
        unsigned char *const bytes =
            ok ? (unsigned char *)platform_cell_taken((embed_word)got[part].count + 1u, platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        ok = ok && ENGINE_CHECK(bytes != EMBED_NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(ingest->crystal, &got[part], bytes, error) != 0) &&
             ENGINE_CHECK(zip_crc32(bytes, got[part].count) == part_crc[part], &got[part], error, ENGINE_ERROR_LOGIC);
        platform_cell_released(bytes, platform_place_g_program_owner);
    }
    platform_cell_released(got, platform_place_g_program_owner);
    ok = ok && entry_set_root(parts->roots, count, &record->root, error);
    unsigned long long crystal_bytes = 0ULL;
    for (unsigned long long image = 0ULL; (part_bytes != EMBED_NULL) && (image < count); image += 1ULL)
    {
        crystal_bytes += part_bytes[image];
    }
    record->crystal_bytes = crystal_bytes;
    record->construction_bytes = construction;
    record->raw_bytes = parts->raw_bytes;
    return ok;
}

// The shapes of a zarr tile. A tile of whole chunks holds one chunk or more on each axis. A slab holds a run of one
// axis of a chunk and the whole chunk on each axis after it. A square holds a square of y and x and every place of
// each axis above y
#define ENTRY_ZARR_TILE_CHUNKS 1
#define ENTRY_ZARR_TILE_SLABS 2
#define ENTRY_ZARR_TILE_SQUARES 3
#ifndef ENTRY_ZARR_TILE_SHAPE
#define ENTRY_ZARR_TILE_SHAPE ENTRY_ZARR_TILE_SLABS
#endif

// The tile of whole chunks of `layout` within `left` lanes into `tile`. Each axis from the last takes the most chunks
// that fit, up to its size. An axis that does not go whole keeps the axes before it at one chunk
static void entry_zarr_tile_chunks(const ZarrLayout *layout, int channel_axis, unsigned long long planes,
                                   unsigned long long left, unsigned long long *tile)
{
    const unsigned int rank = layout->extent.rank;
    unsigned long long lanes = planes;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        const unsigned long long size = layout->extent.sizes[axis];
        tile[axis] = ((int)axis == channel_axis) ? 0ULL : ((layout->chunk[axis] < size) ? layout->chunk[axis] : size);
        lanes *= ((int)axis == channel_axis) ? 1ULL : tile[axis];
    }
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        const unsigned int at = axis - 1u;
        if ((int)at == channel_axis)
        {
            continue;
        }
        const unsigned long long size = layout->extent.sizes[at];
        const unsigned long long others = lanes / tile[at];
        const unsigned long long chunks = (others <= left) ? ((left / others) / layout->chunk[at]) : 0ULL;
        const unsigned long long grown = chunks * layout->chunk[at];
        tile[at] = (grown >= size) ? size : ((chunks != 0ULL) ? grown : tile[at]);
        lanes = others * tile[at];
        if (tile[at] < size)
        {
            break;
        }
    }
}

// The slab of `layout` within `left` lanes into `tile`. A chunk that fits goes as entry_zarr_tile_chunks cuts it.
// Else the cut is the first axis of the chunk whose run of places does not fit. It takes the largest run that fits
// and divides the chunk's size on it. Each axis before it takes one place, and each axis after it the whole chunk
static void entry_zarr_tile_slabs(const ZarrLayout *layout, int channel_axis, unsigned long long planes,
                                  unsigned long long left, unsigned long long *tile)
{
    const unsigned int rank = layout->extent.rank;
    unsigned long long lanes = planes;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        const unsigned long long size = layout->extent.sizes[axis];
        tile[axis] = ((int)axis == channel_axis) ? 0ULL : ((layout->chunk[axis] < size) ? layout->chunk[axis] : size);
        lanes *= ((int)axis == channel_axis) ? 1ULL : tile[axis];
    }
    if (lanes <= left)
    {
        entry_zarr_tile_chunks(layout, channel_axis, planes, left, tile);
        return;
    }
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        if ((int)axis == channel_axis)
        {
            continue;
        }
        const unsigned long long after = lanes / tile[axis];
        const unsigned long long most = (after <= left) ? (left / after) : 0ULL;
        const unsigned long long whole = tile[axis];
        unsigned long long run = 1ULL;
        for (unsigned long long divisor = 1ULL; divisor <= most; divisor += 1ULL)
        {
            run = ((whole % divisor) == 0ULL) ? divisor : run;
        }
        tile[axis] = run;
        lanes = after * run;
        if (most != 0ULL)
        {
            return;
        }
    }
}

// The square of `layout` within `left` lanes into `tile`, as a TIFF grid cuts its array (entry_tile_side). Each axis
// above y goes whole, and y and x take the side
static void entry_zarr_tile_squares(const ZarrLayout *layout, int channel_axis, unsigned long long left,
                                    unsigned long long *tile)
{
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    extent.element_bytes = layout->extent.element_bytes;
    extent.element_type = layout->extent.element_type;
    for (unsigned int axis = 0u; axis < layout->extent.rank; axis += 1u)
    {
        if ((int)axis != channel_axis)
        {
            extent.sizes[extent.rank] = layout->extent.sizes[axis];
            extent.rank += 1u;
        }
        tile[axis] = ((int)axis == channel_axis) ? 0ULL : layout->extent.sizes[axis];
    }
    const unsigned long long side = entry_tile_side(&extent, left);
    // the last two axes but the c axis are y and x
    unsigned int cut = 0u;
    for (unsigned int axis = layout->extent.rank; (side != 0ULL) && (cut < 2u) && (axis > 0u); axis -= 1u)
    {
        if ((int)(axis - 1u) != channel_axis)
        {
            tile[axis - 1u] = (side < tile[axis - 1u]) ? side : tile[axis - 1u];
            cut += 1u;
        }
    }
}

// The tile of each image of the store's arrays, where an image passes the `left` lanes of the budget. An image within
// them keeps a tile of 0 on each axis, and goes whole
static void entry_zarr_tiles(EntryZarrStore *store, unsigned long long left)
{
    for (unsigned int array = 0u; array < store->count; array += 1u)
    {
        ZarrShardArray *const at = &store->arrays[array];
        const ZarrLayout *const layout = at->layout;
        const unsigned long long planes =
            entry_parent_planes(KREP_PARENT_ELEMENT(layout->extent.element_bytes, layout->extent.element_type));
        unsigned long long lanes = planes;
        for (unsigned int axis = 0u; axis < layout->extent.rank; axis += 1u)
        {
            lanes *= ((int)axis == at->channel_axis) ? 1ULL : layout->extent.sizes[axis];
            at->tile[axis] = 0ULL;
        }
        if ((left == 0ULL) || (lanes <= left))
        {
            continue;
        }
        if (ENTRY_ZARR_TILE_SHAPE == ENTRY_ZARR_TILE_SLABS)
        {
            entry_zarr_tile_slabs(layout, at->channel_axis, planes, left, at->tile);
        }
        else if (ENTRY_ZARR_TILE_SHAPE == ENTRY_ZARR_TILE_SQUARES)
        {
            entry_zarr_tile_squares(layout, at->channel_axis, left, at->tile);
        }
        else
        {
            entry_zarr_tile_chunks(layout, at->channel_axis, planes, left, at->tile);
        }
    }
}

// The folder of the store's array `array` under the store at `source` into `root`. 1, or 0 where it does not fit
static int entry_zarr_root(const char *source, const ZarrShardArray *array, char *root, EngineError *error)
{
    VerbaLinea line = mmgr_line_over(root, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&line, source);
    if (array->path[0] != '\0')
    {
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, array->path);
    }
    const int ok = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return ENGINE_CHECK(ok, root, error, ENGINE_ERROR_REQUEST);
}

// A note where the open chunks of a tiled image, its construction set and one of its tiles pass the budget of
// `lanes_most` lanes. The writer holds a chunk that several tiles fill until the last of them comes. The note gives the
// bytes that the run needs. `path` names the store or its shard
static void entry_zarr_open_noted(const char *path, const EngineSideBytes *side, unsigned long long lanes_most)
{
    const ZarrShardHeld held = zarr_shard_open_held(side);
    const unsigned long long budget = lanes_most * ENTRY_TILE_LANE_BYTES;
    if ((lanes_most == 0ULL) || (held.chunks == 0ULL))
    {
        return;
    }
    const unsigned long long tile_lanes =
        held.tile_elements * entry_parent_planes(KREP_PARENT_ELEMENT(held.element_bytes, 0u));
    const unsigned long long rest = krep_construction_held(side) + (tile_lanes * ENTRY_TILE_LANE_BYTES);
    if ((rest <= budget) && (held.bytes <= (budget - rest)))
    {
        return;
    }
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "  ");
    mmgr_line_put(&engine_note.line, path);
    mmgr_line_put(&engine_note.line, ": the tiles keep up to ");
    mmgr_line_decimal(&engine_note.line, held.chunks, 1u);
    mmgr_line_put(&engine_note.line, " chunks of ");
    mmgr_line_decimal(&engine_note.line, held.bytes, 1u);
    mmgr_line_put(&engine_note.line, " bytes open at one time. The run needs about ");
    mmgr_line_decimal(&engine_note.line, rest + held.bytes, 1u);
    mmgr_line_put(&engine_note.line, " bytes, past its budget of ");
    mmgr_line_decimal(&engine_note.line, budget, 1u);
    mmgr_line_put(&engine_note.line, "\n");
    engine_note_written(&engine_note);
}

// A zarr store's shard: a crystal for each image, an array at one channel, in the order of the arrays' paths. An
// image past the budget goes as the crystals of its tiles. The writer codes each chunk again from its image or its
// tiles as the crystals check. The store's files then come back whole
static int entry_zarr_shard_ingest(const EntryCrystalIngest *ingest)
{
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    record->placed = 1ULL;
    EntryZarrStore store;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const unsigned long long side_begun = platform_clock_ns();
    int ok = entry_zarr_store(ingest->source, ingest->axes, &store, error) &&
             ENGINE_CHECK(store.images != 0ULL, ingest->source, error, ENGINE_ERROR_REQUEST);
    const ZarrShardRequest request = {ingest->source, store.arrays, store.count, &side, error};
    ok = ok && (zarr_shard_side(&request) == 0L);
    // The construction set holds its part of the budget for the whole run, and the tiles take the rest. Each image's
    // tile then goes into the records of its chunks. The chunks that stream hold their part while their image goes,
    // and so the tiles take the rest of the budget again without it
    const unsigned long long held_lanes =
        ok ? ((krep_construction_held(&side) + ENTRY_TILE_LANE_BYTES - 1ULL) / ENTRY_TILE_LANE_BYTES) : 0ULL;
    const unsigned long long left = (held_lanes < ingest->lanes_most) ? (ingest->lanes_most - held_lanes) : 1ULL;
    if (ok && (ingest->lanes_most != 0ULL))
    {
        entry_zarr_tiles(&store, left);
        ok = zarr_shard_tiled(&side, store.arrays, store.count, error) == 0L;
        const unsigned long long working_lanes =
            ok ? ((zarr_shard_working(&side) + ENTRY_TILE_LANE_BYTES - 1ULL) / ENTRY_TILE_LANE_BYTES) : 0ULL;
        if (working_lanes != 0ULL)
        {
            entry_zarr_tiles(&store, (working_lanes < left) ? (left - working_lanes) : 1ULL);
            ok = zarr_shard_tiled(&side, store.arrays, store.count, error) == 0L;
        }
    }
    if (ok)
    {
        entry_zarr_open_noted(ingest->source, &side, ingest->lanes_most);
    }
    entry_phase_timed(ENTRY_PHASE_SIDE, side_begun);
    record->source_read = ok ? 1ULL : 0ULL;
    const unsigned long long count = ok ? zarr_shard_crystals(&side, store.images) : 0ULL;
    const embed_word cells = (embed_word)count + 1u;
    // each part's bytes, CRC-32 and root end with this call: cells of the temporary tier
    unsigned long long *const part_bytes =
        ok ? (unsigned long long *)platform_cell_cleared(cells, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long *const part_crc =
        ok ? (unsigned long long *)platform_cell_cleared(cells, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    EngineSignum *const roots =
        ok ? (EngineSignum *)platform_cell_cleared(cells, EMBED_SIZEOF(EngineSignum), platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK((part_bytes != EMBED_NULL) && (part_crc != EMBED_NULL) && (roots != EMBED_NULL),
                            &part_bytes, error, ENGINE_ERROR_RESOURCE);
    EntryShardWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    writer.parent = KREP_PARENT_ZARR;
    ZarrCursor cursor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cursor, .bytes = EMBED_SIZEOF(cursor), .val = 0);
    writer.zarr_cursor = &cursor;
    ok = ok && (zarr_shard_begun(&writer.zarr, &side, EMBED_NULL, EMBED_NULL, error) == 0L) &&
         (krep_shard_begun(ingest->crystal, KREP_PARENT_ZARR, error) != 0);
    unsigned long long raw_bytes = 0ULL;
    unsigned long long image = 0ULL;
    unsigned long long crystal = 0ULL;
    for (unsigned int array = 0u; ok && (array < store.count); array += 1u)
    {
        const ZarrShardArray *const at = &store.arrays[array];
        const unsigned long long channels = (at->channel_axis >= 0) ? at->layout->extent.sizes[at->channel_axis] : 1ULL;
        // the root's own array is the store's one array, which the source read finds with no member
        const char *const member = (at->path[0] != '\0') ? at->path : EMBED_NULL;
        writer.zarr_layout = at->layout;
        ok = entry_zarr_root(ingest->source, at, writer.zarr_root, error);
        for (unsigned long long channel = 0ULL; ok && (channel < channels); channel += 1ULL)
        {
            const unsigned long long tiles = zarr_shard_tiles(&writer.zarr);
            // an image past the budget goes as its tiles, and on the device in batches of them
            const int batched = (tiles != 0ULL) && (entry_compression_slots() != EMBED_NULL);
            ok = ENGINE_CHECK(crystal < count, &crystal, error, ENGINE_ERROR_LOGIC) &&
                 (!batched ||
                  entry_shard_grid(ingest, &side, &writer, tiles, part_bytes, part_crc, roots, &crystal, &raw_bytes));
            for (unsigned long long tile = 0ULL; ok && !batched && (tile < tiles); tile += 1ULL)
            {
                ok = entry_shard_tile(ingest, &side, &writer, &part_bytes[crystal], &part_crc[crystal], &roots[crystal],
                                      &raw_bytes);
                crystal += 1ULL;
            }
            if (ok && (tiles == 0ULL))
            {
                ok = entry_shard_crystal(ingest, member, (unsigned int)channel, &side, &writer, &part_bytes[crystal],
                                         &part_crc[crystal], &roots[crystal], &raw_bytes);
                crystal += 1ULL;
            }
            image += 1ULL;
        }
    }
    ok = ok && ENGINE_CHECK((image == store.images) && (crystal == count), &image, error, ENGINE_ERROR_LOGIC);
    zarr_cursor_released(&cursor);
    const unsigned long long ended_begun = platform_clock_ns();
    const long long whole = entry_writer_ended(&writer, ok, error);
    entry_phase_timed(ENTRY_PHASE_WRITE_BACK, ended_begun);
    unsigned long long members = 0ULL;
    for (unsigned long long member = 0ULL; ok && (member < side.leaves); member += 1ULL)
    {
        members += side.member_bytes[member];
    }
    ok = ok &&
         ENGINE_CHECK((whole >= 0LL) && ((unsigned long long)whole == members), &writer, error, ENGINE_ERROR_LOGIC);
    record->parent_members = ok ? side.leaves : 0ULL;
    const EntryShardParts closed = {count, part_bytes, part_crc, roots, raw_bytes};
    ok = entry_shard_closed(ingest, &side, &closed, ok);
    platform_cell_released(roots, platform_place_g_program_owner);
    platform_cell_released(part_crc, platform_place_g_program_owner);
    platform_cell_released(part_bytes, platform_place_g_program_owner);
    krep_side_release(&side);
    entry_zarr_store_release(&store);
    if (ok == 0)
    {
        (void)platform_file_removed(ingest->crystal);
        return 0;
    }
    record->sealed = 1ULL;
    return 1;
}

int entry_shard_ingest(const EntryCrystalIngest *ingest)
{
    if (entry_parent_format(ingest->source) == KREP_PARENT_ZARR)
    {
        return entry_zarr_shard_ingest(ingest);
    }
    EngineError *const error = ingest->error;
    EngineSampleRecord *const record = ingest->record;
    record->placed = 1ULL;
    // A TIFF parent is one array, which goes as a grid. A FITS parent holds an image unit for each leaf
    const unsigned int parent = entry_parent_format(ingest->source);
    unsigned long long images_count = 0ULL;
    unsigned long long *places = EMBED_NULL;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    int tiled = 0;
    const unsigned long long side_begun = platform_clock_ns();
    int ok = (parent == KREP_PARENT_TIFF)
                 ? (entry_tiff_grid(ingest->source, ingest->axes, ingest->lanes_most, &side, &tiled, error) &&
                    ENGINE_CHECK(tiled != 0, ingest->source, error, ENGINE_ERROR_REQUEST))
                 : entry_fits_shard_side(ingest, &places, &images_count, &side);
    entry_phase_timed(ENTRY_PHASE_SIDE, side_begun);
    images_count = (parent == KREP_PARENT_TIFF) ? 1ULL : images_count;
    record->source_read = ok ? 1ULL : 0ULL;
    // the side's pass found the constant tiles, and so the crystals are each image's one and each other tile's
    unsigned long long count = 0ULL;
    for (unsigned long long leaf = 0ULL; ok && (leaf < side.leaves); leaf += 1ULL)
    {
        count += entry_leaf_crystals(parent, &side, leaf);
    }
    const embed_word cells = (embed_word)count + 1u;
    // each part's bytes, CRC-32 and root end with this call: cells of the temporary tier
    unsigned long long *const part_bytes =
        ok ? (unsigned long long *)platform_cell_cleared(cells, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long *const part_crc =
        ok ? (unsigned long long *)platform_cell_cleared(cells, EMBED_SIZEOF(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    EngineSignum *const roots =
        ok ? (EngineSignum *)platform_cell_cleared(cells, EMBED_SIZEOF(EngineSignum), platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK((part_bytes != EMBED_NULL) && (part_crc != EMBED_NULL) && (roots != EMBED_NULL),
                            &part_bytes, error, ENGINE_ERROR_RESOURCE);
    // the writer takes each image's or tile's elements as its crystal checks, and the parent's CRC-32 with them
    EntryShardWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    writer.parent = parent;
    ok = ok && entry_writer_begun(&writer, parent, &side, EMBED_NULL, EMBED_NULL, error) &&
         (krep_shard_begun(ingest->crystal, parent, error) != 0);
    // the grid's tiles take the axes of -a, as entry_tiff_grid took them, and each tile's head names them
    if (ok && (parent == KREP_PARENT_TIFF) && (ingest->axes != EMBED_NULL))
    {
        (void)entry_grid_axes(ingest->axes, &writer.tiff.grid.extent);
    }
    unsigned long long raw_bytes = 0ULL;
    unsigned long long crystal = 0ULL;
    for (unsigned long long image = 0ULL; ok && (image < images_count); image += 1ULL)
    {
        const int grid = entry_writer_gridded(&writer, &side, image);
        ok = !grid || entry_writer_grid(&writer, error);
        const unsigned long long tiles = grid ? entry_writer_tiles(&writer) : 1ULL;
        // a FITS image unit is the member of its place's decimal
        char member[32];
        VerbaLinea named = mmgr_line_over(member, EMBED_SIZEOF(member));
        mmgr_line_decimal(&named, (places != EMBED_NULL) ? places[image] : 0ULL, 1u);
        ok = ok && ENGINE_CHECK(mmgr_line_ok(&named), member, error, ENGINE_ERROR_LOGIC);
        (void)mmgr_line_finish(&named);
        // a grid on the device codes its tiles in batches, each with one launch for their large floors
        const int batched = grid && (entry_compression_slots() != EMBED_NULL);
        ok = ok && (!batched ||
                    entry_shard_grid(ingest, &side, &writer, tiles, part_bytes, part_crc, roots, &crystal, &raw_bytes));
        for (unsigned long long tile = 0ULL; ok && !batched && (tile < tiles); tile += 1ULL)
        {
            const int constant = grid && entry_writer_constant(&writer, tile);
            raw_bytes += constant ? entry_tile_raw(&writer) : 0ULL;
            ok = constant ? entry_writer_put(&writer, 1, EMBED_NULL, 0ULL, error)
                 : grid   ? entry_shard_tile(ingest, &side, &writer, &part_bytes[crystal], &part_crc[crystal],
                                             &roots[crystal], &raw_bytes)
                          : entry_shard_crystal(ingest, member, ingest->channel, &side, &writer, &part_bytes[crystal],
                                                &part_crc[crystal], &roots[crystal], &raw_bytes);
            crystal += constant ? 0ULL : 1ULL;
        }
    }
    ok = ok && ENGINE_CHECK(crystal == count, &crystal, error, ENGINE_ERROR_LOGIC);
    const unsigned long long ended_begun = platform_clock_ns();
    const long long whole = entry_writer_ended(&writer, ok, error);
    entry_phase_timed(ENTRY_PHASE_WRITE_BACK, ended_begun);
    ok = ok && ENGINE_CHECK((whole >= 0LL) && ((unsigned long long)whole == side.member_bytes[0]), &writer, error,
                            ENGINE_ERROR_LOGIC);
    record->parent_members = ok ? 1ULL : 0ULL;
    const EntryShardParts closed = {count, part_bytes, part_crc, roots, raw_bytes};
    ok = entry_shard_closed(ingest, &side, &closed, ok);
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

int entry_tiles_each(const EntryCrystalIngest *ingest, EntryTileRead each, void *context)
{
    EngineError *const error = ingest->error;
    // entry_shard_ingest cuts the same grid, with the same construction set, writer and axes. The writer reads tiles
    // alone. Its next tile thus stays 0, and each read names its tile as the tiles ahead of it
    const unsigned int parent = entry_parent_format(ingest->source);
    unsigned long long images_count = 0ULL;
    unsigned long long *places = EMBED_NULL;
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    int tiled = 0;
    int ok = ENGINE_CHECK((parent == KREP_PARENT_TIFF) || (parent == KREP_PARENT_FITS), ingest->source, error,
                          ENGINE_ERROR_REQUEST);
    ok = ok && ((parent == KREP_PARENT_TIFF)
                    ? (entry_tiff_grid(ingest->source, ingest->axes, ingest->lanes_most, &side, &tiled, error) &&
                       ENGINE_CHECK(tiled != 0, ingest->source, error, ENGINE_ERROR_REQUEST))
                    : entry_fits_shard_side(ingest, &places, &images_count, &side));
    images_count = (parent == KREP_PARENT_TIFF) ? 1ULL : images_count;
    EntryShardWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    writer.parent = parent;
    const int begun = ok && entry_writer_begun(&writer, parent, &side, EMBED_NULL, EMBED_NULL, error);
    // a FITS source of many images has a crystal for each, and only one image that goes as a grid has tiles here
    ok = begun && ENGINE_CHECK((images_count == 1ULL) && entry_writer_gridded(&writer, &side, 0ULL), ingest->source,
                               error, ENGINE_ERROR_REQUEST);
    ok = ok && entry_writer_grid(&writer, error);
    if (ok && (parent == KREP_PARENT_TIFF) && (ingest->axes != EMBED_NULL))
    {
        (void)entry_grid_axes(ingest->axes, &writer.tiff.grid.extent);
    }
    const unsigned long long tiles = ok ? entry_writer_tiles(&writer) : 0ULL;
    unsigned long long raw_bytes = 0ULL;
    for (unsigned long long tile = 0ULL; ok && (tile < tiles); tile += 1ULL)
    {
        EngineStream head;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
        unsigned short *lanes = EMBED_NULL;
        const int constant = entry_writer_constant(&writer, tile);
        ok = constant ? 1 : entry_tile_read(ingest, &writer, tile, PLATFORM_TIER_TEMPORARY, &head, &lanes, &raw_bytes);
        ok = ok &&
             ENGINE_CHECK(each(context, tile, tiles, &head, lanes) != 0, ingest->source, error, ENGINE_ERROR_REQUEST);
        platform_cell_released(lanes, platform_place_g_program_owner);
    }
    if (begun)
    {
        (void)entry_writer_ended(&writer, 0, error);
    }
    platform_cell_released(places, platform_place_g_program_owner);
    krep_side_release(&side);
    return ok;
}

// The crystal `part` of the shard at `shard` read from the disk, checked against its seal and the construction set
// `side`, and rebuilt. Its elements go to the parent's writer, as a whole image or as the grid's next tile where
// `tile` is 1. Its bytes, lanes and elements go back before the next crystal
static int entry_shard_loaded(const char *shard, const KrepShardPart *part, const EngineSideBytes *side,
                              EntryShardWriter *writer, int tile, EngineSignum *root, EngineSampleRecord *record,
                              EngineError *error)
{
    EngineStream file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .bytes = EMBED_SIZEOF(file), .val = 0);
    EngineSeal seal;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
    // the part's bytes end with this call: a cell of the temporary tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (embed_word)part->count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    KrepFileRead crystal = {bytes, part->count, 0ULL, 0};
    // the parse copies what it keeps, and so the part's bytes go back at once
    int ok = ENGINE_CHECK(bytes != EMBED_NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(shard, part, bytes, error) != 0) &&
             (krep_crystal_parse(&crystal, &file, &seal, writer->base, error) != 0);
    platform_cell_released(bytes, platform_place_g_program_owner);
    if (ok)
    {
        entry_base_taken(writer, &file);
    }
    // the shard's construction set gives the two roots that the crystal does not hold, and the sample root seals them
    ok = ok &&
         ENGINE_CHECK((file.leaves == side->leaves) && (file.parent.format == writer->parent), &file, error,
                      ENGINE_ERROR_LOGIC) &&
         entry_seal_shared(side, &seal, error);
    const unsigned long long lanes = ok ? entry_lanes(file.extent) : 0ULL;
    unsigned short *const rebuilt =
        ok ? (unsigned short *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && ENGINE_CHECK(rebuilt != EMBED_NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
         entry_crystal_verify(&file, side, &seal, EMBED_NULL, rebuilt, record, error);
    *root = record->root;
    if (ok)
    {
        ok = entry_shard_handed(&file, rebuilt, writer, tile, error);
    }
    else
    {
        platform_cell_released(rebuilt, platform_place_g_program_owner);
    }
    krep_crystal_release(&file);
    krep_seal_release(&seal);
    return ok;
}

// The crystal `part` of the shard at `shard` read from the disk into the tile, checked against its seal and the
// construction set `side`. Its decode then begins in the slots of the device. The tile keeps its parse and its seals
// until its end. 1, or 0 with the error set
static int entry_load_begun(const char *shard, const KrepShardPart *part, const EngineSideBytes *side,
                            EntryShardWriter *writer, EntryBatchTile *tile, EngineSampleRecord *record,
                            EngineError *error)
{
    // the part's bytes end with this call: a cell of the temporary tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (embed_word)part->count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    KrepFileRead crystal = {bytes, part->count, 0ULL, 0};
    // the parse copies what it keeps, and so the part's bytes go back at once
    int ok = ENGINE_CHECK(bytes != EMBED_NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(shard, part, bytes, error) != 0) &&
             (krep_crystal_parse(&crystal, &tile->file, &tile->back_seal, writer->base, error) != 0);
    platform_cell_released(bytes, platform_place_g_program_owner);
    if (ok)
    {
        entry_base_taken(writer, &tile->file);
    }
    // the shard's construction set gives the two roots that the crystal does not hold, and the sample root seals them
    ok = ok &&
         ENGINE_CHECK((tile->file.leaves == side->leaves) && (tile->file.parent.format == writer->parent), &tile->file,
                      error, ENGINE_ERROR_LOGIC) &&
         entry_seal_shared(side, &tile->back_seal, error) &&
         entry_crystal_opened(&tile->file, side, &tile->back_seal, &tile->fresh, record, error);
    tile->opened = ok;
    return ok && entry_iapx_decode_begun(&tile->file, &tile->pending, error);
}

// The tile's decode ended after the launch, its lanes rebuilt and checked against its seal. Its lanes then go to the
// writer, as the grid's next tile where `grid` is 1 and as the next image otherwise. `root` takes its sample root. The
// tile's cells go back. 1, or 0 with the error set
static int entry_load_ended(EntryShardWriter *writer, EntryBatchTile *tile, int grid, EngineSignum *root,
                            EngineSampleRecord *record, EngineError *error)
{
    const unsigned long long lanes = entry_lanes(tile->file.extent);
    unsigned short *const rebuilt = (unsigned short *)platform_cell_taken(
        (embed_word)lanes * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(rebuilt != EMBED_NULL, &rebuilt, error, ENGINE_ERROR_RESOURCE) &&
             entry_iapx_decode_ended(&tile->file, &tile->pending, EMBED_NULL, rebuilt, &record->voxels_differ, error);
    if (ok != 0)
    {
        tile->opened = 0;
        ok = entry_crystal_closed(&tile->file, &tile->back_seal, &tile->fresh, rebuilt, record, error);
    }
    *root = tile->back_seal.roots[ENGINE_SEAL_SAMPLE];
    // the hand to the writer gives the rebuilt lanes back
    if (ok != 0)
    {
        ok = entry_shard_handed(&tile->file, rebuilt, writer, grid, error);
    }
    else
    {
        platform_cell_released(rebuilt, platform_place_g_program_owner);
    }
    entry_batch_dropped(tile);
    return ok;
}

// The `tiles` tiles of a grid loaded on the device in batches, as entry_shard_grid codes them. Each batch reads,
// checks and begins the decode of its tiles, and one launch decodes the large floors of them all. Each tile then ends
// its decode and goes to the writer, in the grid's order. A batch takes tiles while the budget `lanes_most` and the
// room of the device for a lower hold. `*part` counts the crystal parts that the grid uses, and `roots` takes the
// sample root of each. 1, or 0 with the error set
static int entry_load_grid(const char *shard, const KrepShardPart *parts, unsigned long long crystals,
                           const EngineSideBytes *side, EntryShardWriter *writer, unsigned long long tiles,
                           unsigned long long lanes_most, unsigned long long *part, EngineSignum *roots,
                           EngineSampleRecord *record, EngineError *error)
{
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    EntryBatchTile batch[ENTRY_BATCH_TILES];
    void *launch[ENTRY_BATCH_SLOTS];
    // the construction set holds its part of the budget for the whole load. A TIFF grid's working bytes and a zarr
    // image's streamed chunks also hold theirs, as entry_shard_grid counts them
    const unsigned long long held = krep_construction_held(side) +
                                    ((writer->parent == KREP_PARENT_TIFF) ? tiff_grid_working(side, 0ULL) : 0ULL) +
                                    ((writer->parent == KREP_PARENT_ZARR) ? zarr_shard_working(side) : 0ULL);
    const unsigned long long held_lanes = (held + ENTRY_TILE_LANE_BYTES - 1ULL) / ENTRY_TILE_LANE_BYTES;
    const unsigned long long left = (held_lanes < lanes_most) ? (lanes_most - held_lanes) : 0ULL;
    int ok = 1;
    unsigned long long tile = 0ULL;
    while (ok && (tile < tiles))
    {
        const unsigned int most = entry_batch_most(left, entry_tile_lanes(writer, 0ULL));
        const unsigned long long first = *part;
        unsigned int count = 0u;
        unsigned long long widest = 0ULL;
        int room = 1;
        while (ok && room && (count < most) && ((tile + count) < tiles))
        {
            EntryBatchTile *const one = &batch[count];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = one, .bytes = EMBED_SIZEOF(*one), .val = 0);
            one->constant = entry_writer_constant(writer, tile + count);
            const unsigned long long lanes = entry_tile_lanes(writer, count);
            widest = (!one->constant && (lanes > widest)) ? lanes : widest;
            ok = one->constant || (ENGINE_CHECK(*part < crystals, part, error, ENGINE_ERROR_LOGIC) &&
                                   entry_load_begun(shard, &parts[*part], side, writer, one, record, error));
            *part += one->constant ? 0ULL : 1ULL;
            count += 1u;
            // the next tile's lower takes the device's room beside the slots that the batch holds
            room = one->constant || ((tile + count) >= tiles) ||
                   entry_device_room(entry_tile_lanes(writer, count) * ENTRY_DEVICE_LANE_BYTES);
        }
        // a decode that leaves the device no room for a lower decodes at once at its end
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            if (!batch[at].constant && (batch[at].pending.state != EMBED_NULL) &&
                !entry_device_room(widest * ENTRY_DEVICE_LANE_BYTES))
            {
                compression_pending_released(&batch[at].pending);
            }
        }
        unsigned int filled = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            filled = compression_pending_slots(&batch[at].pending, launch, filled, ENTRY_BATCH_SLOTS);
        }
        const unsigned long long decode_begun = platform_clock_ns();
        ok = ok && ENGINE_CHECK(slots->ran(launch, filled), launch, error, ENGINE_ERROR_RESOURCE);
        entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
        unsigned long long at_part = first;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            EntryBatchTile *const one = &batch[at];
            if (ok && one->constant)
            {
                ok = entry_writer_put(writer, 1, EMBED_NULL, 0ULL, error);
            }
            else if (ok)
            {
                ok = entry_load_ended(writer, one, 1, &roots[at_part], record, error);
                at_part += 1ULL;
            }
            else
            {
                entry_batch_dropped(one);
            }
        }
        tile += count;
    }
    return ok;
}

// The `images` images of a zarr shard loaded on the device in batches, as entry_load_grid loads a grid's tiles. The
// images differ in size, and so the head of the next image gives its lanes before its read. A batch takes the next
// image while it fits the budget `lanes_most` beside the images of the batch (entry_batch_most). The device must also
// keep room for its lower. `roots` takes the sample root of each image. 1, or 0 with the error set
static int entry_load_images(const char *shard, const KrepShardPart *parts, unsigned long long images,
                             const EngineSideBytes *side, EntryShardWriter *writer, unsigned long long lanes_most,
                             EngineSignum *roots, EngineSampleRecord *record, EngineError *error)
{
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    EntryBatchTile batch[ENTRY_BATCH_TILES];
    void *launch[ENTRY_BATCH_SLOTS];
    // the construction set and the streamed chunks of a tiled image hold their part of the budget for the whole load
    const unsigned long long held_lanes =
        (krep_construction_held(side) + zarr_shard_working(side) + ENTRY_TILE_LANE_BYTES - 1ULL) /
        ENTRY_TILE_LANE_BYTES;
    const unsigned long long left = (held_lanes < lanes_most) ? (lanes_most - held_lanes) : 0ULL;
    int ok = 1;
    unsigned long long part = 0ULL;
    while (ok && (part < images))
    {
        unsigned int count = 0u;
        unsigned long long widest = 0ULL;
        unsigned long long held = 0ULL;
        int room = 1;
        // A tiled image's streamed chunks take their cells before the batch reads a tile, and so lie under the batch's
        // cells. A batch then ends with its image, and the next image's chunks take their cells at the next batch
        const unsigned long long tiles = zarr_shard_tiles(&writer->zarr);
        const unsigned long long tiles_left = (tiles != 0ULL) ? zarr_shard_tiles_open(&writer->zarr) : images;
        ok = (tiles == 0ULL) || (zarr_shard_ahead_opened(&writer->zarr, error) == 0L);
        while (ok && room && (count < ENTRY_BATCH_TILES) && ((part + count) < images) && (count < tiles_left))
        {
            EntryBatchTile *const one = &batch[count];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = one, .bytes = EMBED_SIZEOF(*one), .val = 0);
            ok = entry_load_begun(shard, &parts[part + count], side, writer, one, record, error);
            const unsigned long long lanes = ok ? entry_lanes(one->file.extent) : 0ULL;
            widest = (lanes > widest) ? lanes : widest;
            held += lanes;
            count += 1u;
            if (ok && ((part + count) < images))
            {
                EngineStream next;
                ok = krep_shard_part_head(shard, &parts[part + count], writer->base, &next, error);
                const unsigned long long next_lanes = ok ? entry_lanes(next.extent) : 0ULL;
                // the next image works at ENTRY_TILE_LANE_BYTES a lane, and each image that the batch holds at
                // ENTRY_BATCH_LANE_BYTES, as entry_batch_most counts them
                room = ok &&
                       (((held * ENTRY_BATCH_LANE_BYTES) + (next_lanes * ENTRY_TILE_LANE_BYTES)) <=
                        (left * ENTRY_TILE_LANE_BYTES)) &&
                       entry_device_room(next_lanes * ENTRY_DEVICE_LANE_BYTES);
            }
        }
        // a decode that leaves the device no room for a lower decodes at once at its end
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            if ((batch[at].pending.state != EMBED_NULL) && !entry_device_room(widest * ENTRY_DEVICE_LANE_BYTES))
            {
                compression_pending_released(&batch[at].pending);
            }
        }
        unsigned int filled = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            filled = compression_pending_slots(&batch[at].pending, launch, filled, ENTRY_BATCH_SLOTS);
        }
        const unsigned long long decode_begun = platform_clock_ns();
        ok = ok && ENGINE_CHECK(slots->ran(launch, filled), launch, error, ENGINE_ERROR_RESOURCE);
        entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (ok)
            {
                ok = entry_load_ended(writer, &batch[at], zarr_shard_tiles(&writer->zarr) != 0ULL, &roots[part + at],
                                      record, error);
            }
            else
            {
                entry_batch_dropped(&batch[at]);
            }
        }
        part += count;
    }
    return ok;
}

// the parent's file a shard writes a piece at a time, each at its place in the file
typedef struct
{
    char path[ENTRY_PATH_CAPACITY];
    EngineError *error;
    const EntryFileHeard *heard;
} EntryShardFile;

static int entry_shard_placed(void *context, unsigned long long at, const unsigned char *bytes,
                              unsigned long long count)
{
    const EntryShardFile *const file = (const EntryShardFile *)context;
    return ENGINE_IO(platform_file_written_at(file->path, at, bytes, count) != 0, file->path, file->error) &&
           ((file->heard == EMBED_NULL) || file->heard->placed(file->heard->context, 0ULL, at, count));
}

// The shard's crystals at `parts` loaded in the parent's order: an image's one crystal, or a grid's crystal for each
// tile that is not constant. A constant tile comes from the construction set alone. `crystals` is the count of
// crystal parts, which the leaves must use up exactly. On a device a grid loads in batches under `lanes_most`
static int entry_shard_leaves(const char *shard, const KrepShardPart *parts, unsigned long long crystals,
                              const EngineSideBytes *side, EntryShardWriter *writer, unsigned long long lanes_most,
                              EngineSignum *roots, EngineSampleRecord *record, EngineError *error)
{
    unsigned long long part = 0ULL;
    int ok = 1;
    for (unsigned long long leaf = 0ULL; ok && (leaf < side->leaves); leaf += 1ULL)
    {
        const int grid = entry_writer_gridded(writer, side, leaf);
        ok = !grid || entry_writer_grid(writer, error);
        const unsigned long long tiles = grid ? entry_writer_tiles(writer) : 1ULL;
        if (ok && grid && (entry_compression_slots() != EMBED_NULL))
        {
            ok = entry_load_grid(shard, parts, crystals, side, writer, tiles, lanes_most, &part, roots, record, error);
            continue;
        }
        for (unsigned long long tile = 0ULL; ok && (tile < tiles); tile += 1ULL)
        {
            const int constant = grid && entry_writer_constant(writer, tile);
            ok = constant ? entry_writer_put(writer, 1, EMBED_NULL, 0ULL, error)
                          : (ENGINE_CHECK(part < crystals, &part, error, ENGINE_ERROR_LOGIC) &&
                             entry_shard_loaded(shard, &parts[part], side, writer, grid, &roots[part], record, error));
            part += constant ? 0ULL : 1ULL;
        }
    }
    return ok && ENGINE_CHECK(part == crystals, &part, error, ENGINE_ERROR_LOGIC);
}

// The files of a zarr store that a shard writes under a folder: each member whole, at its name. `written` marks each
// member on the disk, and a load that fails takes those files away
typedef struct
{
    EntryParentFolder folder;
    const EngineSideBytes *side;
    unsigned char *written;
} EntryZarrFolder;

static int entry_zarr_member_filed(void *context, unsigned long long member, const unsigned char *bytes,
                                   unsigned long long count)
{
    EntryZarrFolder *const store = (EntryZarrFolder *)context;
    const EngineSideBytes *const side = store->side;
    char path[ENTRY_PATH_CAPACITY];
    const int placed =
        entry_member_placed(&store->folder, side->names + side->name_start[member],
                            side->name_start[member + 1ULL] - side->name_start[member], path, EMBED_SIZEOF(path)) &&
        ENGINE_IO(platform_file_written(path, bytes, count) != 0, path, store->folder.error);
    store->written[member] = placed ? 1u : 0u;
    const EntryFileHeard *const heard = store->folder.heard;
    return placed && ((heard == EMBED_NULL) || heard->placed(heard->context, member, 0ULL, count));
}

// A zarr store written from its shard's crystals at `parts`, one an image in order, under `folder`, or checked alone
// where `folder` is EMBED_NULL. Each crystal's image gives its chunks, and the files outside the chunks come last. The
// answer is 1, or 0 with the error set. No file of a failed load stays. On a device the images load in batches under
// `lanes_most`
static int entry_zarr_shard_filed(const char *shard, const KrepShardPart *parts, unsigned long long images,
                                  const EngineSideBytes *side, const char *folder, const EntryFileHeard *heard,
                                  unsigned long long lanes_most, EngineSignum *roots, EngineSampleRecord *record,
                                  EngineError *error)
{
    EntryZarrFolder store = {{folder, error, heard, 0ULL}, side, EMBED_NULL};
    const int to_file = folder != EMBED_NULL;
    // the marks of the files written end with this call: a cell of the temporary tier
    store.written =
        to_file ? (unsigned char *)platform_cell_cleared((embed_word)side->leaves + 1u, EMBED_SIZEOF(unsigned char),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                : EMBED_NULL;
    EntryShardWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    writer.parent = KREP_PARENT_ZARR;
    int ok =
        ENGINE_CHECK(!to_file || (store.written != EMBED_NULL), &store, error, ENGINE_ERROR_RESOURCE) &&
        (zarr_shard_begun(&writer.zarr, side, to_file ? entry_zarr_member_filed : EMBED_NULL, &store, error) == 0L);
    if (ok)
    {
        entry_zarr_open_noted(shard, side, lanes_most);
    }
    if (ok && (entry_compression_slots() != EMBED_NULL))
    {
        ok = entry_load_images(shard, parts, images, side, &writer, lanes_most, roots, record, error);
    }
    for (unsigned long long part = 0ULL; ok && (entry_compression_slots() == EMBED_NULL) && (part < images);
         part += 1ULL)
    {
        ok = entry_shard_loaded(shard, &parts[part], side, &writer, zarr_shard_tiles(&writer.zarr) != 0ULL,
                                &roots[part], record, error);
    }
    const long long written = entry_writer_ended(&writer, ok, error);
    unsigned long long members = 0ULL;
    for (unsigned long long member = 0ULL; member < side->leaves; member += 1ULL)
    {
        members += side->member_bytes[member];
    }
    ok = ok &&
         ENGINE_CHECK((written >= 0LL) && ((unsigned long long)written == members), &writer, error, ENGINE_ERROR_LOGIC);
    // only a file the load wrote goes on a failure, since a path that failed its checks may name another
    for (unsigned long long member = 0ULL; !ok && (store.written != EMBED_NULL) && (member < side->leaves);
         member += 1ULL)
    {
        char path[ENTRY_PATH_CAPACITY];
        if ((store.written[member] != 0u) &&
            entry_member_placed(&store.folder, side->names + side->name_start[member],
                                side->name_start[member + 1ULL] - side->name_start[member], path, EMBED_SIZEOF(path)))
        {
            (void)platform_file_removed(path);
        }
    }
    platform_cell_released(store.written, platform_place_g_program_owner);
    ok = ok && entry_set_root(roots, images, &record->root, error);
    record->parent_members = ok ? side->leaves : 0ULL;
    return ok;
}

int entry_shard_filed(const char *shard, const char *folder, const EntryFileHeard *heard, unsigned long long lanes_most,
                      EngineSampleRecord *record, EngineError *error)
{
    // the tags alone give the parts, and each part comes from the disk as the load reaches it
    unsigned long long count = 0ULL;
    unsigned int parent = 0u;
    int ok = (krep_shard_indexed(shard, &parent, EMBED_NULL, 0ULL, &count, error) != 0) &&
             ENGINE_CHECK(count >= 1ULL, &count, error, ENGINE_ERROR_LOGIC);
    const embed_word cells = (embed_word)count + 1u;
    // the parts, the roots and the construction set end with this call: cells of the temporary tier
    KrepShardPart *const parts =
        ok ? (KrepShardPart *)platform_cell_cleared(cells, EMBED_SIZEOF(KrepShardPart), platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    EngineSignum *const roots =
        ok ? (EngineSignum *)platform_cell_cleared(cells, EMBED_SIZEOF(EngineSignum), platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long indexed = 0ULL;
    ok = ok && ENGINE_CHECK((parts != EMBED_NULL) && (roots != EMBED_NULL), &parts, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(shard, EMBED_NULL, parts, count, &indexed, error) != 0) &&
         ENGINE_CHECK(indexed == count, &indexed, error, ENGINE_ERROR_LOGIC);
    // the crystals come first, one for each image or tile in the parent's order, and the construction set last
    const unsigned long long images = count - 1ULL;
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        ok = ENGINE_CHECK(parts[part].kind == ((part < images) ? KSH_PART_CRYSTAL : KSH_PART_CONSTRUCTION),
                          &parts[part], error, ENGINE_ERROR_LOGIC);
    }
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    unsigned char *const set_bytes =
        ok ? (unsigned char *)platform_cell_taken((embed_word)parts[images].count + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    KrepFileRead set = {set_bytes, ok ? parts[images].count : 0ULL, 0ULL, 0};
    unsigned long long leaves = 0ULL;
    ok = ok && ENGINE_CHECK(set_bytes != EMBED_NULL, &set_bytes, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_part_read(shard, &parts[images], set_bytes, error) != 0) &&
         (krep_construction_counted(&set, &leaves, error) != 0) &&
         (krep_construction_parse(&set, leaves, &side, error) != 0);
    platform_cell_released(set_bytes, platform_place_g_program_owner);
    if (ok && (parent == KREP_PARENT_ZARR))
    {
        ok = entry_zarr_shard_filed(shard, parts, images, &side, folder, heard, lanes_most, roots, record, error);
        platform_cell_released(roots, platform_place_g_program_owner);
        platform_cell_released(parts, platform_place_g_program_owner);
        krep_side_release(&side);
        return ok;
    }
    // The parent goes to its file a piece at a time as each crystal gives its image or tile, each piece at its place.
    // The load thus holds one image or tile and never the whole file. The writer checks the CRC-32 over the pieces in
    // the file's order, and a file that fails it goes
    const unsigned long long whole = ok ? side.member_bytes[0] : 0ULL;
    EntryShardFile file;
    file.error = error;
    file.heard = heard;
    const EntryParentFolder filed = {folder, error, EMBED_NULL, 0ULL};
    const int to_file = ok && (folder != EMBED_NULL);
    // only a file the load made goes on a failure, since a path that failed its checks may name another
    const int made = to_file &&
                     entry_member_placed(&filed, side.names, side.name_start[1], file.path, EMBED_SIZEOF(file.path)) &&
                     ENGINE_IO(platform_file_written(file.path, file.path, 0ULL) != 0, file.path, error);
    ok = ok && (!to_file || made);
    EntryShardWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    writer.parent = parent;
    ok = ok && entry_writer_begun(&writer, parent, &side, to_file ? entry_shard_placed : EMBED_NULL, &file, error) &&
         entry_shard_leaves(shard, parts, images, &side, &writer, lanes_most, roots, record, error);
    const long long written = entry_writer_ended(&writer, ok, error);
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
