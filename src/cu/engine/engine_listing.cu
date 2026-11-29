// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_listing.cu: the listing, geff arrays, lanes and the iapx codec
#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "analysis/compression/compression_job.h"
#include "analysis/tower/tower_job.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "engine_internal.h"
#include "engine_note.h"
#include "memoria_operor/memoria_operor.h"

// the threads of each block of a job of the codec
#define ENTRY_JOB_THREADS 256u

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

// what one listing gathers: the folder, whether it lists the samples of a set, and the names found
typedef struct
{
    const char *directory;
    int samples_of_set;
    PlatformArray *found;
} EntryListing;

// one entry of the folder, which the platform heard: its stem kept where it names a sample
static void entry_listing_named(void *context, const char *name, int folder)
{
    (void)folder;
    // Explicit cast takes the context that entry_listing gave as the listing that it holds
    const EntryListing *const listing = (const EntryListing *)context;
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
    if (has_sample != 0)
    {
        const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
        char *const copy = (char *)platform_cell_taken(size, platform_place_g_program_owner, 0);
        if (copy != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = stem, .bytes = size);
        }
        if ((copy != NULL) && (platform_array_appended(listing->found, &copy) == 0))
        {
            platform_cell_released(copy, platform_place_g_program_owner);
        }
    }
}

static unsigned int entry_listing(const char *directory, char ***names, int samples_of_set)
{
    PlatformArray found;
    platform_array_begun(&found, sizeof(char *), platform_place_g_program_owner, 0);
    EntryListing listing = {directory, samples_of_set, &found};
    // a folder that the system does not open lists no names
    (void)platform_folder_listed(directory, entry_listing_named, &listing);
    // the names end in NULL, which the array holds past its count
    const unsigned long long count = found.count;
    const char *const end = NULL;
    if (platform_array_appended(&found, &end) == 0)
    {
        for (unsigned long long found_at = 0ULL; found_at < count; found_at += 1ULL)
        {
            platform_cell_released(*(char **)platform_array_at(&found, found_at), platform_place_g_program_owner);
        }
        platform_array_ended(&found);
        *names = NULL;
        return 0u;
    }
    char **const listed = (char **)found.cell;
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken(count * (unsigned long long)(sizeof(char *)), platform_place_g_program_owner, 1);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = listed, .bytes = sizeof(char *), .scratch = sort_room,
                         .count = (size_t)count, .order = entry_order_names);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    *names = listed;
    // a listing holds fewer names than an unsigned int counts
    return (unsigned int)count;
}

extern "C" unsigned int engine_source_samples(const char *source, char ***names)
{
    // a parquet file's samples are its members, named and ordered as parquet_members gives them
    const unsigned int members = entry_is_file(source) ? parquet_members(entry_ingest_tools(), source, names) : 0u;
    return (members != 0u) ? members : entry_listing(source, names, 0);
}

extern "C" unsigned int engine_set_samples(const char *set, char ***names)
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
        (unsigned char *)platform_cell_taken((size_t)(elements * 8ULL) + 8u, platform_place_g_program_owner, 0);
    ZarrReadRequest read;
    read.root = array_root;
    read.layout = &layout;
    read.tools = entry_ingest_tools();
    read.first = 0ULL;
    read.end = layout.extent.sizes[0];
    read.out = out;
    read.out_capacity = elements * 8ULL;
    if ((out == NULL) || ((elements != 0ULL) && (zarr_read(&read) != (long long)(elements * 8ULL))))
    {
        platform_cell_released(out, platform_place_g_program_owner);
        return -1LL;
    }
    *bytes = out;
    return (long long)elements;
}

extern "C" void engine_geff_release(EngineGeff *geff)
{
    platform_cell_released(geff->node_identity, platform_place_g_program_owner);
    platform_cell_released(geff->node_place, platform_place_g_program_owner);
    platform_cell_released(geff->edge_ends, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = geff, .bytes = sizeof(*geff), .val = 0);
}

extern "C" long engine_geff_read(const char *path, EngineGeff *geff)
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
    geff->node_identity =
        ok ? (unsigned long long *)platform_cell_taken((size_t)(geff->nodes + 1ULL) * sizeof(unsigned long long),
                                                       platform_place_g_program_owner, 0)
           : NULL;
    geff->node_place = ok ? (long long *)platform_cell_taken((size_t)(geff->nodes + 1ULL) * 4u * sizeof(long long),
                                                             platform_place_g_program_owner, 0)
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

extern "C" long engine_iapx_head(const char *set, const char *sample, unsigned long long extent[4], EngineError *error)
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

// The decode, then the lower of the crystal that the decode writes. The lower reads the crystal after the sync at the
// end of the decode
PLATFORM_DEVICE_JOB_KERNEL(ENTRY_JOB_THREADS, entry_iapx_decode_job_kernel, const void *decode, const void *lower)
#if defined(__CUDACC__)
{
    const PlatformDeviceGrid grid = platform_device_this_grid();
    (void)compression_decode_staged(decode, grid);
    (void)tower_lower_staged(lower, grid);
}
#endif

