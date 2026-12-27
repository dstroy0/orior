// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "peaks.h"

#include "../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define PEAKS_THREADS 256u

// The cells of one call on the device. The flags and ranks come at the field's voxels. The points and their levels
// come at the count of the points
typedef struct
{
    unsigned int *flags;
    unsigned int *ranks;
    unsigned int *found;
    unsigned int *levels;
} PeaksCells;

#if defined(__CUDACC__)
__device__ static int peaks_order(const unsigned int *one, const unsigned int *other, unsigned int limbs)
{
    int order = 0;
    for (unsigned int limb = limbs; (limb > 0u) && (order == 0); limb -= 1u)
    {
        const unsigned int sign = (limb == limbs) ? 0x80000000u : 0u;
        const unsigned int left = one[limb - 1u] ^ sign;
        const unsigned int right = other[limb - 1u] ^ sign;
        order = (left > right) ? 1 : ((left < right) ? -1 : 0);
    }
    return order;
}
#endif

PLATFORM_DEVICE_KERNEL(peaks_flag_kernel, const unsigned int *residual, unsigned int depth, unsigned int height,
                       unsigned int width, unsigned int limbs, unsigned int *flags)
#if defined(__CUDACC__)
{
    const unsigned int plane = height * width;
    const unsigned int voxels = depth * plane;
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    const unsigned int *const here = &residual[(embed_word)voxel * limbs];
    unsigned int any = 0u;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        any |= here[limb];
    }
    unsigned int peak = (unsigned int)(((here[limbs - 1u] >> 31u) == 0u) && (any != 0u));
    // each coordinate is below its extent, and every extent is below 2^32. Each widens to long long exactly
    const long long place[3] = {(long long)(voxel / plane), (long long)((voxel % plane) / width),
                                (long long)(voxel % width)};
    // the extents are below 2^32. Each widens to long long exactly
    const long long extent[3] = {(long long)depth, (long long)height, (long long)width};
    for (unsigned int step = 0u; (peak != 0u) && (step < 27u); step += 1u)
    {
        // each digit of step is 0, 1 or 2. Each offset is -1, 0 or 1 once taken signed
        const long long offset[3] = {(long long)(step / 9u) - 1LL, (long long)((step / 3u) % 3u) - 1LL,
                                     (long long)(step % 3u) - 1LL};
        const long long beside[3] = {place[0] + offset[0], place[1] + offset[1], place[2] + offset[2]};
        const int inside = (step != 13u) && (beside[0] >= 0LL) && (beside[0] < extent[0]) && (beside[1] >= 0LL) &&
                           (beside[1] < extent[1]) && (beside[2] >= 0LL) && (beside[2] < extent[2]);
        if (inside)
        {
            // an inside neighbor's index is below the volume's voxel count, which is below 2^32
            const unsigned int other = (unsigned int)((((beside[0] * extent[1]) + beside[1]) * extent[2]) + beside[2]);
            const int order = peaks_order(&residual[(embed_word)other * limbs], here, limbs);
            peak = (unsigned int)((order < 0) || ((order == 0) && (other > voxel)));
        }
    }
    flags[voxel] = peak;
}
#endif

PLATFORM_DEVICE_KERNEL(peaks_place_kernel, const unsigned int *residual, const unsigned int *flags,
                       const unsigned int *ranks, unsigned int voxels, unsigned int limbs, unsigned int *found,
                       unsigned int *levels)
#if defined(__CUDACC__)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if ((voxel >= voxels) || (flags[voxel] == 0u))
    {
        return;
    }
    const unsigned int at = ranks[voxel];
    found[at] = voxel;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        levels[((embed_word)at * limbs) + limb] = residual[((embed_word)voxel * limbs) + limb];
    }
}
#endif

// every cell of the call back to the pool of the device, in the reverse order of the takes
static void peaks_cells_given(PeaksCells *cells)
{
    platform_device_given(cells->levels, platform_place_g_program_owner);
    platform_device_given(cells->found, platform_place_g_program_owner);
    platform_device_given(cells->ranks, platform_place_g_program_owner);
    platform_device_given(cells->flags, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cells, .bytes = EMBED_SIZEOF(*cells), .val = 0);
}

