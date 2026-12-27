// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_listing.c: the listing, geff arrays, lanes and the iapx codec
#include "../../base/error_frame/error_note.h"
#include "../../codecs/kcr/compression.h"
#include "../../codecs/tower/tower_device.h"
#include "../../file_defs/kcr/kcr.h"
#include "../../file_defs/kcr/tower_level.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "entry_crystal.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int engine_listing_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

static int entry_order_names(const void *left, const void *right)
{
    return engine_listing_text_order(*(const char *const *)left, *(const char *const *)right,
                                     PLATFORM_TEXT_TO_TERMINATOR);
}

// What one pass of a listing gathers: the folder, whether it lists the samples of a set, and the names. The count pass
// has no list and counts the names alone. The fill pass copies each name into the list, at max `room` of them
typedef struct
{
    const char *directory;
    int samples_of_set;
    char **listed;
    unsigned long long room;
    unsigned long long count;
    int refused;
} EntryListing;

// one entry of the folder, which the platform heard: its stem kept where it names a sample
static void entry_listing_named(void *context, const char *name, int folder)
{
    (void)folder;
    // Explicit cast takes the context that entry_listing gave as the listing that it holds
    EntryListing *const listing = (EntryListing *)context;
    if (name[0] == '.')
    {
        return;
    }
    char stem[ENTRY_PATH_CAPACITY];
    {
        VerbaLinea buffer_line = mmgr_line_over(stem, EMBED_SIZEOF(stem));
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    int has_sample = 0;
    if (listing->samples_of_set != 0)
    {
        char character[ENTRY_PATH_CAPACITY];
        has_sample =
            engine_sample_path(character, EMBED_SIZEOF(character), listing->directory, name, ENTRY_CRYSTAL_SUFFIX) &&
            entry_exists(character);
    }
    for (unsigned int suffix = 0u;
         (listing->samples_of_set == 0) && (has_sample == 0) && (suffix < ENTRY_SOURCE_SUFFIX_COUNT); suffix += 1u)
    {
        if (entry_ends(stem, ENTRY_SOURCE_SUFFIXES[suffix]))
        {
            stem[EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR) -
                 EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = ENTRY_SOURCE_SUFFIXES[suffix],
                            .cap = PLATFORM_TEXT_TO_TERMINATOR)] = '\0';
            has_sample = 1;
        }
    }
    if ((has_sample == 0) || (listing->refused != 0))
    {
        return;
    }
    if (listing->listed == EMBED_NULL)
    {
        listing->count += 1ULL;
        return;
    }
    // a name that the folder gained after the count pass passes the room: the listing refuses
    if (listing->count >= listing->room)
    {
        listing->refused = 1;
        return;
    }
    const embed_word size =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    // the name goes back to the caller with its list, and the caller gives it back. No call holds that life: the
    // persistent tier
    char *const copy = (char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (copy == EMBED_NULL)
    {
        listing->refused = 1;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = stem, .bytes = size);
    listing->listed[listing->count] = copy;
    listing->count += 1ULL;
}

static unsigned int entry_listing(const char *directory, char ***names, int samples_of_set)
{
    *names = EMBED_NULL;
    // the count pass: a folder that the system does not open lists no names
    EntryListing listing = {directory, samples_of_set, EMBED_NULL, 0ULL, 0ULL, 0};
    (void)platform_folder_listed(directory, entry_listing_named, &listing);
    const unsigned long long room = listing.count;
    // The list goes back to the caller, which gives it back. No call holds that life: the persistent tier. The names
    // end in EMBED_NULL, which the list holds past its count
    char **const listed = (char **)platform_cell_cleared(room + 1ULL, EMBED_SIZEOF(char *),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (listed == EMBED_NULL)
    {
        return 0u;
    }
    // the fill pass, into the list that the count pass sized
    listing.listed = listed;
    listing.room = room;
    listing.count = 0ULL;
    (void)platform_folder_listed(directory, entry_listing_named, &listing);
    const unsigned long long count = listing.count;
    if (listing.refused != 0)
    {
        for (unsigned long long found_at = 0ULL; found_at < count; found_at += 1ULL)
        {
            platform_cell_released(listed[found_at], platform_place_g_program_owner);
        }
        platform_cell_released(listed, platform_place_g_program_owner);
        return 0u;
    }
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room = platform_cell_taken(count * (unsigned long long)(EMBED_SIZEOF(char *)),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = listed, .bytes = EMBED_SIZEOF(char *), .scratch = sort_room,
                         .count = (embed_word)count, .order = entry_order_names);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    *names = listed;
    // a listing holds fewer names than an unsigned int counts
    return (unsigned int)count;
}

unsigned int engine_source_samples(const char *source, char ***names)
{
    // a parquet file's samples are its members, named and ordered as parquet_members gives them
    const unsigned int members = entry_is_file(source) ? parquet_members(entry_ingest_tools(), source, names) : 0u;
    return (members != 0u) ? members : entry_listing(source, names, 0);
}

unsigned int engine_set_samples(const char *set, char ***names)
{
    return entry_listing(set, names, 1);
}

static long long entry_geff_array(const char *root, const char *leaf, unsigned long long want_rank,
                                  unsigned long long *rows, unsigned char **bytes)
{
    char path[ENTRY_PATH_CAPACITY];
    char array_root[ENTRY_PATH_CAPACITY];
    ZarrLayout layout;
    *bytes = EMBED_NULL;
    if ((entry_joined(path, EMBED_SIZEOF(path), root, leaf) == 0) ||
        (entry_zarr_describe(path, EMBED_NULL, &layout, array_root, EMBED_SIZEOF(array_root)) == 0) ||
        (layout.extent.rank != want_rank) || (layout.extent.element_bytes != 8u) ||
        (layout.extent.element_type == ENGINE_ELEMENT_FLOAT))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, root);
            mmgr_line_put(&engine_note.line, "/");
            mmgr_line_put(&engine_note.line, leaf);
            mmgr_line_put(&engine_note.line, ": not an 8 byte integer array of rank ");
            mmgr_line_decimal(&engine_note.line, want_rank, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return -1LL;
    }
    unsigned long long elements = 1ULL;
    for (unsigned int axis = 0u; axis < layout.extent.rank; axis += 1u)
    {
        elements *= layout.extent.sizes[axis];
    }
    *rows = layout.extent.sizes[0];
    unsigned char *const out = (unsigned char *)platform_cell_taken(
        (embed_word)(elements * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ZarrReadRequest read;
    read.root = array_root;
    read.layout = &layout;
    read.tools = entry_ingest_tools();
    read.first = 0ULL;
    read.end = layout.extent.sizes[0];
    read.out = out;
    read.out_capacity = elements * 8ULL;
    read.low = EMBED_NULL;
    read.high = EMBED_NULL;
    if ((out == EMBED_NULL) || ((elements != 0ULL) && (zarr_read(&read) != (long long)(elements * 8ULL))))
    {
        platform_cell_released(out, platform_place_g_program_owner);
        return -1LL;
    }
    *bytes = out;
    return (long long)elements;
}

void engine_geff_release(EngineGeff *geff)
{
    platform_cell_released(geff->node_identity, platform_place_g_program_owner);
    platform_cell_released(geff->node_place, platform_place_g_program_owner);
    platform_cell_released(geff->edge_ends, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = geff, .bytes = EMBED_SIZEOF(*geff), .val = 0);
}

long engine_geff_read(const char *path, EngineGeff *geff)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = geff, .bytes = EMBED_SIZEOF(*geff), .val = 0);
    static const char *const PLACES[4] = {"nodes/props/t/values", "nodes/props/z/values", "nodes/props/y/values",
                                          "nodes/props/x/values"};
    unsigned long long rows = 0ULL;
    unsigned char *ids = EMBED_NULL;
    unsigned char *edges = EMBED_NULL;
    unsigned char *places[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    int ok = (entry_geff_array(path, "nodes/ids", 1ULL, &geff->nodes, &ids) >= 0LL);
    for (unsigned int axis = 0u; ok && (axis < 4u); axis += 1u)
    {
        ok = (entry_geff_array(path, PLACES[axis], 1ULL, &rows, &places[axis]) >= 0LL) && (rows == geff->nodes);
    }
    ok = ok && (entry_geff_array(path, "edges/ids", 2ULL, &geff->edges, &edges) >= 0LL);
    // the caller gives the graph back with engine_geff_release before its call returns: cells of the temporary tier
    geff->node_identity = ok ? (unsigned long long *)platform_cell_taken(
                                   (embed_word)(geff->nodes + 1ULL) * EMBED_SIZEOF(unsigned long long),
                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                             : EMBED_NULL;
    geff->node_place =
        ok ? (long long *)platform_cell_taken((embed_word)(geff->nodes + 1ULL) * 4u * EMBED_SIZEOF(long long),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && (geff->node_identity != EMBED_NULL) && (geff->node_place != EMBED_NULL);
    for (unsigned long long node = 0ULL; ok && (node < geff->nodes); node += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &geff->node_identity[node], .src = &ids[8ULL * node], .bytes = 8u);
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &geff->node_place[(4ULL * node) + axis],
                       .src = &places[axis][8ULL * node], .bytes = 8u);
        }
    }
    if (ok)
    {
        geff->edge_ends = (unsigned long long *)edges;
        edges = EMBED_NULL;
    }
    platform_cell_released(ids, platform_place_g_program_owner);
    platform_cell_released(edges, platform_place_g_program_owner);
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        platform_cell_released(places[axis], platform_place_g_program_owner);
    }
    if (ok == 0)
    {
        engine_geff_release(geff);
        return ENGINE_ERROR;
    }
    return 0L;
}

