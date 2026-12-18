// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/platform/platform.h"
#include "group_objects.h"

#include "../../../../src/cu/engine/analysis/golden_bands/golden_bands.h"
#include "../../../../src/cu/engine/runtime/radix_keys/radix_keys.h"
#include "track.h"

#include "memoria_operor/memoria_operor.h"

static unsigned long long s_cohere_joined = 0ULL;

static unsigned long long s_cohere_pairs = 0ULL;

int group_objects(TreeFrame *frame, const TreeFrame *previous, const TreeFrame *next, unsigned int height,
                  unsigned int width, const TreeRules *rules)
{
    const unsigned int count = frame->leaf_count;
    unsigned int *const parent = (unsigned int *)platform_cell_taken(((size_t)count + 1u) * sizeof(unsigned int),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    platform_cell_released(frame->object_of, platform_place_g_program_owner);
    platform_cell_released(frame->member_start, platform_place_g_program_owner);
    platform_cell_released(frame->members, platform_place_g_program_owner);
    // The objects last past this call with the frame, until the frame goes back. No call below the caller holds
    // that life: the persistent tier
    frame->object_of = (unsigned int *)platform_cell_taken(((size_t)count + 1u) * sizeof(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    frame->member_start = (unsigned int *)platform_cell_cleared((size_t)count + 2u, sizeof(unsigned int),
                                                                platform_place_g_program_owner,
                                                                PLATFORM_TIER_PERSISTENT);
    frame->members = (unsigned int *)platform_cell_taken(((size_t)count + 1u) * sizeof(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((parent == NULL) || (frame->object_of == NULL) || (frame->member_start == NULL) || (frame->members == NULL))
    {
        platform_cell_released(parent, platform_place_g_program_owner);
        return 0;
    }
    for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
    {
        parent[leaf] = leaf;
    }
    for (unsigned int pair = 0u; pair < frame->joined_count; pair += 1u)
    {
        const unsigned int left = frame->joined[2u * pair];
        const unsigned int right = frame->joined[2u * pair + 1u];
        int same_origin = 0;
        if (frame->backward != NULL)
        {
            const int left_from = frame->backward[left];
            const int right_from = frame->backward[right];
            if ((left_from >= 0) && (right_from >= 0))
            {
                if ((rules->merge_split != 0) && (previous != NULL))
                {
                    same_origin =
                        (previous->object_of[(unsigned int)left_from] == previous->object_of[(unsigned int)right_from]);
                }
                else
                {
                    same_origin = (left_from == right_from);
                }
            }
        }
        int same_destination = 0;
        int destinations_differ = 0;
        if (frame->forward != NULL)
        {
            same_destination = (frame->forward[left] >= 0) && (frame->forward[left] == frame->forward[right]);
            const int left_to = frame->forward[left];
            const int right_to = frame->forward[right];
            const int apart = ((next != NULL) && (next->object_of != NULL))
                                  ? (next->object_of[(unsigned int)((left_to >= 0) ? left_to : 0)] !=
                                     next->object_of[(unsigned int)((right_to >= 0) ? right_to : 0)])
                                  : (left_to != right_to);
            destinations_differ = (left_to >= 0) && (right_to >= 0) && (apart != 0);
        }
        const int origin_valid = (same_origin != 0) && ((rules->agree == 0) || (destinations_differ == 0));
        if ((rules->dish == 0) && ((origin_valid != 0) || (same_destination != 0)))
        {
            const unsigned int first = engine_find_root(parent, left);
            const unsigned int second = engine_find_root(parent, right);
            if (first != second)
            {
                parent[second] = first;
            }
        }
    }
    if (rules->dish != 0)
    {
        const unsigned int measured = (unsigned int)((frame->null_final_score != NULL) && (frame->null_count != 0u) &&
                                                     (frame->forward_final_score != NULL));
        unsigned int center = 0u;
        unsigned long long substance = 0ULL;
        for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
        {
            substance += (unsigned long long)frame->sizes[leaf];
        }
        unsigned long long per_band[DAMP_BANDS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = per_band, .bytes = sizeof(per_band), .val = 0);
        for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
        {
            per_band[band_of(frame->sizes[leaf])] += (unsigned long long)frame->sizes[leaf];
        }
        unsigned long long running = 0ULL;
        for (unsigned int band = 0u; band < DAMP_BANDS; band += 1u)
        {
            running += per_band[band];
            if ((running * 2ULL) >= substance)
            {
                center = (unsigned int)band_floor(band);
                break;
            }
        }
        unsigned char *const is = (unsigned char *)platform_cell_taken((size_t)count + 1u,
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
        unsigned int *const leans_on = (unsigned int *)platform_cell_taken(((size_t)count + 1u) * sizeof(unsigned int),
                                                                           platform_place_g_program_owner,
                                                                           PLATFORM_TIER_TEMPORARY);
        if ((is == NULL) || (leans_on == NULL))
        {
            platform_cell_released(is, platform_place_g_program_owner);
            platform_cell_released(leans_on, platform_place_g_program_owner);
            platform_cell_released(parent, platform_place_g_program_owner);
            return 0;
        }
        for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
        {
            unsigned int reached = 0u;
            for (unsigned int draw = 0u; (measured != 0u) && (draw < frame->null_count); draw += 1u)
            {
                const unsigned int drawn = frame->null_final_score[((size_t)draw * ((size_t)count + 1u)) + leaf];
                reached += (unsigned int)(drawn >= frame->forward_final_score[leaf]);
            }
            is[leaf] = (unsigned char)((measured != 0u) ? (reached == 0u) : (frame->sizes[leaf] >= center));
            leans_on[leaf] = leaf;
        }
        for (unsigned int pass = 0u; pass < 2u; pass += 1u)
        {
            for (unsigned int pair = 0u; pair < frame->joined_count; pair += 1u)
            {
                const unsigned int left = frame->joined[2u * pair];
                const unsigned int right = frame->joined[2u * pair + 1u];
                const unsigned int left_eligible = (unsigned int)((pass != 0u) || (is[left] != 0u));
                const unsigned int right_eligible = (unsigned int)((pass != 0u) || (is[right] != 0u));
                const unsigned int left_settled = (unsigned int)((pass != 0u) && (leans_on[right] != right));
                const unsigned int right_settled = (unsigned int)((pass != 0u) && (leans_on[left] != left));
                const unsigned int by_band = (unsigned int)rules->mass_band;
                const int left_bigger = (left_eligible != 0u) && (left_settled == 0u) &&
                                        (band_or_count(by_band, frame->sizes[left]) >
                                         band_or_count(by_band, frame->sizes[leans_on[right]]));
                const int right_bigger = (right_eligible != 0u) && (right_settled == 0u) &&
                                         (band_or_count(by_band, frame->sizes[right]) >
                                          band_or_count(by_band, frame->sizes[leans_on[left]]));
                leans_on[right] = (left_bigger != 0) ? left : leans_on[right];
                leans_on[left] = (right_bigger != 0) ? right : leans_on[left];
            }
        }
        for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
        {
            const unsigned int leans =
                (unsigned int)((is[leaf] == 0u) && (leans_on[leaf] != leaf) &&
                               (band_or_count((unsigned int)rules->mass_band, frame->sizes[leans_on[leaf]]) >
                                band_or_count((unsigned int)rules->mass_band, frame->sizes[leaf])));
            parent[leaf] = (leans != 0u) ? leans_on[leaf] : leaf;
        }
        platform_cell_released(is, platform_place_g_program_owner);
        platform_cell_released(leans_on, platform_place_g_program_owner);
    }
    if (((rules->cohere != 0) || (rules->accrue != 0)) && (frame->forward_lag != NULL) && (frame->joined_count != 0u))
    {
        const unsigned int gathered = (unsigned int)((rules->accrue != 0) && (frame->backward_lag != NULL));
        unsigned long long *const apart = (unsigned long long *)platform_cell_taken(
            ((size_t)frame->joined_count + 1u) * sizeof(unsigned long long), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        if (apart == NULL)
        {
            platform_cell_released(parent, platform_place_g_program_owner);
            return 0;
        }
        const unsigned long long plane = (unsigned long long)height * width;
        for (unsigned int pair = 0u; pair < frame->joined_count; pair += 1u)
        {
            const unsigned int left = frame->joined[2u * pair];
            const unsigned int right = frame->joined[2u * pair + 1u];
            const int went_left = (frame->forward != NULL) ? frame->forward[left] : -1;
            const int went_right = (frame->forward != NULL) ? frame->forward[right] : -1;
            if ((went_left < 0) || (went_right < 0) || (next == NULL) || (next->peaks == NULL))
            {
                apart[pair] = 0xFFFFFFFFULL;
                continue;
            }
            const unsigned long long here_left = (unsigned long long)frame->peaks[left];
            const unsigned long long here_right = (unsigned long long)frame->peaks[right];
            const unsigned long long there_left = (unsigned long long)next->peaks[(unsigned int)went_left];
            const unsigned long long there_right = (unsigned long long)next->peaks[(unsigned int)went_right];
            const long long step[3] = {
                ((long long)(there_left / plane) - (long long)(here_left / plane)) -
                    ((long long)(there_right / plane) - (long long)(here_right / plane)),
                ((long long)((there_left % plane) / width) - (long long)((here_left % plane) / width)) -
                    ((long long)((there_right % plane) / width) - (long long)((here_right % plane) / width)),
                ((long long)((there_left % plane) % width) - (long long)((here_left % plane) % width)) -
                    ((long long)((there_right % plane) % width) - (long long)((here_right % plane) % width)),
            };
            unsigned long long between = 0ULL;
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                between += (unsigned long long)(step[axis] * step[axis]) * (unsigned long long)AXIS_WEIGHTS[axis];
            }
            for (unsigned int axis = 0u; (gathered != 0u) && (axis < 3u); axis += 1u)
            {
                const long long back = (long long)frame->backward_lag[(3u * left) + axis] -
                                       (long long)frame->backward_lag[(3u * right) + axis];
                between += (unsigned long long)(back * back) * (unsigned long long)AXIS_WEIGHTS[axis];
            }
            apart[pair] = between;
        }
        unsigned long long *const order = (unsigned long long *)platform_cell_taken(
            ((size_t)frame->joined_count + 1u) * sizeof(unsigned long long), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        unsigned long long *const absorbed = (unsigned long long *)platform_cell_cleared(
            (size_t)count + 1u, sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((order == NULL) || (absorbed == NULL))
        {
            platform_cell_released(apart, platform_place_g_program_owner);
            platform_cell_released(order, platform_place_g_program_owner);
            platform_cell_released(absorbed, platform_place_g_program_owner);
            platform_cell_released(parent, platform_place_g_program_owner);
            return 0;
        }
        for (unsigned int pair = 0u; pair < frame->joined_count; pair += 1u)
        {
            const unsigned long long distance = (apart[pair] > 0xFFFFFFFFULL) ? 0xFFFFFFFFULL : apart[pair];
            order[pair] = (distance << 32u) | (unsigned long long)pair;
        }
        radix_sort_keys(order, frame->joined_count);
        long long *const motion = (long long *)platform_cell_cleared(((size_t)count + 1u) * 3u, sizeof(long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
        unsigned long long *const mass = (unsigned long long *)platform_cell_cleared(
            (size_t)count + 1u, sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((motion == NULL) || (mass == NULL))
        {
            platform_cell_released(apart, platform_place_g_program_owner);
            platform_cell_released(order, platform_place_g_program_owner);
            platform_cell_released(absorbed, platform_place_g_program_owner);
            platform_cell_released(motion, platform_place_g_program_owner);
            platform_cell_released(mass, platform_place_g_program_owner);
            platform_cell_released(parent, platform_place_g_program_owner);
            return 0;
        }
        for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
        {
            mass[leaf] = (unsigned long long)frame->sizes[leaf];
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                motion[(3u * leaf) + axis] =
                    (long long)frame->forward_lag[(3u * leaf) + axis] * (long long)frame->sizes[leaf];
            }
        }
        for (unsigned int at = 0u; at < frame->joined_count; at += 1u)
        {
            const unsigned int pair = (unsigned int)(order[at] & 0xFFFFFFFFULL);
            const unsigned int first = engine_find_root(parent, frame->joined[2u * pair]);
            const unsigned int second = engine_find_root(parent, frame->joined[2u * pair + 1u]);
            if (first == second)
            {
                continue;
            }
            unsigned long long between = 0ULL;
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                const long long step = (motion[(3u * first) + axis] * (long long)mass[second]) -
                                       (motion[(3u * second) + axis] * (long long)mass[first]);
                const unsigned long long scale = mass[first] * mass[second];
                const long long mean = (scale != 0ULL) ? (step / (long long)scale) : 0LL;
                between += (unsigned long long)(mean * mean) * (unsigned long long)AXIS_WEIGHTS[axis];
            }
            const unsigned long long history =
                (absorbed[first] > absorbed[second]) ? absorbed[first] : absorbed[second];
            const unsigned int fresh = (unsigned int)(history == 0ULL);
            const unsigned int near = (unsigned int)(band_of(between) <= (band_of(history) + 1u));
            const unsigned int joins = (unsigned int)((fresh != 0u) || (near != 0u));
            absorbed[first] = ((joins != 0u) && (fresh != 0u)) ? ((between != 0ULL) ? between : 1ULL) : absorbed[first];
            for (unsigned int axis = 0u; (joins != 0u) && (axis < 3u); axis += 1u)
            {
                motion[(3u * first) + axis] += motion[(3u * second) + axis];
            }
            mass[first] += (joins != 0u) ? mass[second] : 0ULL;
            parent[second] = (joins != 0u) ? first : parent[second];
            s_cohere_joined += (unsigned long long)(joins != 0u);
        }
        platform_cell_released(motion, platform_place_g_program_owner);
        platform_cell_released(mass, platform_place_g_program_owner);
        s_cohere_pairs += (unsigned long long)frame->joined_count;
        platform_cell_released(apart, platform_place_g_program_owner);
        platform_cell_released(order, platform_place_g_program_owner);
        platform_cell_released(absorbed, platform_place_g_program_owner);
    }
    unsigned int *const number_of_root = (unsigned int *)platform_cell_taken(
        ((size_t)count + 1u) * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (number_of_root == NULL)
    {
        platform_cell_released(parent, platform_place_g_program_owner);
        return 0;
    }
    unsigned int objects = 0u;
    for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
    {
        if (engine_find_root(parent, leaf) == leaf)
        {
            number_of_root[leaf] = objects;
            objects += 1u;
        }
    }
    for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
    {
        frame->object_of[leaf] = number_of_root[engine_find_root(parent, leaf)];
        frame->member_start[frame->object_of[leaf] + 1u] += 1u;
    }
    for (unsigned int object = 0u; object < objects; object += 1u)
    {
        frame->member_start[object + 1u] += frame->member_start[object];
    }
    unsigned int *const fill = (unsigned int *)platform_cell_taken(((size_t)objects + 1u) * sizeof(unsigned int),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    if (fill == NULL)
    {
        platform_cell_released(parent, platform_place_g_program_owner);
        platform_cell_released(number_of_root, platform_place_g_program_owner);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fill, .src = frame->member_start,
               .bytes = (size_t)objects * sizeof(unsigned int));
    for (unsigned int leaf = 0u; leaf < count; leaf += 1u)
    {
        frame->members[fill[frame->object_of[leaf]]] = leaf;
        fill[frame->object_of[leaf]] += 1u;
    }
    frame->object_count = objects;
    platform_cell_released(fill, platform_place_g_program_owner);
    platform_cell_released(number_of_root, platform_place_g_program_owner);
    platform_cell_released(parent, platform_place_g_program_owner);
    return 1;
}
