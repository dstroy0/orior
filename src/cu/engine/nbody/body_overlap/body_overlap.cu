// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/platform/platform.h"
#include "../../runtime/daemon/tessera_job.h"
#include "../../runtime/radix_keys/radix_keys.h"
#include "body_overlap.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../includes/platform/platform_device.h"
#define BODY_OVERLAP_BLOCK 256u

#define BODY_OVERLAP_CHUNK 256u

static_assert(sizeof(unsigned int) == 4u, "body_overlap: unsigned int must be 32 bits, a peak index");
static_assert(sizeof(unsigned long long) == 8u, "body_overlap: unsigned long long must be 64 bits, a pair");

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
    unsigned int written = (offsets != NULL) ? offsets[chunk] : 0u;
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
        if ((run_length != 0u) && (offsets != NULL))
        {
            pairs[written] = run_pair;
            lengths[written] = run_length;
            written += 1u;
        }
        runs += (run_length != 0u) ? 1u : 0u;
        run_pair = pair;
        run_length = 1u;
    }
    if ((run_length != 0u) && (offsets != NULL))
    {
        pairs[written] = run_pair;
        lengths[written] = run_length;
    }
    runs += (run_length != 0u) ? 1u : 0u;
    if (offsets == NULL)
    {
        chunk_counts[chunk] = runs;
    }
}
#endif

static int overlap_launched(void)
{
    return (platform_device_waited()) ? 1 : 0;
}

struct OverlapResident
{
    size_t voxels;
    unsigned int chunks;
    int uploads;
    unsigned long long *before_words;
    unsigned long long *after_words;
    unsigned int *before_labels;
    unsigned int *after_labels;
    unsigned int *counts;
    unsigned int *offsets;
    unsigned int *host_offsets;
    size_t run_capacity;
    unsigned long long *pairs;
    unsigned int *lengths;
    unsigned long long *host_pairs;
    unsigned int *host_lengths;
    size_t lag_capacity;
    unsigned int *lag_peaks;
    int *lag_steps;
};

static OverlapResident s_overlap_resident;

// the owner that the cells of the overlap in the pool of the device count to
#define BODY_OVERLAP_PLACE ((unsigned int)platform_place_g_engine_owner)

// A cell of the device that the overlap holds across its calls, a persistent cell of the pool of the device, every
// byte 0. It goes back through overlap_cell_given or body_overlap_release. 1, or 0 where the pool cannot meet the bytes
static int overlap_cell_taken(void **cell, unsigned long long bytes)
{
    return tessera_job_persistent_taken(bytes, BODY_OVERLAP_PLACE, cell);
}

// the cell given back to the pool of the device and the address set to NULL. The call passes over a NULL cell
static void overlap_cell_given(void **cell)
{
    tessera_job_given(*cell, BODY_OVERLAP_PLACE);
    *cell = NULL;
}

static void release_overlap(OverlapResident *resident)
{
    overlap_cell_given((void **)&resident->lag_steps);
    overlap_cell_given((void **)&resident->lag_peaks);
    overlap_cell_given((void **)&resident->lengths);
    overlap_cell_given((void **)&resident->pairs);
    overlap_cell_given((void **)&resident->offsets);
    overlap_cell_given((void **)&resident->counts);
    overlap_cell_given((void **)&resident->after_labels);
    overlap_cell_given((void **)&resident->before_labels);
    overlap_cell_given((void **)&resident->after_words);
    overlap_cell_given((void **)&resident->before_words);
    platform_cell_released(resident->host_offsets, platform_place_g_program_owner);
    platform_cell_released(resident->host_pairs, platform_place_g_program_owner);
    platform_cell_released(resident->host_lengths, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = sizeof(*resident), .val = 0);
}

extern "C" void body_overlap_release(void)
{
    release_overlap(&s_overlap_resident);
}

static unsigned long long overlap_paged(unsigned long long bytes, unsigned long long page)
{
    return ((bytes + page) - 1ULL) / page * page;
}

