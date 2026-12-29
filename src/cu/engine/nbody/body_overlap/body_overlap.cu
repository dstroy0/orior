// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "compute/tessera/tessera_job.h"
#include "platform/platform.h"
#include "../../runtime/radix_keys/radix_keys.h"
#include "body_overlap.h"
#include "memoria_operor/memoria_operor.h"

#include "platform/platform_device.h"
#define BODY_OVERLAP_BLOCK 256u

#define BODY_OVERLAP_CHUNK 256u

static_assert(EMBED_SIZEOF(unsigned int) == 4u, "body_overlap: unsigned int must be 32 bits, a peak index");
static_assert(EMBED_SIZEOF(unsigned long long) == 8u, "body_overlap: unsigned long long must be 64 bits, a pair");

#define OVERLAP_CHECK(condition_, evacaddr_, error_, type_)                                                            \
    engine_error_check((condition_), (type_), ENGINE_MODULE_BODY_OVERLAP, (unsigned int)__LINE__,                      \
                       (const void *)(evacaddr_), (error_))

struct OverlapView
{
    unsigned int axes;
    unsigned int extents[BODY_OVERLAP_AXES];
    int lag[BODY_OVERLAP_AXES];
    const unsigned int *lag_peaks;
    const int *lag_steps;
    unsigned int lag_count;
};

#if defined(__CUDACC__)
__device__ static const int *device_overlap_lag_of(const OverlapView *view, unsigned int label)
{
    unsigned int low = 0u;
    unsigned int high = view->lag_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        low = (view->lag_peaks[middle] < label) ? (middle + 1u) : low;
        high = (view->lag_peaks[middle] < label) ? high : middle;
    }
    const int found = (low < view->lag_count) && (view->lag_peaks[low] == label);
    return (found != 0) ? &view->lag_steps[(unsigned long long)low * view->axes] : view->lag;
}

__device__ static long long device_overlap_moved(const OverlapView *view, unsigned int position, unsigned int label)
{
    const int *const lag = device_overlap_lag_of(view, label);
    unsigned int rest = position;
    long long moved = 0LL;
    long long stride = 1LL;
    for (unsigned int axis = view->axes; axis > 0u; axis -= 1u)
    {
        const long long extent = (long long)view->extents[axis - 1u];
        const long long coordinate = (long long)(rest % view->extents[axis - 1u]) + (long long)lag[axis - 1u];
        rest /= view->extents[axis - 1u];
        if ((coordinate < 0LL) || (coordinate >= extent))
        {
            return -1LL;
        }
        moved += coordinate * stride;
        stride *= extent;
    }
    return moved;
}
#endif

PLATFORM_DEVICE_KERNEL(overlap_kernel, const unsigned long long *positive_before,
                       const unsigned long long *positive_after, const unsigned int *labels_before,
                       const unsigned int *labels_after, OverlapView view, unsigned int voxels, unsigned int chunks,
                       const unsigned int *offsets, unsigned int *chunk_counts, unsigned long long *pairs,
                       unsigned int *lengths)
#if defined(__CUDACC__)
{
    const unsigned int chunk = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (chunk >= chunks)
    {
        return;
    }
    const unsigned int first = chunk * BODY_OVERLAP_CHUNK;
    const unsigned int end = ((voxels - first) < BODY_OVERLAP_CHUNK) ? voxels : (first + BODY_OVERLAP_CHUNK);
    unsigned int written = (offsets != EMBED_NULL) ? offsets[chunk] : 0u;
    unsigned int runs = 0u;
    unsigned long long run_pair = 0ULL;
    unsigned int run_length = 0u;
    for (unsigned int voxel = first; voxel < end; voxel += 1u)
    {
        if ((positive_before[voxel / 64u] & (1ULL << (voxel % 64u))) == 0ULL)
        {
            continue;
        }
        const long long moved = device_overlap_moved(&view, voxel, labels_before[voxel]);
        if (moved < 0LL)
        {
            continue;
        }
        const unsigned int there = (unsigned int)moved;
        if ((positive_after[there / 64u] & (1ULL << (there % 64u))) == 0ULL)
        {
            continue;
        }
        const unsigned long long pair =
            ((unsigned long long)labels_before[voxel] << 32u) | (unsigned long long)labels_after[there];
        if ((run_length != 0u) && (pair == run_pair))
        {
            run_length += 1u;
            continue;
        }
        if ((run_length != 0u) && (offsets != EMBED_NULL))
        {
            pairs[written] = run_pair;
            lengths[written] = run_length;
            written += 1u;
        }
        runs += (run_length != 0u) ? 1u : 0u;
        run_pair = pair;
        run_length = 1u;
    }
    if ((run_length != 0u) && (offsets != EMBED_NULL))
    {
        pairs[written] = run_pair;
        lengths[written] = run_length;
    }
    runs += (run_length != 0u) ? 1u : 0u;
    if (offsets == EMBED_NULL)
    {
        chunk_counts[chunk] = runs;
    }
}
#endif