long engine_iapx_head(const char *set, const char *sample, unsigned long long extent[4], EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    char path[ENTRY_PATH_CAPACITY];
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = EMBED_SIZEOF(stream), .val = 0);
    if ((ENGINE_CHECK(engine_sample_path(path, EMBED_SIZEOF(path), set, sample, ENTRY_CRYSTAL_SUFFIX) != 0, sample,
                      error, ENGINE_ERROR_REQUEST) == 0) ||
        (krep_crystal_head(path, &stream, EMBED_NULL, error) == 0))
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = stream.extent, .bytes = EMBED_SIZEOF(stream.extent));
    return 0L;
}

unsigned long long entry_lanes(const unsigned long long extent[4])
{
    unsigned long long lanes = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if ((extent[axis] == 0ULL) || (extent[axis] > (1ULL << 40u)) || (lanes > ((1ULL << 40u) / extent[axis])))
        {
            return 0ULL;
        }
        lanes *= extent[axis];
    }
    return lanes;
}

// the scratch of the host's tower over `extent`, as the tower sizes it
static int *entry_tower_scratch(const unsigned long long extent[4])
{
    return (int *)platform_cell_taken((embed_word)tower_host_scratch_ints(extent) * EMBED_SIZEOF(int),
                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

// The decoded `coefficients` of the stream lowered on the device, or on the host where there is none. The rebuilt
// samples go in `rebuilt`, a room of the lanes of the extent. The count of the samples that differ from `lanes` goes in
// `*mismatches`, 0 where `lanes` is EMBED_NULL. The lower on the host changes the coefficients. 1, or 0 with the error
// set
static int entry_lattice_lowered(const EngineStream *stream, int *coefficients, const unsigned short *lanes,
                                 unsigned short *rebuilt, unsigned long long *mismatches, EngineError *error)
{
    const unsigned long long count = entry_lanes(stream->extent);
    // each plane of the parent's element is a tower of its own (compression.h)
    const unsigned int planes = entry_parent_planes(stream->parent.element);
    unsigned long long plane[4];
    const int planed = compression_plane_extent(stream->extent, planes, plane);
    const unsigned long long plane_lanes = planed ? entry_lanes(plane) : 0ULL;
    const unsigned long long lower_begun = platform_clock_ns();
    int ok = entry_going(error) && ENGINE_CHECK(planed, stream, error, ENGINE_ERROR_REQUEST);
    if ((ok != 0) && (entry_on_device() != 0))
    {
        unsigned long long differ = 0ULL;
        for (unsigned int at = 0u; (ok != 0) && (at < planes); at += 1u)
        {
            const unsigned long long from = at * plane_lanes;
            unsigned long long plane_differ = 0ULL;
            TowerLowerJobRequest lower;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = EMBED_SIZEOF(lower), .val = 0);
            lower.coefficients = coefficients + from;
            lower.lanes = (lanes != EMBED_NULL) ? (lanes + from) : EMBED_NULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = plane, .bytes = EMBED_SIZEOF(lower.extent));
            lower.mismatches = (mismatches != EMBED_NULL) ? &plane_differ : EMBED_NULL;
            lower.rebuilt = rebuilt + from;
            lower.error = error;
            ok = tower_lower_job(&lower) == 0L;
            differ += plane_differ;
        }
        if ((ok != 0) && (mismatches != EMBED_NULL))
        {
            *mismatches = differ;
        }
    }
    else if (ok != 0)
    {
        int *const scratch = entry_tower_scratch(plane);
        ok = ENGINE_CHECK(scratch != EMBED_NULL, &scratch, error, ENGINE_ERROR_RESOURCE);
        for (unsigned int at = 0u; (ok != 0) && (at < planes); at += 1u)
        {
            ok = tower_host_lower(plane, coefficients + (at * plane_lanes), scratch) == 0L;
        }
        platform_cell_released(scratch, platform_place_g_program_owner);
        unsigned long long differ = 0ULL;
        unsigned long long outside = 0ULL;
        for (unsigned long long at = 0ULL; (ok != 0) && (at < count); at += 1ULL)
        {
            // a rebuilt value outside 16 bits is no sample, as tower_lower errors on it
            const int value = coefficients[at];
            outside += ((value < 0) || (value > 65535)) ? 1ULL : 0ULL;
            rebuilt[at] = (unsigned short)((unsigned int)value & 0xFFFFu);
            differ += ((lanes != EMBED_NULL) && (lanes[at] != rebuilt[at])) ? 1ULL : 0ULL;
        }
        ok = ok && ENGINE_CHECK(outside == 0ULL, &outside, error, ENGINE_ERROR_REQUEST);
        if ((ok != 0) && (mismatches != EMBED_NULL))
        {
            *mismatches = differ;
        }
    }
    entry_phase_timed(ENTRY_PHASE_LOWER, lower_begun);
    return ok;
}