extern "C" unsigned long long body_overlap_bytes(unsigned long long voxels, unsigned long long runs,
                                                 unsigned long long page)
{
    const unsigned long long words = (voxels + 63ULL) / 64ULL;
    const unsigned long long chunks = (voxels + BODY_OVERLAP_CHUNK - 1ULL) / BODY_OVERLAP_CHUNK;
    // the room of the runs as reserve_overlap grows it: half again over the request
    const unsigned long long capacity = (runs + 1ULL) + ((runs + 1ULL) / 2ULL);
    return (2ULL * overlap_paged(words * sizeof(unsigned long long), page)) +
           (2ULL * overlap_paged(voxels * sizeof(unsigned int), page)) +
           (2ULL * overlap_paged(chunks * sizeof(unsigned int), page)) +
           overlap_paged(capacity * sizeof(unsigned long long), page) +
           overlap_paged(capacity * sizeof(unsigned int), page);
}

static int reserve_overlap(size_t voxels, unsigned int chunks, int uploads, size_t runs)
{
    OverlapResident *const resident = &s_overlap_resident;
    int ok = 1;
    if ((voxels != 0u) && ((resident->voxels != voxels) || (resident->uploads < uploads)))
    {
        release_overlap(resident);
        const unsigned long long words = ((unsigned long long)voxels + 63ULL) / 64ULL;
        if (uploads != 0)
        {
            ok =
                ok && overlap_cell_taken((void **)&resident->before_words, words * sizeof(unsigned long long)) &&
                overlap_cell_taken((void **)&resident->after_words, words * sizeof(unsigned long long)) &&
                overlap_cell_taken((void **)&resident->before_labels,
                                   (unsigned long long)voxels * sizeof(unsigned int)) &&
                overlap_cell_taken((void **)&resident->after_labels, (unsigned long long)voxels * sizeof(unsigned int));
        }
        ok = ok && overlap_cell_taken((void **)&resident->counts, (unsigned long long)chunks * sizeof(unsigned int)) &&
             overlap_cell_taken((void **)&resident->offsets, (unsigned long long)chunks * sizeof(unsigned int));
        resident->host_offsets = (unsigned int *)platform_cell_taken((size_t)chunks * sizeof(unsigned int),
                                                                     platform_place_g_program_owner, 0);
        ok = ok && (resident->host_offsets != NULL);
        resident->voxels = voxels;
        resident->chunks = chunks;
        resident->uploads = uploads;
    }
    if ((ok != 0) && (runs + 1u > resident->run_capacity))
    {
        const size_t capacity = (runs + 1u) + (runs + 1u) / 2u;
        overlap_cell_given((void **)&resident->lengths);
        overlap_cell_given((void **)&resident->pairs);
        platform_cell_released(resident->host_pairs, platform_place_g_program_owner);
        platform_cell_released(resident->host_lengths, platform_place_g_program_owner);
        ok = ok &&
             overlap_cell_taken((void **)&resident->pairs, (unsigned long long)capacity * sizeof(unsigned long long)) &&
             overlap_cell_taken((void **)&resident->lengths, (unsigned long long)capacity * sizeof(unsigned int));
        resident->host_pairs = (unsigned long long *)platform_cell_taken(capacity * sizeof(unsigned long long),
                                                                         platform_place_g_program_owner, 0);
        resident->host_lengths =
            (unsigned int *)platform_cell_taken(capacity * sizeof(unsigned int), platform_place_g_program_owner, 0);
        ok = ok && (resident->host_pairs != NULL) && (resident->host_lengths != NULL);
        resident->run_capacity = (ok != 0) ? capacity : 0u;
    }
    if (ok == 0)
    {
        release_overlap(resident);
    }
    return ok;
}

