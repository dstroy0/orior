// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_static.c: the static voxels of a volume, in C for the engine and for exact_counts
#include "noise_detector_static.h"

#include "../../../../../includes/platform/platform.h"

// the static voxels are the dimmest 1 / NOISE_STATIC_SHARE, by their mean over the frames, of those that change and
// never touch either end of the lane
#define NOISE_STATIC_SHARE 4ULL

// A quiet voxel's frame differences have a mean square of at max NOISE_QUIET_SLOPE times its mean plus
// NOISE_QUIET_FLOOR. A still voxel's is 2 (g L + R^2). The set's transfer curves (compression_table.md) give g at max
// 1.162 and the read variance near 2.5, at max 0.6 of this bound at every level. A voxel that structure moves through
// reads far past it.
#define NOISE_QUIET_SLOPE 4ULL

#define NOISE_QUIET_FLOOR 32ULL

// The pixel maps leave quiet unset: a hot pixel is loud and is what they seek
int noise_static_mask(const unsigned short *volume, unsigned long long frames, unsigned long long voxels,
                      unsigned int quiet, unsigned char *mask, unsigned long long *ceiling)
{
    unsigned long long *const totals = (unsigned long long *)platform_cell_cleared(
        (size_t)voxels, sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *const least = (unsigned short *)platform_cell_taken(
        (size_t)voxels * sizeof(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *const max = (unsigned short *)platform_cell_cleared(
        (size_t)voxels, sizeof(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const counted = (unsigned long long *)platform_cell_cleared(
        NOISE_VALUES, sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const squares =
        (quiet != 0u) ? (unsigned long long *)platform_cell_cleared((size_t)voxels, sizeof(unsigned long long),
                                                                    platform_place_g_program_owner, 0)
                      : NULL;
    // a voxel's squares times the frames is at max the frames squared times 65535 squared, a word to 65536 frames
    const int ok = (totals != NULL) && (least != NULL) && (max != NULL) && (counted != NULL) &&
                   ((quiet == 0u) || ((squares != NULL) && (frames <= 65536ULL)));
    *ceiling = 0ULL;
    if (ok != 0)
    {
        for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
        {
            least[voxel] = (unsigned short)NOISE_LANE_TOP;
        }
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            const unsigned short *const lanes = &volume[frame * voxels];
            for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
            {
                totals[voxel] += lanes[voxel];
                least[voxel] = (lanes[voxel] < least[voxel]) ? lanes[voxel] : least[voxel];
                max[voxel] = (lanes[voxel] > max[voxel]) ? lanes[voxel] : max[voxel];
            }
            for (unsigned long long voxel = 0ULL; (quiet != 0u) && (frame != 0ULL) && (voxel < voxels); voxel += 1ULL)
            {
                // the same voxel one frame earlier sits a volume's voxels before it, inside the volume from frame 1
                const long long moved = (long long)lanes[voxel] - (long long)volume[((frame - 1ULL) * voxels) + voxel];
                // a square is never negative. It re-signs to unsigned long long exactly
                squares[voxel] += (unsigned long long)(moved * moved);
            }
        }
        unsigned long long eligible = 0ULL;
        for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
        {
            const unsigned long long bound = (NOISE_QUIET_SLOPE * totals[voxel]) + (NOISE_QUIET_FLOOR * frames);
            const int still = (quiet == 0u) || ((squares[voxel] * frames) <= ((frames - 1ULL) * bound));
            mask[voxel] =
                ((least[voxel] != 0u) && (max[voxel] != NOISE_LANE_TOP) && (least[voxel] != max[voxel]) && still) ? 1u
                                                                                                                  : 0u;
            if (mask[voxel] != 0u)
            {
                // a mean of values that are each below 2^16 is below 2^16
                counted[totals[voxel] / frames] += 1ULL;
                eligible += 1ULL;
            }
        }
        const unsigned long long wanted = (eligible + NOISE_STATIC_SHARE - 1ULL) / NOISE_STATIC_SHARE;
        unsigned long long running = 0ULL;
        for (unsigned long long mean = 0ULL; (mean < NOISE_VALUES) && (running < wanted); mean += 1ULL)
        {
            running += counted[mean];
            *ceiling = mean;
        }
        for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
        {
            mask[voxel] = ((mask[voxel] != 0u) && ((totals[voxel] / frames) <= *ceiling)) ? 1u : 0u;
        }
    }
    platform_cell_released(totals, platform_place_g_program_owner);
    platform_cell_released(least, platform_place_g_program_owner);
    platform_cell_released(max, platform_place_g_program_owner);
    platform_cell_released(counted, platform_place_g_program_owner);
    platform_cell_released(squares, platform_place_g_program_owner);
    return ok;
}