int entry_iapx_decode(const EngineStream *stream, const unsigned short *lanes, unsigned short *rebuilt,
                      unsigned long long *mismatches, EngineError *error)
{
    TowerLowerJobRequest lower;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = sizeof(lower), .val = 0);
    lower.lanes = lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = stream->extent, .bytes = sizeof(lower.extent));
    lower.mismatches = mismatches;
    lower.rebuilt = rebuilt;
    lower.error = error;
    CompressionDecodeJobRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = sizeof(code), .val = 0);
    code.offsets = stream->offsets;
    code.chunks = stream->chunks;
    code.stream = stream->stream;
    code.bits = stream->bits;
    code.count = entry_lanes(stream->extent);
    code.error = error;
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, platform_place_g_engine_owner);
    TowerStage lower_stage;
    CompressionStage code_stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower_stage, .bytes = sizeof(lower_stage), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code_stage, .bytes = sizeof(code_stage), .val = 0);
    // the decode writes the values into the room of the crystal of the lower
    int ok = tower_lower_stage_crossed(&lower, &cells, &lower_stage) &&
             compression_decode_stage_crossed(&code, lower_stage.coefficients, &cells, &code_stage);
    const void *decode_job = code_stage.job;
    const void *lower_job = lower_stage.job;
    // Explicit casts give the addresses of the records of the stages as the arguments of the kernel
    void *args[2] = {(void *)&decode_job, (void *)&lower_job};
    ok = ok &&
         ENGINE_CHECK(platform_device_job_ran(ENTRY_JOB_THREADS,
                                              [&](unsigned int blocks) {
                                                  PLATFORM_DEVICE_LAUNCH(entry_iapx_decode_job_kernel, blocks,
                                                                         ENTRY_JOB_THREADS, 0u, decode_job, lower_job);
                                              }),
                      stream, error, ENGINE_ERROR_RESOURCE) &&
         compression_decode_stage_agreed(&code, &code_stage) && tower_lower_stage_agreed(&lower, &lower_stage);
    tessera_job_cells_given(&cells);
    return ok;
}

// The lift, then the encode of the coefficients that the lift writes. The encode runs where the lift leaves no flag
PLATFORM_DEVICE_JOB_KERNEL(ENTRY_JOB_THREADS, entry_iapx_encode_job_kernel, const void *lift, const void *encode)
#if defined(__CUDACC__)
{
    const PlatformDeviceGrid grid = platform_device_this_grid();
    if (tower_lift_staged(lift, grid) != 0)
    {
        (void)compression_encode_staged(encode, grid);
    }
}
#endif

// The lattice `lanes` or `values` on the host lifted and encoded in one job, the code of the stream in `stream`. 1, or
// 0 with the error set
static int entry_lattice_encoded(const unsigned short *lanes, const int *values, const unsigned long long extent[4],
                                 EngineStream *stream, unsigned int *floors, EngineError *error)
{
    TowerLiftJobRequest lift;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = sizeof(lift), .val = 0);
    lift.lanes = lanes;
    lift.values = values;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = extent, .bytes = sizeof(lift.extent));
    lift.floors = floors;
    lift.error = error;
    CompressionEncodeJobRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = sizeof(code), .val = 0);
    code.count = entry_lanes(extent);
    code.chunks = &stream->chunks;
    code.bits = &stream->bits;
    code.offsets = &stream->offsets;
    code.stream = &stream->stream;
    code.error = error;
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, platform_place_g_engine_owner);
    TowerStage lift_stage;
    CompressionStage code_stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift_stage, .bytes = sizeof(lift_stage), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code_stage, .bytes = sizeof(code_stage), .val = 0);
    // the encode reads the coefficients in the cell that the lift writes
    int ok = tower_lift_stage_crossed(&lift, &cells, &lift_stage) &&
             compression_encode_stage_crossed(&code, lift_stage.coefficients, &cells, &code_stage);
    const void *lift_job = lift_stage.job;
    const void *encode_job = code_stage.job;
    // Explicit casts give the addresses of the records of the stages as the arguments of the kernel
    ok = ok &&
         ENGINE_CHECK(platform_device_job_ran(ENTRY_JOB_THREADS,
                                              [&](unsigned int blocks) {
                                                  PLATFORM_DEVICE_LAUNCH(entry_iapx_encode_job_kernel, blocks,
                                                                         ENTRY_JOB_THREADS, 0u, lift_job, encode_job);
                                              }),
                      stream, error, ENGINE_ERROR_RESOURCE) &&
         tower_lift_stage_agreed(&lift, &lift_stage) && compression_encode_stage_agreed(&code, &code_stage, &cells);
    tessera_job_cells_given(&cells);
    return ok;
}

int entry_iapx_encode(const unsigned short *lanes, const unsigned long long extent[4], EngineStream *stream,
                      unsigned int *floors, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = extent, .bytes = sizeof(stream->extent));
    return entry_lattice_encoded(lanes, NULL, extent, stream, floors, error);
}

extern "C" long engine_lattice_bits(const int *values, const unsigned long long extent[4], unsigned long long *bits,
                                    EngineError *error)
{
    if (error == NULL)
    {
        return ENGINE_ERROR;
    }
    const unsigned long long lanes = (extent != NULL) ? entry_lanes(extent) : 0ULL;
    unsigned int floors = 0u;
    // The offsets and the stream are the cells of compression, which it keeps for its next call. The call keeps the
    // bits alone
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = sizeof(stream), .val = 0);
    const int ok =
        ENGINE_CHECK((values != NULL) && (bits != NULL) && (lanes != 0ULL), &values, error, ENGINE_ERROR_REQUEST) &&
        entry_lattice_encoded(NULL, values, extent, &stream, &floors, error);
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