// the decode's request of the stream into `coefficients`, with the job of the device's floors
static CompressionContextDecodeRequest entry_decode_request(const EngineStream *stream, int *coefficients,
                                                            EngineError *error)
{
    CompressionContextDecodeRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
    code.stream = stream->stream;
    code.bits = stream->bits;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = stream->extent, .bytes = EMBED_SIZEOF(code.extent));
    code.coefficients = coefficients;
    code.error = error;
    // each plane of the parent's element is a tower of its own (compression.h)
    code.planes = entry_parent_planes(stream->parent.element);
    code.floors = entry_compression_floors();
    return code;
}

// a temporary cell of the coefficients of the stream's extent, EMBED_NULL where the extent holds no lane
static int *entry_coefficients_taken(const EngineStream *stream)
{
    const unsigned long long count = entry_lanes(stream->extent);
    return (count != 0ULL) ? (int *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                           : EMBED_NULL;
}

// The lanes from their bytes, two a lane, the low byte first, as the byte form and the raw form hold them (kcr.h)
static void entry_lanes_unlaid(const unsigned char *bytes, unsigned long long count, unsigned short *lanes)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        lanes[at] = (unsigned short)((unsigned int)bytes[2ULL * at] | ((unsigned int)bytes[(2ULL * at) + 1ULL] << 8u));
    }
}

