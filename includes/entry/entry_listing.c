// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_listing.c: the listing, geff arrays, lanes and the iapx codec
#include "../codecs/kcr/compression.h"
#include "../codecs/tower/tower_device.h"
#include "../error_frame/error_note.h"
#include "../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "entry_crystal.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int engine_listing_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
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
        VerbaLinea buffer_line = mmgr_line_over(stem, sizeof(stem));
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    int has_sample = 0;
    if (listing->samples_of_set != 0)
    {
        char character[ENTRY_PATH_CAPACITY];
        has_sample = engine_sample_path(character, sizeof(character), listing->directory, name, ENTRY_CRYSTAL_SUFFIX) &&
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
    if (listing->listed == NULL)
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
    const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    // the name goes back to the caller with its list, and the caller gives it back. No call holds that life: the
    // persistent tier
    char *const copy = (char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (copy == NULL)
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
    *names = NULL;
    // the count pass: a folder that the system does not open lists no names
    EntryListing listing = {directory, samples_of_set, NULL, 0ULL, 0ULL, 0};
    (void)platform_folder_listed(directory, entry_listing_named, &listing);
    const unsigned long long room = listing.count;
    // The list goes back to the caller, which gives it back. No call holds that life: the persistent tier. The names
    // end in NULL, which the list holds past its count
    char **const listed = (char **)platform_cell_cleared(room + 1ULL, sizeof(char *), platform_place_g_program_owner,
                                                         PLATFORM_TIER_PERSISTENT);
    if (listed == NULL)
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
        void *const sort_room = platform_cell_taken(count * (unsigned long long)(sizeof(char *)),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = listed, .bytes = sizeof(char *), .scratch = sort_room,
                         .count = (size_t)count, .order = entry_order_names);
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
    *bytes = NULL;
    if ((entry_joined(path, sizeof(path), root, leaf) == 0) ||
        (entry_zarr_describe(path, NULL, &layout, array_root, sizeof(array_root)) == 0) ||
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
    unsigned char *const out =
        (unsigned char *)platform_cell_taken((size_t)(elements * 8ULL) + 8u, platform_place_g_program_owner,
                                             PLATFORM_TIER_TEMPORARY);
    ZarrReadRequest read;
    read.root = array_root;
    read.layout = &layout;
    read.tools = entry_ingest_tools();
    read.first = 0ULL;
    read.end = layout.extent.sizes[0];
    read.out = out;
    read.out_capacity = elements * 8ULL;
    read.low = NULL;
    read.high = NULL;
    if ((out == NULL) || ((elements != 0ULL) && (zarr_read(&read) != (long long)(elements * 8ULL))))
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = geff, .bytes = sizeof(*geff), .val = 0);
}

long engine_geff_read(const char *path, EngineGeff *geff)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = geff, .bytes = sizeof(*geff), .val = 0);
    static const char *const PLACES[4] = {"nodes/props/t/values", "nodes/props/z/values", "nodes/props/y/values",
                                          "nodes/props/x/values"};
    unsigned long long rows = 0ULL;
    unsigned char *ids = NULL;
    unsigned char *edges = NULL;
    unsigned char *places[4] = {NULL, NULL, NULL, NULL};
    int ok = (entry_geff_array(path, "nodes/ids", 1ULL, &geff->nodes, &ids) >= 0LL);
    for (unsigned int axis = 0u; ok && (axis < 4u); axis += 1u)
    {
        ok = (entry_geff_array(path, PLACES[axis], 1ULL, &rows, &places[axis]) >= 0LL) && (rows == geff->nodes);
    }
    ok = ok && (entry_geff_array(path, "edges/ids", 2ULL, &geff->edges, &edges) >= 0LL);
    // the caller gives the graph back with engine_geff_release before its call returns: cells of the temporary tier
    geff->node_identity =
        ok ? (unsigned long long *)platform_cell_taken((size_t)(geff->nodes + 1ULL) * sizeof(unsigned long long),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : NULL;
    geff->node_place = ok ? (long long *)platform_cell_taken((size_t)(geff->nodes + 1ULL) * 4u * sizeof(long long),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                          : NULL;
    ok = ok && (geff->node_identity != NULL) && (geff->node_place != NULL);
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
        edges = NULL;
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
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    char path[ENTRY_PATH_CAPACITY];
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = sizeof(stream), .val = 0);
    if ((ENGINE_CHECK(engine_sample_path(path, sizeof(path), set, sample, ENTRY_CRYSTAL_SUFFIX) != 0, sample, error,
                      ENGINE_ERROR_REQUEST) == 0) ||
        (krep_crystal_head(path, &stream, NULL, error) == 0))
    {
        engine_error_frame(error);
        engine_error_latch(error);
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent, .src = stream.extent, .bytes = sizeof(stream.extent));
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
    return (int *)platform_cell_taken((size_t)tower_host_scratch_ints(extent) * sizeof(int),
                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

// The decoded `coefficients` of the stream lowered on the device, or on the host where there is none. The rebuilt
// samples go in `rebuilt`, a room of the lanes of the extent. The count of the samples that differ from `lanes` goes in
// `*mismatches`, 0 where `lanes` is NULL. The lower on the host changes the coefficients. 1, or 0 with the error set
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
    int ok = ENGINE_CHECK(planed, stream, error, ENGINE_ERROR_REQUEST);
    if ((ok != 0) && (entry_on_device() != 0))
    {
        unsigned long long differ = 0ULL;
        for (unsigned int at = 0u; (ok != 0) && (at < planes); at += 1u)
        {
            const unsigned long long from = at * plane_lanes;
            unsigned long long plane_differ = 0ULL;
            TowerLowerJobRequest lower;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = sizeof(lower), .val = 0);
            lower.coefficients = coefficients + from;
            lower.lanes = (lanes != NULL) ? (lanes + from) : NULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = plane, .bytes = sizeof(lower.extent));
            lower.mismatches = (mismatches != NULL) ? &plane_differ : NULL;
            lower.rebuilt = rebuilt + from;
            lower.error = error;
            ok = tower_lower_job(&lower) == 0L;
            differ += plane_differ;
        }
        if ((ok != 0) && (mismatches != NULL))
        {
            *mismatches = differ;
        }
    }
    else if (ok != 0)
    {
        int *const scratch = entry_tower_scratch(plane);
        ok = ENGINE_CHECK(scratch != NULL, &scratch, error, ENGINE_ERROR_RESOURCE);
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
            differ += ((lanes != NULL) && (lanes[at] != rebuilt[at])) ? 1ULL : 0ULL;
        }
        ok = ok && ENGINE_CHECK(outside == 0ULL, &outside, error, ENGINE_ERROR_REQUEST);
        if ((ok != 0) && (mismatches != NULL))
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = sizeof(code), .val = 0);
    code.stream = stream->stream;
    code.bits = stream->bits;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = stream->extent, .bytes = sizeof(code.extent));
    code.coefficients = coefficients;
    code.error = error;
    // each plane of the parent's element is a tower of its own (compression.h)
    code.planes = entry_parent_planes(stream->parent.element);
    code.floors = entry_compression_floors();
    return code;
}

