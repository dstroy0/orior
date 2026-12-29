// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_static.c: the static voxels of a volume, in C for the engine and for exact_counts
#include "noise_detector_static.h"

#include "platform/platform.h"

int noise_settings_valid(const NoiseSettings *settings)
{
    const unsigned int grain = NOISE_LEVEL_GRAIN;
    return (settings != EMBED_NULL) && (settings->static_share != 0ULL) &&
           (settings->level_least < settings->level_past) && ((settings->level_least % grain) == 0u) &&
           ((settings->level_past % grain) == 0u) && ((settings->level_past / grain) <= NOISE_LEVEL_BINS);
}

// The pixel maps leave quiet unset: a hot pixel is loud and is what they seek
int noise_static_mask(const unsigned short *volume, unsigned long long frames, unsigned long long voxels,
                      const NoiseSettings *settings, unsigned int quiet, unsigned char *mask,
                      unsigned long long *ceiling, unsigned int place)
{
    unsigned long long *const totals = (unsigned long long *)platform_cell_cleared(
        (embed_word)voxels, EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY);
    unsigned short *const least = (unsigned short *)platform_cell_taken(
        (embed_word)voxels * EMBED_SIZEOF(unsigned short), place, PLATFORM_TIER_TEMPORARY);
    unsigned short *const max = (unsigned short *)platform_cell_cleared(
        (embed_word)voxels, EMBED_SIZEOF(unsigned short), place, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const counted = (unsigned long long *)platform_cell_cleared(
        NOISE_VALUES, EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const squares =
        (quiet != 0u) ? (unsigned long long *)platform_cell_cleared(
                            (embed_word)voxels, EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY)
                      : EMBED_NULL;
    // a voxel's squares times the frames is at max the frames squared times 65535 squared, a word to 65536 frames.
    // A mean over no frames has no value.
    const int ok = (frames != 0ULL) && (totals != EMBED_NULL) && (least != EMBED_NULL) && (max != EMBED_NULL) &&
                   (counted != EMBED_NULL) && ((quiet == 0u) || ((squares != EMBED_NULL) && (frames <= 65536ULL)));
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
            const unsigned long long bound = (settings->quiet_slope * totals[voxel]) + (settings->quiet_floor * frames);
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
        const unsigned long long wanted = (eligible + settings->static_share - 1ULL) / settings->static_share;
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
    platform_cell_released(totals, place);
    platform_cell_released(least, place);
    platform_cell_released(max, place);
    platform_cell_released(counted, place);
    platform_cell_released(squares, place);
    return ok;
}
