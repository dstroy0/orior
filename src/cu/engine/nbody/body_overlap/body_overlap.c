// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "body_overlap.h"
#include "platform/platform.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(EMBED_SIZEOF(unsigned int) == 4u, "body_overlap: unsigned int must be 32 bits, a peak index");
_Static_assert(EMBED_SIZEOF(unsigned long long) == 8u, "body_overlap: unsigned long long must be 64 bits, a pair");

#define OVERLAP_CHECK(condition_, evacaddr_, error_, type_)                                                            \
    engine_error_check((condition_), (type_), ENGINE_MODULE_BODY_OVERLAP, (unsigned int)__LINE__,                      \
                       (const void *)(evacaddr_), (error_))

static int overlap_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    if (one != other)
    {
        return (one < other) ? -1 : 1;
    }
    return 0;
}

static const int *overlap_lag_of(const BodyOverlapRequest *args, unsigned int label)
{
    unsigned int low = 0u;
    unsigned int high = args->lag_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        low = (args->lag_peaks[middle] < label) ? (middle + 1u) : low;
        high = (args->lag_peaks[middle] < label) ? high : middle;
    }
    const int found = (low < args->lag_count) && (args->lag_peaks[low] == label);
    return (found != 0) ? &args->lag_steps[(embed_word)low * args->axes] : args->lag;
}

static long long overlap_moved(const BodyOverlapRequest *args, unsigned int position)
{
    const int *const lag = overlap_lag_of(args, args->labels_before[position]);
    unsigned int rest = position;
    long long moved = 0LL;
    long long stride = 1LL;
    for (unsigned int axis = args->axes; axis > 0u; axis -= 1u)
    {
        const long long extent = (long long)args->extents[axis - 1u];
        const long long coordinate = (long long)(rest % args->extents[axis - 1u]) + (long long)lag[axis - 1u];
        rest /= args->extents[axis - 1u];
        if ((coordinate < 0LL) || (coordinate >= extent))
        {
            return -1LL;
        }
        moved += coordinate * stride;
        stride *= extent;
    }
    return moved;
}

long body_overlap_host(const BodyOverlapRequest *args)
{
    if (args == EMBED_NULL)
    {
        return BODY_OVERLAP_ERROR;
    }
    const int refused =
        ((args->labels_before == EMBED_NULL) || (args->positive_before == EMBED_NULL) ||
         (args->labels_after == EMBED_NULL) || (args->positive_after == EMBED_NULL) || (args->voxels == 0u) ||
         (args->axes == 0u) || (args->axes > BODY_OVERLAP_AXES) || (args->capacity > BODY_OVERLAP_CAPACITY_LIMIT) ||
         ((args->capacity != 0u) &&
          ((args->peaks_before == EMBED_NULL) || (args->peaks_after == EMBED_NULL) || (args->counts == EMBED_NULL))) ||
         ((args->lag_count != 0u) && ((args->lag_peaks == EMBED_NULL) || (args->lag_steps == EMBED_NULL))));
    if (!OVERLAP_CHECK(refused == 0, args, args->error, ENGINE_ERROR_REQUEST))
    {
        return BODY_OVERLAP_ERROR;
    }
    unsigned long long product = 1ULL;
    for (unsigned int axis = 0u; axis < args->axes; axis += 1u)
    {
        product *= (unsigned long long)args->extents[axis];
    }
    if (!OVERLAP_CHECK(product == (unsigned long long)args->voxels, args->extents, args->error, ENGINE_ERROR_REQUEST))
    {
        return BODY_OVERLAP_ERROR;
    }
    const embed_word voxels = (embed_word)args->voxels;
    unsigned long long *const pairs =
        (unsigned long long *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned long long)),
                                                  (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (!OVERLAP_CHECK(pairs != EMBED_NULL, args, args->error, ENGINE_ERROR_RESOURCE))
    {
        return BODY_OVERLAP_ERROR;
    }

    embed_word total = 0u;
    for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const unsigned long long bit = 1ULL << (voxel % 64u);
        if ((args->positive_before[voxel / 64u] & bit) == 0ULL)
        {
            continue;
        }
        const long long moved = overlap_moved(args, (unsigned int)voxel);
        if (moved < 0LL)
        {
            continue;
        }
        const embed_word there = (embed_word)moved;
        if ((args->positive_after[there / 64u] & (1ULL << (there % 64u))) == 0ULL)
        {
            continue;
        }
        pairs[total] =
            ((unsigned long long)args->labels_before[voxel] << 32u) | (unsigned long long)args->labels_after[there];
        total += 1u;
    }
    if (total != 0u)
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(total) * (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pairs, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = total, .order = overlap_order);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }

    embed_word distinct = 0u;
    for (embed_word pair = 0u; pair < total; pair += 1u)
    {
        if ((pair == 0u) || (pairs[pair] != pairs[pair - 1u]))
        {
            distinct += 1u;
        }
    }
    long answer = BODY_OVERLAP_ERROR;
    if (OVERLAP_CHECK(distinct <= (embed_word)BODY_OVERLAP_CAPACITY_LIMIT, args, args->error, ENGINE_ERROR_RESOURCE))
    {
        answer = (long)distinct;
        if (distinct <= (embed_word)args->capacity)
        {
            embed_word at = 0u;
            for (embed_word pair = 0u; pair < total; pair += 1u)
            {
                if ((pair != 0u) && (pairs[pair] == pairs[pair - 1u]))
                {
                    args->counts[at - 1u] += 1u;
                    continue;
                }
                args->peaks_before[at] = (unsigned int)(pairs[pair] >> 32u);
                args->peaks_after[at] = (unsigned int)(pairs[pair] & 0xFFFFFFFFULL);
                args->counts[at] = 1u;
                at += 1u;
            }
        }
    }
    platform_cell_released(pairs, (unsigned int)platform_place_g_engine_owner);
    return answer;
}