// a temporary cell of the coefficients of the stream's extent, NULL where the extent holds no lane
static int *entry_coefficients_taken(const EngineStream *stream)
{
    const unsigned long long count = entry_lanes(stream->extent);
    return (count != 0ULL) ? (int *)platform_cell_taken((size_t)count * sizeof(int), platform_place_g_program_owner,
                                                        PLATFORM_TIER_TEMPORARY)
                           : NULL;
}

// The crystal's stream decoded on the host, then lowered on the device, or on the host where there is none. The
// rebuilt samples go in `rebuilt`, a room of the lanes of the extent. The count of the samples that differ from
// `lanes` goes in `*mismatches`, 0 where `lanes` is NULL. 1, or 0 with the error set
int entry_iapx_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                      unsigned long long *mismatches, EngineError *error)
{
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(coefficients != NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
             (compression_context_decode(&code) == 0L);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    ok = ok && entry_lattice_lowered(stream, coefficients, lanes, rebuilt, mismatches, error);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

int entry_iapx_decode_begun(const EngineStream *stream, CompressionPending *pending, EngineError *error)
{
    pending->state = NULL;
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    if (slots == NULL)
    {
        return 1;
    }
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    // an answer of 1 leaves the pending code empty, and the end then decodes the stream at once
    const int ok = ENGINE_CHECK(coefficients != NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
                   (compression_context_decode_begun(&code, slots, pending) != COMPRESSION_ERROR);
    entry_phase_timed(ENTRY_PHASE_DECODE, decode_begun);
    platform_cell_released(coefficients, platform_place_g_program_owner);
    return ok;
}

int entry_iapx_decode_ended(const EngineStream *stream, CompressionPending *pending, const unsigned short *lanes,
                            unsigned short *rebuilt, unsigned long long *mismatches, EngineError *error)
{
    int *const coefficients = entry_coefficients_taken(stream);
    const CompressionContextDecodeRequest code = entry_decode_request(stream, coefficients, error);
    const unsigned long long decode_begun = platform_clock_ns();
    int ok = ENGINE_CHECK(coefficients != NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
             (((pending->state != NULL) ? compression_context_decode_ended(&code, pending)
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
    int ok = ENGINE_CHECK(coefficients != NULL, &coefficients, error, ENGINE_ERROR_RESOURCE) &&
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
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = sizeof(lift), .val = 0);
            lift.lanes = (lanes != NULL) ? (lanes + from) : NULL;
            lift.values = (values != NULL) ? (values + from) : NULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = plane, .bytes = sizeof(lift.extent));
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
            coefficients[at] = (values != NULL) ? values[at] : (int)lanes[at];
        }
        int *const scratch = entry_tower_scratch(plane);
        ok = ENGINE_CHECK(scratch != NULL, &scratch, error, ENGINE_ERROR_RESOURCE);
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

// the encode's request of `coefficients` of `extent`, its stream into `stream` and `cells`, with the job of the
// device's floors
static CompressionContextEncodeRequest entry_encode_request(int *coefficients, const unsigned long long extent[4],
                                                            unsigned int planes, CompressionCells *cells,
                                                            EngineStream *stream, EngineError *error)
{
    CompressionContextEncodeRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = sizeof(code), .val = 0);
    code.coefficients = coefficients;
    code.planes = planes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = extent, .bytes = sizeof(code.extent));
    code.chunks = &stream->chunks;
    code.bits = &stream->bits;
    code.offsets = &stream->offsets;
    code.stream = &stream->stream;
    code.error = error;
    code.cells = cells;
    code.floors = entry_compression_floors();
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
                                  ? (int *)platform_cell_taken((size_t)count * sizeof(int),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                  : NULL;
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
    return entry_lattice_lifted(lanes, NULL, extent, planes, coefficients, floors, error);
}

int entry_iapx_code_begun(int *coefficients, const unsigned long long extent[4], unsigned int planes,
                          CompressionCells *cells, EngineStream *stream, CompressionPending *pending,
                          EngineError *error)
{
    pending->state = NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = sizeof(stream->extent));
    const CompressionContextEncodeRequest code =
        entry_encode_request(coefficients, extent, planes, cells, stream, error);
    const CompressionFloorsSlots *const slots = entry_compression_slots();
    const unsigned long long code_begun = platform_clock_ns();
    // a code that cannot wait in slots codes at once
    const long answer = (slots != NULL) ? compression_context_encode_begun(&code, slots, pending) : 1L;
    const int ok = (answer == 0L) || ((answer == 1L) && (compression_context_encode(&code) == 0L));
    entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
    return ok;
}

int entry_iapx_code_ended(const unsigned long long extent[4], unsigned int planes, CompressionCells *cells,
                          EngineStream *stream, CompressionPending *pending, EngineError *error)
{
    if (pending->state == NULL)
    {
        return 1;
    }
    const CompressionContextEncodeRequest code = entry_encode_request(NULL, extent, planes, cells, stream, error);
    const unsigned long long code_begun = platform_clock_ns();
    const int ok = compression_context_encode_ended(&code, pending) == 0L;
    compression_pending_released(pending);
    entry_phase_timed(ENTRY_PHASE_CODE, code_begun);
    return ok;
}

int entry_iapx_encode(const unsigned short *lanes, const unsigned long long extent[4], unsigned int planes,
                      CompressionCells *cells, EngineStream *stream, unsigned int *floors, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = sizeof(stream->extent));
    return entry_lattice_encoded(lanes, NULL, extent, planes, cells, stream, floors, error);
}

long engine_lattice_bits(const int *values, const unsigned long long extent[4], unsigned long long *bits,
                                    EngineError *error)
{
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    const unsigned long long lanes = (extent != NULL) ? entry_lanes(extent) : 0ULL;
    unsigned int floors = 0u;
    // The call keeps the bits alone, and so its cells go back before it returns
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = sizeof(cells), .val = 0);
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = sizeof(stream), .val = 0);
    const int ok =
        ENGINE_CHECK((values != NULL) && (bits != NULL) && (lanes != 0ULL), &values, error, ENGINE_ERROR_REQUEST) &&
        entry_lattice_encoded(NULL, values, extent, 1u, &cells, &stream, &floors, error);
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