static int overlap_view(const BodyOverlapRequest *args, OverlapView *view)
{
    if ((args == NULL) || (args->labels_before == NULL) || (args->positive_before == NULL) ||
        (args->labels_after == NULL) || (args->positive_after == NULL) || (args->voxels == 0u) ||
        (args->voxels > (0xFFFFFFFFu - BODY_OVERLAP_CHUNK)) || (args->capacity > BODY_OVERLAP_CAPACITY_LIMIT) ||
        ((args->capacity != 0u) &&
         ((args->peaks_before == NULL) || (args->peaks_after == NULL) || (args->counts == NULL))))
    {
        return 0;
    }
    if ((args->axes == 0u) || (args->axes > BODY_OVERLAP_AXES))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = view, .bytes = sizeof(*view), .val = 0);
    view->axes = args->axes;
    unsigned long long product = 1ULL;
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        view->extents[axis] = args->extents[axis];
        view->lag[axis] = args->lag[axis];
        product *= (unsigned long long)args->extents[axis];
    }
    int devices = 0;
    return ((product == (unsigned long long)args->voxels) && (platform_device_counted(&devices)) && (devices >= 1)) ? 1
                                                                                                                    : 0;
}

static int overlap_lags(const BodyOverlapRequest *args, OverlapView *view)
{
    OverlapResident *const resident = &s_overlap_resident;
    view->lag_peaks = NULL;
    view->lag_steps = NULL;
    view->lag_count = 0u;
    if (args->lag_count == 0u)
    {
        return 1;
    }
    if ((args->lag_peaks == NULL) || (args->lag_steps == NULL))
    {
        return 0;
    }
    int ok = 1;
    const unsigned long long peak_bytes = (unsigned long long)args->lag_count * sizeof(unsigned int);
    // The steps hold one lag a peak of the most axes. A later call with more axes thus fits the same cell
    const unsigned long long step_bytes = (unsigned long long)args->lag_count * BODY_OVERLAP_AXES * sizeof(int);
    if ((size_t)args->lag_count > resident->lag_capacity)
    {
        overlap_cell_given((void **)&resident->lag_steps);
        overlap_cell_given((void **)&resident->lag_peaks);
        ok = overlap_cell_taken((void **)&resident->lag_peaks, peak_bytes) &&
             overlap_cell_taken((void **)&resident->lag_steps, step_bytes);
        resident->lag_capacity = (ok != 0) ? (size_t)args->lag_count : 0u;
    }
    ok = ok && tessera_job_crossed_into(resident->lag_peaks, args->lag_peaks, peak_bytes) &&
         tessera_job_crossed_into(resident->lag_steps, args->lag_steps,
                                  (unsigned long long)args->lag_count * args->axes * sizeof(int));
    view->lag_peaks = resident->lag_peaks;
    view->lag_steps = resident->lag_steps;
    view->lag_count = (ok != 0) ? args->lag_count : 0u;
    return ok;
}