static int overlap_launched(void)
{
    return (platform_device_waited()) ? 1 : 0;
}

// the owner that the cells of the overlap in the pool of the device count to
#define BODY_OVERLAP_PLACE ((unsigned int)platform_place_g_engine_owner)

// a cell's bytes in the device pool, with its header and its owner word
static unsigned long long overlap_cell_bytes(unsigned long long bytes)
{
    return platform_cell_bytes(bytes);
}

extern "C" unsigned long long body_overlap_bytes(unsigned long long voxels, unsigned long long runs,
                                                 unsigned long long lags)
{
    const unsigned long long words = (voxels + 63ULL) / 64ULL;
    const unsigned long long chunks = (voxels + BODY_OVERLAP_CHUNK - 1ULL) / BODY_OVERLAP_CHUNK;
    return (2ULL * overlap_cell_bytes(words * EMBED_SIZEOF(unsigned long long))) +
           (2ULL * overlap_cell_bytes(voxels * EMBED_SIZEOF(unsigned int))) +
           overlap_cell_bytes(lags * EMBED_SIZEOF(unsigned int)) +
           overlap_cell_bytes(lags * BODY_OVERLAP_AXES * EMBED_SIZEOF(int)) +
           (2ULL * overlap_cell_bytes(chunks * EMBED_SIZEOF(unsigned int))) +
           overlap_cell_bytes(runs * EMBED_SIZEOF(unsigned long long)) +
           overlap_cell_bytes(runs * EMBED_SIZEOF(unsigned int));
}

static int overlap_view(const BodyOverlapRequest *args, OverlapView *view)
{
    if (args == EMBED_NULL)
    {
        return 0;
    }
    const int refused =
        ((args->labels_before == EMBED_NULL) || (args->positive_before == EMBED_NULL) ||
         (args->labels_after == EMBED_NULL) || (args->positive_after == EMBED_NULL) || (args->voxels == 0u) ||
         (args->voxels > (0xFFFFFFFFu - BODY_OVERLAP_CHUNK)) || (args->capacity > BODY_OVERLAP_CAPACITY_LIMIT) ||
         ((args->capacity != 0u) &&
          ((args->peaks_before == EMBED_NULL) || (args->peaks_after == EMBED_NULL) || (args->counts == EMBED_NULL))) ||
         (args->axes == 0u) || (args->axes > BODY_OVERLAP_AXES));
    if (!OVERLAP_CHECK(refused == 0, args, args->error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = EMBED_SIZEOF(*view), .val = 0);
    view->axes = args->axes;
    unsigned long long product = 1ULL;
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        view->extents[axis] = args->extents[axis];
        view->lag[axis] = args->lag[axis];
        product *= (unsigned long long)args->extents[axis];
    }
    int devices = 0;
    return OVERLAP_CHECK(product == (unsigned long long)args->voxels, args->extents, args->error,
                         ENGINE_ERROR_REQUEST) &&
           OVERLAP_CHECK(platform_device_counted(&devices) && (devices >= 1), args, args->error, ENGINE_ERROR_RESOURCE);
}