extern "C" unsigned long long peaks_most(unsigned int depth, unsigned int height, unsigned int width)
{
    return (((unsigned long long)depth + 1ULL) / 2ULL) * (((unsigned long long)height + 1ULL) / 2ULL) *
           (((unsigned long long)width + 1ULL) / 2ULL);
}

extern "C" unsigned long long peaks_bytes(unsigned int depth, unsigned int height, unsigned int width,
                                          unsigned int limbs)
{
    const unsigned long long voxels = (unsigned long long)depth * height * width;
    const unsigned long long most = peaks_most(depth, height, width);
    // the scan of the flags gives its cells back before the call takes the cells of the points
    const unsigned long long scanned = platform_device_scanned_bytes(voxels, EMBED_SIZEOF(unsigned int));
    const unsigned long long points = platform_cell_bytes(most * EMBED_SIZEOF(unsigned int)) +
                                      platform_cell_bytes(most * limbs * EMBED_SIZEOF(unsigned int));
    return (2ULL * platform_cell_bytes(voxels * EMBED_SIZEOF(unsigned int))) + ((scanned > points) ? scanned : points);
}

extern "C" long peaks_find(const PeaksRequest *request)
{
    if ((request == EMBED_NULL) || (request->device_residual == EMBED_NULL) || (request->depth == 0u) ||
        (request->height == 0u) || (request->width == 0u) || (request->limbs == 0u))
    {
        return PEAKS_ERROR;
    }
    const unsigned long long voxels = (unsigned long long)request->depth * request->height * request->width;
    if ((voxels > 0x7FFFFFFFULL) || (((unsigned long long)request->capacity != 0ULL) &&
                                     ((request->voxels == EMBED_NULL) || (request->levels == EMBED_NULL))))
    {
        return PEAKS_ERROR;
    }
    // The cells of the call last until it returns, and it gives them back there: the temporary tier of the device
    PeaksCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    int ok = platform_device_room_taken((embed_word)voxels * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                        1, (void **)&cells.flags) &&
             platform_device_room_taken((embed_word)voxels * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                        1, (void **)&cells.ranks);
    // the voxel count is below 2^31, checked above. It narrows to unsigned int and to int exactly
    const unsigned int count = (unsigned int)voxels;
    const unsigned int blocks = (count + PEAKS_THREADS - 1u) / PEAKS_THREADS;
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(peaks_flag_kernel, blocks, PEAKS_THREADS, 0u, request->device_residual, request->depth,
                               request->height, request->width, request->limbs, cells.flags);
    }
    ok = ok && platform_device_waited() && platform_device_scanned(cells.flags, cells.ranks, count, 0);
    unsigned int last_rank = 0u;
    unsigned int last_flag = 0u;
    ok = ok && (platform_device_crossed_out(&last_rank, &cells.ranks[count - 1u], EMBED_SIZEOF(unsigned int))) &&
         (platform_device_crossed_out(&last_flag, &cells.flags[count - 1u], EMBED_SIZEOF(unsigned int)));
    const unsigned int found = last_rank + last_flag;
    if ((ok == 0) || (found > request->capacity))
    {
        peaks_cells_given(&cells);
        return (ok == 0) ? PEAKS_ERROR : (long)found;
    }
    // the device counts the points before the call takes their cells, at that count
    const embed_word level_words = (embed_word)found * request->limbs;
    ok = (found == 0u) || (platform_device_room_taken((embed_word)found * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&cells.found) &&
                           platform_device_room_taken(level_words * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&cells.levels));
    if (ok && (found != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(peaks_place_kernel, blocks, PEAKS_THREADS, 0u, request->device_residual, cells.flags,
                               cells.ranks, count, request->limbs, cells.found, cells.levels);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(request->voxels, cells.found,
                                          (embed_word)found * EMBED_SIZEOF(unsigned int))) &&
             (platform_device_crossed_out(request->levels, cells.levels, level_words * EMBED_SIZEOF(unsigned int)));
    }
    peaks_cells_given(&cells);
    return (ok != 0) ? (long)found : PEAKS_ERROR;
}