static long overlap_results(const BodyOverlapRequest *args, OverlapView view, const unsigned long long *positive_before,
                            const unsigned long long *positive_after, const unsigned int *labels_before,
                            const unsigned int *labels_after)
{
    OverlapResident *const resident = &s_overlap_resident;
    const unsigned int chunks = resident->chunks;
    const unsigned int blocks = (chunks + BODY_OVERLAP_BLOCK - 1u) / BODY_OVERLAP_BLOCK;
    unsigned int *const offsets = resident->host_offsets;
    PLATFORM_DEVICE_LAUNCH(overlap_kernel, blocks, BODY_OVERLAP_BLOCK, 0u, positive_before, positive_after,
                           labels_before, labels_after, view, args->voxels, chunks, NULL, resident->counts, NULL, NULL);
    int ok = overlap_launched();
    const unsigned long long chunk_bytes = (unsigned long long)chunks * sizeof(unsigned int);
    ok = ok && tessera_job_crossed_out(offsets, resident->counts, chunk_bytes);

    size_t total = 0u;
    for (unsigned int chunk = 0u; (ok != 0) && (chunk < chunks); chunk += 1u)
    {
        const unsigned int count = offsets[chunk];
        offsets[chunk] = (unsigned int)total;
        total += (size_t)count;
    }
    if (args->runs != NULL)
    {
        *args->runs = (unsigned long long)total;
    }
    ok = ok && reserve_overlap(0u, chunks, resident->uploads, total);
    ok = ok && tessera_job_crossed_into(resident->offsets, offsets, chunk_bytes);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(overlap_kernel, blocks, BODY_OVERLAP_BLOCK, 0u, positive_before, positive_after,
                               labels_before, labels_after, view, args->voxels, chunks, resident->offsets,
                               resident->counts, resident->pairs, resident->lengths);
        ok = overlap_launched();
    }
    unsigned long long *const pairs = resident->host_pairs;
    unsigned int *const lengths = resident->host_lengths;
    ok = ok &&
         tessera_job_crossed_out(pairs, resident->pairs, (unsigned long long)total * sizeof(unsigned long long)) &&
         tessera_job_crossed_out(lengths, resident->lengths, (unsigned long long)total * sizeof(unsigned int));

    long answer = BODY_OVERLAP_ERROR;
    ok = ok && radix_sort_keyed(pairs, lengths, total);
    if (ok != 0)
    {
        size_t distinct = 0u;
        for (size_t run = 0u; run < total; run += 1u)
        {
            if ((run == 0u) || (pairs[run] != pairs[run - 1u]))
            {
                distinct += 1u;
            }
        }
        if (distinct <= (size_t)BODY_OVERLAP_CAPACITY_LIMIT)
        {
            answer = (long)distinct;
            if (distinct <= (size_t)args->capacity)
            {
                size_t written = 0u;
                for (size_t run = 0u; run < total; run += 1u)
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
    return answer;
}

extern "C" long body_overlap_run(const BodyOverlapRequest *args)
{
    OverlapView view;
    if (overlap_view(args, &view) == 0)
    {
        return BODY_OVERLAP_ERROR;
    }
    const size_t voxels = (size_t)args->voxels;
    const unsigned long long word_bytes = (((unsigned long long)voxels + 63ULL) / 64ULL) * sizeof(unsigned long long);
    const unsigned long long label_bytes = (unsigned long long)voxels * sizeof(unsigned int);
    const unsigned int chunks = (args->voxels + BODY_OVERLAP_CHUNK - 1u) / BODY_OVERLAP_CHUNK;
    int ok = reserve_overlap(voxels, chunks, 1, 0u);
    const OverlapResident *const resident = &s_overlap_resident;
    ok = ok && tessera_job_crossed_into(resident->before_words, args->positive_before, word_bytes) &&
         tessera_job_crossed_into(resident->after_words, args->positive_after, word_bytes) &&
         tessera_job_crossed_into(resident->before_labels, args->labels_before, label_bytes) &&
         tessera_job_crossed_into(resident->after_labels, args->labels_after, label_bytes);
    ok = ok && overlap_lags(args, &view);
    return (ok != 0) ? overlap_results(args, view, resident->before_words, resident->after_words,
                                       resident->before_labels, resident->after_labels)
                     : BODY_OVERLAP_ERROR;
}

extern "C" long body_overlap_run_on_device(const BodyOverlapRequest *args)
{
    OverlapView view;
    if (overlap_view(args, &view) == 0)
    {
        return BODY_OVERLAP_ERROR;
    }
    const unsigned int chunks = (args->voxels + BODY_OVERLAP_CHUNK - 1u) / BODY_OVERLAP_CHUNK;
    const int ok =
        reserve_overlap((size_t)args->voxels, chunks, s_overlap_resident.uploads, 0u) && overlap_lags(args, &view);
    return (ok != 0) ? overlap_results(args, view, args->positive_before, args->positive_after, args->labels_before,
                                       args->labels_after)
                     : BODY_OVERLAP_ERROR;
}