// The lags of the call crossed into two cells of the list `cells`: the peaks, and one lag of `axes` steps a peak. 1,
// or 0 where the list is full or a crossing errors
static int overlap_lags(const BodyOverlapRequest *args, TesseraJobCells *cells, OverlapView *view)
{
    view->lag_peaks = EMBED_NULL;
    view->lag_steps = EMBED_NULL;
    view->lag_count = 0u;
    if (args->lag_count == 0u)
    {
        return 1;
    }
    if (!OVERLAP_CHECK((args->lag_peaks != EMBED_NULL) && (args->lag_steps != EMBED_NULL), args, args->error,
                       ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    void *peaks = EMBED_NULL;
    void *steps = EMBED_NULL;
    const int ok = tessera_job_cells_in(cells, args->lag_peaks,
                                        (unsigned long long)args->lag_count * EMBED_SIZEOF(unsigned int), &peaks) &&
                   tessera_job_cells_in(cells, args->lag_steps,
                                        (unsigned long long)args->lag_count * args->axes * EMBED_SIZEOF(int), &steps);
    // Explicit casts read the cells as the peaks and the steps that they hold
    view->lag_peaks = (const unsigned int *)peaks;
    view->lag_steps = (const int *)steps;
    view->lag_count = (ok != 0) ? args->lag_count : 0u;
    return ok;
}

// The runs of the call. A first sweep counts the runs of each chunk, and the offsets of the chunks come from the
// counts. The call then takes the cells of the runs at their count, and a second sweep writes them. The host sorts them
// and sums the runs of each pair. The cells of the device go in the list `cells`. The cells of the host are on the
// temporary tier, and the call gives them back before it returns, the newest first
static long overlap_results(const BodyOverlapRequest *args, TesseraJobCells *cells, OverlapView view,
                            const unsigned long long *positive_before, const unsigned long long *positive_after,
                            const unsigned int *labels_before, const unsigned int *labels_after)
{
    const unsigned int chunks = (args->voxels + BODY_OVERLAP_CHUNK - 1u) / BODY_OVERLAP_CHUNK;
    const unsigned int blocks = (chunks + BODY_OVERLAP_BLOCK - 1u) / BODY_OVERLAP_BLOCK;
    const unsigned long long chunk_bytes = (unsigned long long)chunks * EMBED_SIZEOF(unsigned int);
    void *counts_cell = EMBED_NULL;
    void *offsets_cell = EMBED_NULL;
    int ok = tessera_job_cells_room(cells, chunk_bytes, &counts_cell) &&
             tessera_job_cells_room(cells, chunk_bytes, &offsets_cell);
    // Explicit casts read the cells as the counts and the offsets of the chunks
    unsigned int *const device_counts = (unsigned int *)counts_cell;
    unsigned int *const device_offsets = (unsigned int *)offsets_cell;
    unsigned int *const offsets =
        (ok != 0)
            ? (unsigned int *)platform_cell_taken(chunk_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    ok = OVERLAP_CHECK(ok && (offsets != EMBED_NULL), args, args->error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(overlap_kernel, blocks, BODY_OVERLAP_BLOCK, 0u, positive_before, positive_after,
                               labels_before, labels_after, view, args->voxels, chunks, EMBED_NULL, device_counts,
                               EMBED_NULL, EMBED_NULL);
        ok = OVERLAP_CHECK(overlap_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    ok = ok && OVERLAP_CHECK(tessera_job_crossed_out(offsets, device_counts, chunk_bytes), args, args->error,
                             ENGINE_ERROR_RESOURCE);

    embed_word total = 0u;
    for (unsigned int chunk = 0u; (ok != 0) && (chunk < chunks); chunk += 1u)
    {
        const unsigned int count = offsets[chunk];
        offsets[chunk] = (unsigned int)total;
        total += (embed_word)count;
    }
    if (args->runs != EMBED_NULL)
    {
        *args->runs = (unsigned long long)total;
    }
    void *pairs_cell = EMBED_NULL;
    void *lengths_cell = EMBED_NULL;
    ok = ok &&
         tessera_job_cells_room(cells, (unsigned long long)total * EMBED_SIZEOF(unsigned long long), &pairs_cell) &&
         tessera_job_cells_room(cells, (unsigned long long)total * EMBED_SIZEOF(unsigned int), &lengths_cell) &&
         tessera_job_crossed_into(device_offsets, offsets, chunk_bytes);
    ok = OVERLAP_CHECK(ok, args, args->error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        // Explicit casts read the cells as the pairs and the lengths of the runs
        PLATFORM_DEVICE_LAUNCH(overlap_kernel, blocks, BODY_OVERLAP_BLOCK, 0u, positive_before, positive_after,
                               labels_before, labels_after, view, args->voxels, chunks, device_offsets, device_counts,
                               (unsigned long long *)pairs_cell, (unsigned int *)lengths_cell);
        ok = OVERLAP_CHECK(overlap_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    // the runs on the host, one run at least so that a call of no runs still takes a cell
    const embed_word room = (total != 0u) ? total : 1u;
    unsigned long long *const pairs =
        (ok != 0) ? (unsigned long long *)platform_cell_taken(room * EMBED_SIZEOF(unsigned long long),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                  : EMBED_NULL;
    unsigned int *const lengths =
        (pairs != EMBED_NULL)
            ? (unsigned int *)platform_cell_taken(room * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    ok = ok && (lengths != EMBED_NULL) &&
         ((total == 0u) ||
          (tessera_job_crossed_out(pairs, pairs_cell, (unsigned long long)total * EMBED_SIZEOF(unsigned long long)) &&
           tessera_job_crossed_out(lengths, lengths_cell, (unsigned long long)total * EMBED_SIZEOF(unsigned int))));

    long answer = BODY_OVERLAP_ERROR;
    ok = OVERLAP_CHECK(ok, args, args->error, ENGINE_ERROR_RESOURCE) &&
         OVERLAP_CHECK(radix_sort_keyed(pairs, lengths, total), args, args->error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        embed_word distinct = 0u;
        for (embed_word run = 0u; run < total; run += 1u)
        {
            if ((run == 0u) || (pairs[run] != pairs[run - 1u]))
            {
                distinct += 1u;
            }
        }
        if (OVERLAP_CHECK(distinct <= (embed_word)BODY_OVERLAP_CAPACITY_LIMIT, args, args->error,
                          ENGINE_ERROR_RESOURCE))
        {
            answer = (long)distinct;
            if (distinct <= (embed_word)args->capacity)
            {
                embed_word written = 0u;
                for (embed_word run = 0u; run < total; run += 1u)
                {
                    if ((run != 0u) && (pairs[run] == pairs[run - 1u]))
                    {
                        args->counts[written - 1u] += lengths[run];
                        continue;
                    }
                    args->peaks_before[written] = (unsigned int)(pairs[run] >> 32u);
                    args->peaks_after[written] = (unsigned int)(pairs[run] & 0xFFFFFFFFULL);
                    args->counts[written] = lengths[run];
                    written += 1u;
                }
            }
        }
    }
    platform_cell_released(lengths, platform_place_g_program_owner);
    platform_cell_released(pairs, platform_place_g_program_owner);
    platform_cell_released(offsets, platform_place_g_program_owner);
    return answer;
}

extern "C" long body_overlap_run(const BodyOverlapRequest *args)
{
    OverlapView view;
    if (overlap_view(args, &view) == 0)
    {
        return BODY_OVERLAP_ERROR;
    }
    const unsigned long long voxels = (unsigned long long)args->voxels;
    const unsigned long long word_bytes = ((voxels + 63ULL) / 64ULL) * EMBED_SIZEOF(unsigned long long);
    const unsigned long long label_bytes = voxels * EMBED_SIZEOF(unsigned int);
    // the sign words and the labels of both frames, the lags and the runs, all in cells of the call
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, BODY_OVERLAP_PLACE);
    void *cell[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const int ok = OVERLAP_CHECK(tessera_job_cells_in(&cells, args->positive_before, word_bytes, &cell[0]) &&
                                     tessera_job_cells_in(&cells, args->positive_after, word_bytes, &cell[1]) &&
                                     tessera_job_cells_in(&cells, args->labels_before, label_bytes, &cell[2]) &&
                                     tessera_job_cells_in(&cells, args->labels_after, label_bytes, &cell[3]) &&
                                     overlap_lags(args, &cells, &view),
                                 args, args->error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read the cells as the sign words and the labels that they hold
    const long answer = (ok != 0) ? overlap_results(args, &cells, view, (const unsigned long long *)cell[0],
                                                    (const unsigned long long *)cell[1], (const unsigned int *)cell[2],
                                                    (const unsigned int *)cell[3])
                                  : BODY_OVERLAP_ERROR;
    tessera_job_cells_given(&cells);
    return answer;
}

extern "C" long body_overlap_run_on_device(const BodyOverlapRequest *args)
{
    OverlapView view;
    if (overlap_view(args, &view) == 0)
    {
        return BODY_OVERLAP_ERROR;
    }
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, BODY_OVERLAP_PLACE);
    const long answer = OVERLAP_CHECK(overlap_lags(args, &cells, &view), args, args->error, ENGINE_ERROR_RESOURCE)
                            ? overlap_results(args, &cells, view, args->positive_before, args->positive_after,
                                              args->labels_before, args->labels_after)
                            : BODY_OVERLAP_ERROR;
    tessera_job_cells_given(&cells);
    return answer;
}