// The bytes of a stream of the byte form or the raw form, back to the lanes in `rebuilt`. A raw stream holds the bytes
// of the lanes, and a stream of the byte form holds their code. 1, or 0 with the error set
static int entry_bytes_decoded(const EngineStream *stream, unsigned short *rebuilt, EngineError *error)
{
    const unsigned long long count = entry_lanes(stream->extent);
    const unsigned long long length = stream->bits / 8ULL;
    const int raw = KREP_BASIS_FORM(stream->basis) == KREP_FORM_RAW;
    unsigned char *const code = (unsigned char *)platform_cell_taken(
        (embed_word)length + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const laid =
        (raw || (code == EMBED_NULL))
            ? EMBED_NULL
            : (unsigned char *)platform_cell_taken((embed_word)(2ULL * count), platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK((code != EMBED_NULL) && (raw || (laid != EMBED_NULL)), &code, error, ENGINE_ERROR_RESOURCE) &&
             ENGINE_CHECK(!raw || (length == (2ULL * count)), stream, error, ENGINE_ERROR_REQUEST);
    if (ok != 0)
    {
        compression_stream_taken(stream->stream, length, code);
    }
    ok = ok && (raw || compression_bytes_decode(code, length, laid, 2ULL * count, error));
    if (ok != 0)
    {
        entry_lanes_unlaid(raw ? code : laid, count, rebuilt);
    }
    platform_cell_released(laid, platform_place_g_program_owner);
    platform_cell_released(code, platform_place_g_program_owner);
    return ok;
}

// The stream of a flat crystal decoded on the host into `rebuilt`. kcr decoded the lanes with no floor, and so no
// lower follows. 1, or 0 with the error set
static int entry_flat_decoded(const EngineStream *stream, unsigned short *rebuilt, EngineError *error)
{
    const unsigned long long count = entry_lanes(stream->extent);
    int *const values = entry_coefficients_taken(stream);
    CompressionContextDecodeRequest code = entry_decode_request(stream, values, error);
    // the flat code lifts no floor, and so no floor goes to the device
    code.flat = 1u;
    code.floors = EMBED_NULL;
    int ok = ENGINE_CHECK(values != EMBED_NULL, &values, error, ENGINE_ERROR_RESOURCE) &&
             (compression_context_decode(&code) == 0L);
    unsigned long long outside = 0ULL;
    for (unsigned long long at = 0ULL; (ok != 0) && (at < count); at += 1ULL)
    {
        // a decoded value outside 16 bits is no sample
        outside += ((values[at] < 0) || (values[at] > 65535)) ? 1ULL : 0ULL;
        rebuilt[at] = (unsigned short)((unsigned int)values[at] & 0xFFFFu);
    }
    ok = ok && ENGINE_CHECK(outside == 0ULL, &outside, error, ENGINE_ERROR_REQUEST);
    platform_cell_released(values, platform_place_g_program_owner);
    return ok;
}

// The stream of a crystal of a form other than the tower (kcr.h), decoded on the host into `rebuilt`. The count of the
// samples that differ from `lanes` goes in `*mismatches`, 0 where `lanes` is EMBED_NULL. 1, or 0 with the error set
static int entry_form_decoded(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                              unsigned long long *mismatches, EngineError *error)
{
    const unsigned long long decode_begun = platform_clock_ns();
    const int ok = (KREP_BASIS_FORM(stream->basis) == KREP_FORM_FLAT) ? entry_flat_decoded(stream, rebuilt, error)
                                                                      : entry_bytes_decoded(stream, rebuilt, error);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    const unsigned long long count = entry_lanes(stream->extent);
    unsigned long long differ = 0ULL;
    for (unsigned long long at = 0ULL; (ok != 0) && (lanes != EMBED_NULL) && (at < count); at += 1ULL)
    {
        differ += (lanes[at] != rebuilt[at]) ? 1ULL : 0ULL;
    }
    if ((ok != 0) && (mismatches != EMBED_NULL))
    {
        *mismatches = differ;
    }
    return ok;
}

// A stream of the lanes' words decoded on the host, then lowered on the device, or on the host where there is none.
// The rebuilt samples go in `rebuilt`, a room of the lanes of the extent. The count of the samples that differ from
// `lanes` goes in `*mismatches`, 0 where `lanes` is EMBED_NULL. A stream of another form than the tower decodes on the
// host alone. 1, or 0 with the error set
static int entry_words_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                              unsigned long long *mismatches, EngineError *error)
{
    if (KREP_BASIS_FORM(stream->basis) != KREP_FORM_TOWER)
    {
        return entry_form_decoded(stream, lanes, rebuilt, mismatches, error);
    }
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(coefficients != EMBED_NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
             (compression_context_decode(&code) == 0L);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    ok = ok && entry_lattice_lowered(stream, coefficients, lanes, rebuilt, mismatches, error);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

// The rank form of a wide element (kcr.h). An element's key is its lanes' words joined, the high plane first. A signed
// element's lanes hold its top word plus 2^15. The keys of a signed or an unsigned element thus sort as the elements
// do. `sign` is the key's top bit.
//
// A float's key turns: a negative float's bits all flip, and a positive float's sign bit sets. Its keys then sort as
// the floats do, and the ranks of a field that crosses 0 stay near each other
static unsigned long long entry_rank_key(unsigned long long word, unsigned long long sign, int floats)
{
    const unsigned long long width = (sign << 1u) - 1ULL;
    return (floats == 0) ? word : (((word & sign) != 0ULL) ? (~word & width) : (word | sign));
}

// the element's words from its key: the reverse of entry_rank_key
static unsigned long long entry_rank_word(unsigned long long key, unsigned long long sign, int floats)
{
    const unsigned long long width = (sign << 1u) - 1ULL;
    return (floats == 0) ? key : (((key & sign) != 0ULL) ? (key & ~sign) : (~key & width));
}

// The side of the table's square: the least side whose square holds `ranks`. The ranks word thus gives it, and the
// head holds no word of it. A square lifts as any image does, and a row of 65,536 values would not
static unsigned long long entry_rank_side(unsigned long long ranks)
{
    unsigned long long side = 1ULL;
    while ((side * side) < ranks)
    {
        side += 1ULL;
    }
    return side;
}

// the key of sample `at` of `count`, from its words in the planes of `lanes`
static unsigned long long entry_rank_lanes_key(const unsigned short *lanes, unsigned long long at,
                                               unsigned long long count, unsigned int planes)
{
    unsigned long long word = 0ULL;
    for (unsigned int plane = 0u; plane < planes; plane += 1u)
    {
        word = (word << 16u) | (unsigned long long)lanes[(plane * count) + at];
    }
    return word;
}

// A view of the ranks' part of `stream` in `ranks`, and of its table's part in `table`. The ranks are one plane of
// 16-bit lanes along t. The table is the planes of the element over the square
static void entry_rank_views(const EngineStream *stream, EngineStream *ranks, EngineStream *table)
{
    const unsigned int planes = entry_parent_planes(stream->parent.element);
    const unsigned long long rank_limbs = (stream->rank_bits + 31ULL) / 32ULL;
    const unsigned long long side = entry_rank_side(stream->ranks);
    *ranks = *stream;
    ranks->extent[0] = stream->extent[0] / planes;
    ranks->parent.element = KREP_PARENT_ELEMENT(2u, 0u);
    ranks->bits = stream->rank_bits;
    ranks->chunks = (ranks->bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS;
    ranks->ranks = 0ULL;
    ranks->rank_bits = 0ULL;
    ranks->offsets = EMBED_NULL;
    *table = *ranks;
    table->extent[0] = planes;
    table->extent[1] = 1ULL;
    table->extent[2] = side;
    table->extent[3] = side;
    table->parent.element = stream->parent.element;
    table->bits = stream->bits - (32ULL * rank_limbs);
    table->chunks = (table->bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS;
    table->stream = stream->stream + rank_limbs;
}

// The keys of the table from its decoded words, each its step from the one before. Each step after the first is above
// 0 and stays inside the key's width, and each word of the square past the table is 0. Each word that the stream
// decodes to is thus one that the table fixes. 1, or 0 with the error set
static int entry_rank_keys(const unsigned short *words, unsigned long long ranks, unsigned int planes,
                           unsigned long long *keys, EngineError *error)
{
    const unsigned long long side = entry_rank_side(ranks);
    const unsigned long long square = side * side;
    const unsigned long long width = (planes == 4u) ? ~0ULL : ((1ULL << (16u * planes)) - 1ULL);
    unsigned long long broken = 0ULL;
    unsigned long long key = 0ULL;
    for (unsigned long long at = 0ULL; at < square; at += 1ULL)
    {
        const unsigned long long step = entry_rank_lanes_key(words, at, square, planes);
        if (at >= ranks)
        {
            broken += (step != 0ULL) ? 1ULL : 0ULL;
            continue;
        }
        broken += ((at != 0ULL) && ((step == 0ULL) || (step > (width - key)))) ? 1ULL : 0ULL;
        key = (at == 0ULL) ? step : (key + step);
        keys[at] = key;
    }
    return ENGINE_CHECK(broken == 0ULL, &broken, error, ENGINE_ERROR_LOGIC);
}

// The stream of ranks decoded. The ranks and the table each decode as a stream of their own. Each sample's words then
// come from its rank's key. The bits of the ranks' last limb past its part are 0, as the writer leaves them. 1, or 0
// with the error set
static int entry_ranks_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                              unsigned long long *mismatches, EngineError *error)
{
    const unsigned int planes = entry_parent_planes(stream->parent.element);
    const unsigned long long count = entry_lanes(stream->extent) / planes;
    const unsigned long long side = entry_rank_side(stream->ranks);
    const unsigned int tail = (unsigned int)(stream->rank_bits % 32ULL);
    const unsigned long long rank_limbs = (stream->rank_bits + 31ULL) / 32ULL;
    int ok = ENGINE_CHECK((planes >= 2u) && ((stream->extent[0] % planes) == 0ULL) &&
                              ((tail == 0u) || ((stream->stream[rank_limbs - 1ULL] >> tail) == 0u)),
                          stream, error, ENGINE_ERROR_LOGIC);
    EngineStream rank_view;
    EngineStream table_view;
    entry_rank_views(stream, &rank_view, &table_view);
    // the cells go back before the call returns: the temporary tier
    unsigned short *const ranks =
        ok ? (unsigned short *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned short *const words =
        ok ? (unsigned short *)platform_cell_taken((embed_word)(planes * side * side) * EMBED_SIZEOF(unsigned short),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long *const keys =
        ok ? (unsigned long long *)platform_cell_taken((embed_word)stream->ranks * EMBED_SIZEOF(unsigned long long),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok &&
         ENGINE_CHECK((ranks != EMBED_NULL) && (words != EMBED_NULL) && (keys != EMBED_NULL), &ranks, error,
                      ENGINE_ERROR_RESOURCE) &&
         entry_words_decode(&rank_view, EMBED_NULL, ranks, EMBED_NULL, error) &&
         entry_words_decode(&table_view, EMBED_NULL, words, EMBED_NULL, error);
    const unsigned long long ranks_begun = platform_clock_ns();
    ok = ok && entry_rank_keys(words, stream->ranks, planes, keys, error);
    const unsigned long long sign = 1ULL << ((16u * planes) - 1u);
    const int floats = (KREP_PARENT_ELEMENT_TYPE(stream->parent.element) == ENGINE_ELEMENT_FLOAT);
    unsigned long long outside = 0ULL;
    unsigned long long differ = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        const unsigned long long rank = ranks[at];
        outside += (rank >= stream->ranks) ? 1ULL : 0ULL;
        const unsigned long long word = entry_rank_word(keys[(rank < stream->ranks) ? rank : 0ULL], sign, floats);
        for (unsigned int plane = 0u; plane < planes; plane += 1u)
        {
            const unsigned long long lane = (plane * count) + at;
            rebuilt[lane] = (unsigned short)((word >> (16u * (planes - 1u - plane))) & 0xFFFFULL);
            differ += ((lanes != EMBED_NULL) && (lanes[lane] != rebuilt[lane])) ? 1ULL : 0ULL;
        }
    }
    entry_phase_timed(ENTRY_PHASE_RANKS, ranks_begun);
    ok = ok && ENGINE_CHECK(outside == 0ULL, &outside, error, ENGINE_ERROR_LOGIC);
    if (ok && (mismatches != EMBED_NULL))
    {
        *mismatches = differ;
    }
    platform_cell_released(keys, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
    platform_cell_released(ranks, platform_place_g_program_owner);
    return ok;
}

// The crystal's stream decoded: its words, or its ranks and their table where the head counts ranks (kcr.h)
int entry_iapx_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                      unsigned long long *mismatches, EngineError *error)
{
    return (stream->ranks != 0ULL) ? entry_ranks_decode(stream, lanes, rebuilt, mismatches, error)
                                   : entry_words_decode(stream, lanes, rebuilt, mismatches, error);
}

int entry_iapx_decode_begun(const EngineStream *stream, CompressionPending *pending, EngineError *error)
{
    pending->state = EMBED_NULL;
    // a stream of ranks is two codes, and waits in no slot: the end decodes it at once
    if (stream->ranks != 0ULL)
    {
        return 1;
    }
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    // a crystal of another form than the tower has no floor, and it decodes on the host at its end
    if ((slots == EMBED_NULL) || (KREP_BASIS_FORM(stream->basis) != KREP_FORM_TOWER))
    {
        return 1;
    }
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    // an answer of 1 leaves the pending code empty, and the end then decodes the stream at once
    const int ok = ENGINE_CHECK(coefficients != EMBED_NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
                   (compression_context_decode_begun(&code, slots, pending) != COMPRESSION_ERROR);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

int entry_iapx_decode_ended(const EngineStream *stream, CompressionPending *pending, const unsigned short *lanes,
                            unsigned short *rebuilt, unsigned long long *mismatches, EngineError *error)
{
    if (stream->ranks != 0ULL)
    {
        compression_pending_released(pending);
        return entry_ranks_decode(stream, lanes, rebuilt, mismatches, error);
    }
    if (KREP_BASIS_FORM(stream->basis) != KREP_FORM_TOWER)
    {
        compression_pending_released(pending);
        return entry_form_decoded(stream, lanes, rebuilt, mismatches, error);
    }
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(coefficients != EMBED_NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
             (((pending->state != EMBED_NULL) ? compression_context_decode_ended(&code, pending)
                                              : compression_context_decode(&code)) == 0L);
    compression_pending_released(pending);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    ok = ok && entry_lattice_lowered(stream, coefficients, lanes, rebuilt, mismatches, error);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

// The lattice `lanes` or `values` on the host lifted into `coefficients` on the device, or on the host where there is
// none. `floors` takes the most floors of any plane. 1, or 0 with the error set
static int entry_lattice_lifted(const unsigned short *lanes, const int *values, const unsigned long long extent[4],
                                unsigned int planes, int *coefficients, unsigned int *floors, EngineError *error)
{
    const unsigned long long lift_begun = platform_clock_ns();
    const unsigned long long count = entry_lanes(extent);
    unsigned long long plane[4];
    const int planed = compression_plane_extent(extent, planes, plane);
    const unsigned long long plane_lanes = planed ? entry_lanes(plane) : 0ULL;
    int ok = entry_going(error) &&
             ENGINE_CHECK(coefficients != EMBED_NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
             ENGINE_CHECK(planed, &planes, error, ENGINE_ERROR_REQUEST);
    // each plane of the parent's element lifts as a tower of its own (compression.h). The floors are the most of any
    *floors = 0u;
    if ((ok != 0) && (entry_on_device() != 0))
    {
        for (unsigned int at = 0u; (ok != 0) && (at < planes); at += 1u)
        {
            const unsigned long long from = at * plane_lanes;
            unsigned int plane_floors = 0u;
            TowerLiftJobRequest lift;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = EMBED_SIZEOF(lift), .val = 0);
            lift.lanes = (lanes != EMBED_NULL) ? (lanes + from) : EMBED_NULL;
            lift.values = (values != EMBED_NULL) ? (values + from) : EMBED_NULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = plane, .bytes = EMBED_SIZEOF(lift.extent));
            lift.coefficients = coefficients + from;
            lift.floors = &plane_floors;
            lift.error = error;
            ok = tower_lift_job(&lift) == 0L;
            *floors = (plane_floors > *floors) ? plane_floors : *floors;
        }
    }
    else if (ok != 0)
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            coefficients[at] = (values != EMBED_NULL) ? values[at] : (int)lanes[at];
        }
        int *const scratch = entry_tower_scratch(plane);
        ok = ENGINE_CHECK(scratch != EMBED_NULL, &scratch, error, ENGINE_ERROR_RESOURCE);
        for (unsigned int at = 0u; (ok != 0) && (at < planes); at += 1u)
        {
            unsigned int plane_floors = 0u;
            // a value past ENGINE_COEFFICIENT_LIMIT errors as tower_lift errors on it
            ok = ENGINE_CHECK(tower_host_lift(plane, coefficients + (at * plane_lanes), scratch, &plane_floors) == 0L,
                              &coefficients, error, ENGINE_ERROR_REQUEST);
            *floors = (plane_floors > *floors) ? plane_floors : *floors;
        }
        platform_cell_released(scratch, platform_place_g_program_owner);
    }
    entry_phase_timed(ENTRY_PHASE_LIFT, lift_begun);
    return ok;
}

// The encode's request of `coefficients` of `extent`, its stream into `stream` and `cells`, with the job of the
// device's floors. With EMBED_NULL `cells` the encode counts the bytes of its code alone, and `stream` takes its bits
static CompressionContextEncodeRequest entry_encode_request(int *coefficients, const unsigned long long extent[4],
                                                            unsigned int planes, CompressionCells *cells,
                                                            EngineStream *stream, EngineError *error)
{
    CompressionContextEncodeRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
    code.coefficients = coefficients;
    code.planes = planes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = extent, .bytes = EMBED_SIZEOF(code.extent));
    code.chunks = &stream->chunks;
    code.bits = &stream->bits;
    code.offsets = &stream->offsets;
    code.stream = &stream->stream;
    code.error = error;
    code.cells = cells;
    code.floors = entry_compression_floors();
    code.counted = (cells == EMBED_NULL) ? 1u : 0u;
    return code;
}

// The lattice `lanes` or `values` on the host lifted on the device, or on the host where there is none. The
// coefficients then take the crystal's code on the host, its stream in `stream` and in the caller's `cells`. 1, or 0
// with the error set
static int entry_lattice_encoded(const unsigned short *lanes, const int *values, const unsigned long long extent[4],
                                 unsigned int planes, CompressionCells *cells, EngineStream *stream,
                                 unsigned int *floors, EngineError *error)
{
    const unsigned long long count = entry_lanes(extent);
    int *const coefficients = (count != 0ULL)
                                  ? (int *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(int),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                  : EMBED_NULL;
    int ok = entry_lattice_lifted(lanes, values, extent, planes, coefficients, floors, error);
    const CompressionContextEncodeRequest code =
        entry_encode_request(coefficients, extent, planes, cells, stream, error);
    const unsigned long long code_begun = platform_clock_ns();
    ok = ok && (compression_context_encode(&code) == 0L);
    entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

int entry_iapx_lifted(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                      int *coefficients, unsigned int *floors, EngineError *error)
{
    return entry_lattice_lifted(lanes, EMBED_NULL, extent, planes, coefficients, floors, error);
}

int entry_iapx_code_begun(int *coefficients, const unsigned long long extent[4], unsigned int planes,
                          CompressionCells *cells, EngineStream *stream, CompressionPending *pending,
                          EngineError *error)
{
    pending->state = EMBED_NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = EMBED_SIZEOF(stream->extent));
    const CompressionContextEncodeRequest code =
        entry_encode_request(coefficients, extent, planes, cells, stream, error);
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    const unsigned long long code_begun = platform_clock_ns();
    // a code that cannot wait in slots codes at once
    const long answer = (slots != EMBED_NULL) ? compression_context_encode_begun(&code, slots, pending) : 1L;
    const int ok = (answer == 0L) || ((answer == 1L) && (compression_context_encode(&code) == 0L));
    entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
    return ok;
}

int entry_iapx_code_ended(const unsigned long long extent[4], unsigned int planes, CompressionCells *cells,
                          EngineStream *stream, CompressionPending *pending, EngineError *error)
{
    if (pending->state == EMBED_NULL)
    {
        return 1;
    }
    const CompressionContextEncodeRequest code = entry_encode_request(EMBED_NULL, extent, planes, cells, stream, error);
    const unsigned long long code_begun = platform_clock_ns();
    const int ok = compression_context_encode_ended(&code, pending) == 0L;
    compression_pending_released(pending);
    entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
    return ok;
}

// The bytes that the basis word adds to the head where it names a form: two bytes of 7 bits
#define ENTRY_FORM_HEAD_BYTES 2ULL

EMBED_STATIC_ASSERT(EMBED_BIG_ENDIAN == 0, "the byte form and the raw form read the lanes low byte first");

// The stream of `bytes` in place of the stream in `stream` and `cells`, and the form named in the basis word. With
// EMBED_NULL `cells` the stream takes the bits of the `length` bytes alone. 1, or 0 with the error set
static int entry_form_put(const unsigned char *bytes, unsigned long long length, unsigned int form,
                          CompressionCells *cells, EngineStream *stream, EngineError *error)
{
    const int ok =
        (cells == EMBED_NULL) || compression_stream_given(bytes, length, cells, &stream->chunks, &stream->bits,
                                                          &stream->offsets, &stream->stream, error);
    stream->bits = (cells == EMBED_NULL) ? (8ULL * length) : stream->bits;
    stream->basis = ok ? KREP_BASIS_FORMED(stream->basis, form) : stream->basis;
    return ok;
}

// The flat code of `lanes` of `extent` into `flat` and the caller's `flat_cells`. With EMBED_NULL `flat_cells` the code
// counts its bytes alone. 1, or 0 with the error set
static int entry_flat_coded(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                            CompressionCells *flat_cells, EngineStream *flat, EngineError *error)
{
    const unsigned long long count = entry_lanes(extent);
    int *const values = (int *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(int),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(values != EMBED_NULL, &values, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long at = 0ULL; (ok != 0) && (at < count); at += 1ULL)
    {
        values[at] = (int)lanes[at];
    }
    CompressionContextEncodeRequest code = entry_encode_request(values, extent, planes, flat_cells, flat, error);
    // the flat code lifts no floor, and so no floor goes to the device
    code.flat = 1u;
    code.floors = EMBED_NULL;
    ok = ok && (compression_context_encode(&code) == 0L);
    platform_cell_released(values, platform_place_g_program_owner);
    return ok;
}

// the form of EntryForm that the basis word of a stream of words names (kcr.h)
static unsigned int entry_form_named(unsigned long long basis)
{
    static const unsigned int named[KREP_FORM_LAST + 1u] = {ENTRY_FORM_WORDS, ENTRY_FORM_FLAT, ENTRY_FORM_BYTES,
                                                            ENTRY_FORM_RAW};
    const unsigned int form = KREP_BASIS_FORM(basis);
    return (form <= KREP_FORM_LAST) ? named[form] : (unsigned int)ENTRY_FORM_WORDS;
}

int entry_iapx_formed(const unsigned short *lanes, unsigned int planes, unsigned int forms,
                      const EntryBytesAhead *ahead, CompressionCells *cells, EngineStream *stream, unsigned int *kept,
                      EngineError *error)
{
    *kept = entry_form_named(stream->basis);
    // a stream of ranks keeps a basis of 0 (krep_io.c), and so it keeps its own form
    if ((KREP_BASIS_RULE(stream->basis) != TOWER_LEVEL_NONE) || (stream->ranks != 0ULL) ||
        ((forms & (ENTRY_FORM_FLAT | ENTRY_FORM_BYTES | ENTRY_FORM_RAW)) == 0u))
    {
        return 1;
    }
    const unsigned long long raw = 2ULL * entry_lanes(stream->extent);
    // a set with no tower takes the first form that it codes, at any size
    unsigned long long least = ((forms & ENTRY_FORM_WORDS) != 0u) ? (stream->bits / 8ULL) : ~0ULL;
    int ok = 1;
    // the flat form first. Its cells take the place of the tower's where it is less
    const unsigned long long form_begun = platform_clock_ns();
    CompressionCells flat_cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &flat_cells, .bytes = EMBED_SIZEOF(flat_cells), .val = 0);
    EngineStream flat;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &flat, .bytes = EMBED_SIZEOF(flat), .val = 0);
    const int flat_coded = (forms & ENTRY_FORM_FLAT) != 0u;
    // with EMBED_NULL `cells` each form counts its bytes alone, and no cell holds its stream
    ok = !flat_coded || entry_flat_coded(lanes, stream->extent, planes,
                                         (cells != EMBED_NULL) ? &flat_cells : EMBED_NULL, &flat, error);
    if ((ok != 0) && flat_coded && (((flat.bits / 8ULL) + ENTRY_FORM_HEAD_BYTES) < least))
    {
        if (cells != EMBED_NULL)
        {
            const CompressionCells tower_cells = *cells;
            *cells = flat_cells;
            flat_cells = tower_cells;
        }
        stream->chunks = flat.chunks;
        stream->bits = flat.bits;
        stream->offsets = flat.offsets;
        stream->stream = flat.stream;
        stream->basis = KREP_BASIS_FORMED(stream->basis, KREP_FORM_FLAT);
        least = flat.bits / 8ULL;
    }
    compression_cells_release(&flat_cells);
    entry_phase_timed(ENTRY_PHASE_FLAT, form_begun);
    // Then the byte form, in a cell of the most bytes of its code. A code that the caller ran ahead takes no cell, and
    // its failure set the error at its end. A count takes no cell
    const unsigned long long bytes_begun = platform_clock_ns();
    const int bytes_coded = (ok != 0) && ((forms & ENTRY_FORM_BYTES) != 0u);
    const unsigned long long bound = compression_bytes_bound(raw);
    const int bytes_written = bytes_coded && (ahead == EMBED_NULL) && (cells != EMBED_NULL);
    unsigned char *const code =
        bytes_written ? (unsigned char *)platform_cell_taken((embed_word)bound, platform_place_g_program_owner,
                                                             PLATFORM_TIER_TEMPORARY)
                      : EMBED_NULL;
    ok = ok && (!bytes_written || ENGINE_CHECK(code != EMBED_NULL, &code, error, ENGINE_ERROR_RESOURCE));
    // Explicit cast reads the lanes as their bytes, low byte first, as this host orders them
    const unsigned long long matched = (!bytes_coded || (ok == 0)) ? ~0ULL
                                       : (ahead != EMBED_NULL)
                                           ? ahead->length
                                           : compression_bytes_encode((const unsigned char *)lanes, raw, code,
                                                                      (code != EMBED_NULL) ? bound : 0ULL, error);
    ok = ok && (!bytes_coded || (matched != ~0ULL));
    if ((ok != 0) && bytes_coded && ((matched + ENTRY_FORM_HEAD_BYTES) < least))
    {
        ok = entry_form_put((ahead != EMBED_NULL) ? ahead->code : code, matched, KREP_FORM_BYTES, cells, stream, error);
        least = matched;
    }
    platform_cell_released(code, platform_place_g_program_owner);
    // the raw form last: the lanes' bytes as they lie
    if ((ok != 0) && ((forms & ENTRY_FORM_RAW) != 0u) && ((raw + ENTRY_FORM_HEAD_BYTES) < least))
    {
        // Explicit cast reads the lanes as their bytes, low byte first, as this host orders them
        ok = entry_form_put((const unsigned char *)lanes, raw, KREP_FORM_RAW, cells, stream, error);
    }
    entry_phase_timed(ENTRY_PHASE_BYTES, bytes_begun);
    *kept = entry_form_named(stream->basis);
    return ok;
}

int entry_iapx_encode(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                      CompressionCells *cells, EngineStream *stream, unsigned int *floors, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = EMBED_SIZEOF(stream->extent));
    return entry_lattice_encoded(lanes, EMBED_NULL, extent, planes, cells, stream, floors, error);
}

// The keys sorted by a pass for each 16-bit word, the least first, through `spare` and `counts` (65,537 counts). Each
// pass keeps the order of equal words, and so the last pass leaves the keys in order
static void entry_rank_sorted(unsigned long long *keys, unsigned long long *spare, unsigned long long *counts,
                              unsigned long long count, unsigned int planes)
{
    for (unsigned int pass = 0u; pass < planes; pass += 1u)
    {
        const unsigned int shift = 16u * pass;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = counts, .bytes = 65537u * EMBED_SIZEOF(unsigned long long), .val = 0);
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            counts[((keys[at] >> shift) & 0xFFFFULL) + 1ULL] += 1ULL;
        }
        for (unsigned long long word = 0ULL; word < 65536ULL; word += 1ULL)
        {
            counts[word + 1ULL] += counts[word];
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            const unsigned long long word = (keys[at] >> shift) & 0xFFFFULL;
            spare[counts[word]] = keys[at];
            counts[word] += 1ULL;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys, .src = spare,
                   .bytes = (embed_word)count * EMBED_SIZEOF(unsigned long long));
    }
}

// the rank of `key` among the `distinct` sorted keys, which hold it
static unsigned short entry_rank_of(const unsigned long long *keys, unsigned long long distinct, unsigned long long key)
{
    unsigned long long low = 0ULL;
    unsigned long long high = distinct;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (keys[middle] < key)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return (unsigned short)low;
}

// `ranks` then `table` as one stream in `cells`: the table starts at the limb after the ranks' last, whose bits past
// the ranks stay 0. The chunks of the joined stream are KREP_CRYSTAL_CHUNK_BITS each, as every stream's are
static int entry_ranks_joined(const EngineStream *ranks, const EngineStream *table, CompressionCells *cells,
                              EngineStream *stream, EngineError *error)
{
    const unsigned long long rank_limbs = (ranks->bits + 31ULL) / 32ULL;
    const unsigned long long table_limbs = (table->bits + 31ULL) / 32ULL;
    const unsigned long long bits = (32ULL * rank_limbs) + table->bits;
    const unsigned long long chunks = (bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS;
    compression_cells_release(cells);
    // The cells last past this call until compression_cells_release, as the coder's own do: the persistent tier
    cells->offsets =
        (unsigned long long *)platform_cell_cleared((embed_word)(chunks + 1ULL), EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    cells->stream =
        (unsigned int *)platform_cell_cleared((embed_word)(rank_limbs + table_limbs + 1ULL), EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    cells->offsets_room = (cells->offsets != EMBED_NULL) ? (chunks + 1ULL) : 0ULL;
    cells->stream_room = (cells->stream != EMBED_NULL) ? (rank_limbs + table_limbs + 1ULL) : 0ULL;
    if (ENGINE_CHECK((cells->offsets != EMBED_NULL) && (cells->stream != EMBED_NULL), cells, error,
                     ENGINE_ERROR_RESOURCE) == 0)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cells->stream, .src = ranks->stream,
               .bytes = (embed_word)rank_limbs * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &cells->stream[rank_limbs], .src = table->stream,
               .bytes = (embed_word)table_limbs * EMBED_SIZEOF(unsigned int));
    for (unsigned long long chunk = 0ULL; chunk < chunks; chunk += 1ULL)
    {
        cells->offsets[chunk] = chunk * KREP_CRYSTAL_CHUNK_BITS;
    }
    stream->bits = bits;
    stream->chunks = chunks;
    stream->rank_bits = ranks->bits;
    stream->offsets = cells->offsets;
    stream->stream = cells->stream;
    return 1;
}

int entry_ranks_keyed(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long element,
                      EntryRankKeys *keys, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(*keys), .val = 0);
    const unsigned int planes = entry_parent_planes(element);
    const unsigned long long count = entry_lanes(extent) / planes;
    const unsigned long long sign = 1ULL << ((16u * planes) - 1u);
    const int floats = (KREP_PARENT_ELEMENT_TYPE(element) == ENGINE_ELEMENT_FLOAT);
    if (ENGINE_CHECK((planes >= 2u) && (count != 0ULL) && ((extent[0] % planes) == 0ULL), extent, error,
                     ENGINE_ERROR_REQUEST) == 0)
    {
        return 0;
    }
    const unsigned long long ranks_begun = platform_clock_ns();
    // The keys last until entry_ranks_released, within the caller's call: the temporary tier. The spare and the counts
    // lie above them and go back first
    unsigned long long *const sorted = (unsigned long long *)platform_cell_taken(
        (embed_word)count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const spare = (unsigned long long *)platform_cell_taken(
        (embed_word)count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const counts = (unsigned long long *)platform_cell_taken(
        65537u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ok = ENGINE_CHECK((sorted != EMBED_NULL) && (spare != EMBED_NULL) && (counts != EMBED_NULL), &sorted,
                                error, ENGINE_ERROR_RESOURCE);
    unsigned long long distinct = 0ULL;
    if (ok)
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            sorted[at] = entry_rank_key(entry_rank_lanes_key(lanes, at, count, planes), sign, floats);
        }
        entry_rank_sorted(sorted, spare, counts, count, planes);
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            if ((at == 0ULL) || (sorted[at] != sorted[distinct - 1ULL]))
            {
                sorted[distinct] = sorted[at];
                distinct += 1ULL;
            }
        }
    }
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(spare, platform_place_g_program_owner);
    keys->count = distinct;
    // an element of more values than 16-bit ranks hold keeps no keys, as no stream of ranks codes it
    if ((ok == 0) || (distinct > KREP_RANKS_MOST))
    {
        platform_cell_released(sorted, platform_place_g_program_owner);
    }
    else
    {
        keys->keys = sorted;
    }
    entry_phase_timed(ENTRY_PHASE_RANKS, ranks_begun);
    return ok;
}

void entry_ranks_released(EntryRankKeys *keys)
{
    platform_cell_released(keys->keys, platform_place_g_program_owner);
    keys->keys = EMBED_NULL;
    keys->count = 0ULL;
}

unsigned long long entry_ranks_lanes(const unsigned long long extent[4], unsigned long long element,
                                     unsigned long long distinct)
{
    const unsigned int planes = entry_parent_planes(element);
    const unsigned long long side = entry_rank_side(distinct);
    return (entry_lanes(extent) / planes) + (planes * side * side);
}

int entry_ranks_encode(const unsigned short *lanes, const unsigned long long extent[4], unsigned long long element,
                       const EntryRankKeys *keys, CompressionCells *cells, EngineStream *stream, unsigned int *floors,
                       EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = EMBED_SIZEOF(stream->extent));
    const unsigned int planes = entry_parent_planes(element);
    const unsigned long long count = entry_lanes(extent) / planes;
    const unsigned long long sign = 1ULL << ((16u * planes) - 1u);
    const int floats = (KREP_PARENT_ELEMENT_TYPE(element) == ENGINE_ELEMENT_FLOAT);
    const unsigned long long distinct = keys->count;
    if (ENGINE_CHECK((planes >= 2u) && (count != 0ULL) && ((extent[0] % planes) == 0ULL) &&
                         (keys->keys != EMBED_NULL) && (distinct != 0ULL) && (distinct <= KREP_RANKS_MOST),
                     keys, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return 0;
    }
    const unsigned long long ranks_begun = platform_clock_ns();
    // the ranks and then the table's words go back before the call returns: the temporary tier
    unsigned short *const ranks = (unsigned short *)platform_cell_taken(
        (embed_word)count * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(ranks != EMBED_NULL, &ranks, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        ranks[at] = entry_rank_of(keys->keys, distinct,
                                  entry_rank_key(entry_rank_lanes_key(lanes, at, count, planes), sign, floats));
    }
    const unsigned long long rank_extent[4] = {extent[0] / planes, extent[1], extent[2], extent[3]};
    CompressionCells rank_cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rank_cells, .bytes = EMBED_SIZEOF(rank_cells), .val = 0);
    EngineStream rank_stream;
    entry_phase_timed(ENTRY_PHASE_RANKS, ranks_begun);
    ok = ok && entry_iapx_encode(ranks, rank_extent, 1u, &rank_cells, &rank_stream, floors, error);
    // The table's steps: the first key, then each key less the one before. The steps of a sensor's levels repeat,
    // and code smaller than the keys (the ledger)
    const unsigned long long table_begun = platform_clock_ns();
    const unsigned long long side = entry_rank_side(distinct);
    const unsigned long long square = side * side;
    unsigned short *const words =
        (unsigned short *)platform_cell_cleared((embed_word)(planes * square), EMBED_SIZEOF(unsigned short),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && ENGINE_CHECK(words != EMBED_NULL, &words, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long at = 0ULL; ok && (at < distinct); at += 1ULL)
    {
        const unsigned long long step = (at == 0ULL) ? keys->keys[0] : (keys->keys[at] - keys->keys[at - 1ULL]);
        for (unsigned int plane = 0u; plane < planes; plane += 1u)
        {
            words[(plane * square) + at] = (unsigned short)((step >> (16u * (planes - 1u - plane))) & 0xFFFFULL);
        }
    }
    const unsigned long long table_extent[4] = {planes, 1ULL, side, side};
    CompressionCells table_cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &table_cells, .bytes = EMBED_SIZEOF(table_cells), .val = 0);
    EngineStream table_stream;
    unsigned int table_floors = 0u;
    entry_phase_timed(ENTRY_PHASE_RANKS, table_begun);
    ok = ok && entry_iapx_encode(words, table_extent, planes, &table_cells, &table_stream, &table_floors, error) &&
         entry_ranks_joined(&rank_stream, &table_stream, cells, stream, error);
    stream->ranks = ok ? distinct : 0ULL;
    compression_cells_release(&table_cells);
    compression_cells_release(&rank_cells);
    platform_cell_released(words, platform_place_g_program_owner);
    platform_cell_released(ranks, platform_place_g_program_owner);
    return ok;
}

long engine_lattice_bits(const int *values, const unsigned long long extent[4], unsigned long long *bits,
                         EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    const unsigned long long lanes = (extent != EMBED_NULL) ? entry_lanes(extent) : 0ULL;
    unsigned int floors = 0u;
    // The call keeps the bits alone, and so its cells go back before it returns
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = EMBED_SIZEOF(stream), .val = 0);
    const int ok = ENGINE_CHECK((values != EMBED_NULL) && (bits != EMBED_NULL) && (lanes != 0ULL), &values, error,
                                ENGINE_ERROR_REQUEST) &&
                   entry_lattice_encoded(EMBED_NULL, values, extent, 1u, &cells, &stream, &floors, error);
    compression_cells_release(&cells);
    if (ok != 0)
    {
        *bits = stream.bits;
    }
    if (ok == 0)
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    return 0L;
}
