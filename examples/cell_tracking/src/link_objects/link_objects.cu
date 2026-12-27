// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/platform/platform.h"
#include "link_objects.h"

#include "../../../../src/cu/engine/analysis/golden_bands/golden_bands.h"
#include "../../../../src/cu/engine/runtime/radix_keys/radix_keys.h"
#include "relate_frames.h"
#include "track.h"

#define DAMP_DIMENSIONS 3u

static unsigned long long s_forest_placed = 0ULL;

static unsigned long long s_forest_retained = 0ULL;

static LinkCounts s_link_counts = {0};

const LinkCounts *link_counts(void)
{
    return &s_link_counts;
}

#define SETTLE_ROUNDS 64u

#define FOCUS_PASSES 8u

#define FOCUS_MEMBERS 4u

unsigned long long web_count(const TreeFrame *earlier, unsigned int object, const TreeFrame *later,
                             unsigned int candidate, const unsigned int *near_start, const unsigned int *nearby,
                             const unsigned int *later_near_start, const unsigned int *later_nearby, unsigned int *seen,
                             unsigned int mark)
{
    unsigned long long count_found = 0ULL;
    for (unsigned int member = earlier->member_start[object]; member < earlier->member_start[object + 1u]; member += 1u)
    {
        const unsigned int leaf = earlier->members[member];
        for (unsigned int near = near_start[leaf]; near < near_start[leaf + 1u]; near += 1u)
        {
            const unsigned int neighbor = nearby[near];
            const unsigned int outside = (unsigned int)(earlier->object_of[neighbor] != object);
            const unsigned int fresh = (unsigned int)(seen[neighbor] != mark);
            seen[neighbor] = (outside != 0u) ? mark : seen[neighbor];
            const int landing = ((outside != 0u) && (fresh != 0u)) ? earlier->forward[neighbor] : -1;
            if (landing < 0)
            {
                continue;
            }
            const unsigned int landed = (unsigned int)landing;
            unsigned int beside = 0u;
            for (unsigned int step = later_near_start[landed]; step <= later_near_start[landed + 1u]; step += 1u)
            {
                const unsigned int other = (step < later_near_start[landed + 1u]) ? later_nearby[step] : landed;
                beside |= (unsigned int)(later->object_of[other] == candidate);
            }
            count_found += (unsigned long long)(beside != 0u);
        }
    }
    return count_found;
}

static unsigned int arm_landing(const TreeFrame *tree, unsigned int object, const TreeFrame *beyond,
                                unsigned int by_band)
{
    if ((tree->arm_forward == EMBED_NULL) || (tree->arm_count == 0u) || (beyond == EMBED_NULL))
    {
        return 0xFFFFFFFFu;
    }
    unsigned long long widest = 0ULL;
    unsigned int landed = 0xFFFFFFFFu;
    for (unsigned int member = tree->member_start[object]; member < tree->member_start[object + 1u]; member += 1u)
    {
        const unsigned int leaf = tree->members[member];
        const int reached = tree->arm_forward[leaf];
        const unsigned long long voxels = band_or_count(by_band, tree->sizes[leaf]);
        landed = ((reached >= 0) && (voxels > widest)) ? beyond->object_of[(unsigned int)reached] : landed;
        widest = ((reached >= 0) && (voxels > widest)) ? voxels : widest;
    }
    return landed;
}

static unsigned int onward_of(const TreeFrame *later, unsigned int target)
{
    if ((later->link_start == EMBED_NULL) || (later->link_start[target + 1u] <= later->link_start[target]))
    {
        return 0xFFFFFFFFu;
    }
    return later->link_target[later->link_start[target]];
}

unsigned int focus_links(TreeFrame *frames, unsigned int frame_count, unsigned int by_band)
{
    unsigned int moved = 0u;
    for (unsigned int pass = 0u; pass < FOCUS_PASSES; pass += 1u)
    {
        unsigned int moving = 0u;
        for (unsigned int step = 0u; (step + 2u) < frame_count; step += 1u)
        {
            const unsigned int frame = ((pass & 1u) == 0u) ? step : (frame_count - 3u - step);
            TreeFrame *const tree = &frames[frame];
            const TreeFrame *const later = &frames[frame + 1u];
            const TreeFrame *const beyond = &frames[frame + 2u];
            if ((tree->pool_start == EMBED_NULL) || (tree->link_start == EMBED_NULL) ||
                (tree->arm_forward == EMBED_NULL))
            {
                continue;
            }
            for (unsigned int object = 0u; object < tree->object_count; object += 1u)
            {
                const unsigned int members = tree->member_start[object + 1u] - tree->member_start[object];
                if (members > FOCUS_MEMBERS)
                {
                    continue;
                }
                const unsigned int reached = arm_landing(tree, object, beyond, by_band);
                const unsigned int links = tree->link_start[object + 1u] - tree->link_start[object];
                const unsigned int taken = (links == 1u) ? tree->link_target[tree->link_start[object]] : 0xFFFFFFFFu;
                const unsigned int leads = (taken != 0xFFFFFFFFu) ? onward_of(later, taken) : 0xFFFFFFFFu;
                if ((reached == 0xFFFFFFFFu) || (leads == 0xFFFFFFFFu) || (reached == leads))
                {
                    continue;
                }
                unsigned int target_weight = 0u;
                for (unsigned int entry = tree->pool_start[object]; entry < tree->pool_start[object + 1u]; entry += 1u)
                {
                    target_weight = (tree->pool_target[entry] == taken) ? tree->pool_weight[entry] : target_weight;
                }
                unsigned int found = 0xFFFFFFFFu;
                unsigned int max = 0u;
                for (unsigned int entry = tree->pool_start[object]; entry < tree->pool_start[object + 1u]; entry += 1u)
                {
                    const unsigned int candidate = tree->pool_target[entry];
                    const unsigned int agrees = (unsigned int)(onward_of(later, candidate) == reached);
                    const unsigned int level = (unsigned int)((tree->pool_weight[entry] * 2u) >= target_weight);
                    const int ahead =
                        (agrees != 0u) && (level != 0u) && ((tree->pool_weight[entry] > max) || (found == 0xFFFFFFFFu));
                    max = (ahead != 0) ? tree->pool_weight[entry] : max;
                    found = (ahead != 0) ? candidate : found;
                }
                if ((found == 0xFFFFFFFFu) || (found == taken))
                {
                    continue;
                }
                tree->link_target[tree->link_start[object]] = found;
                moving += 1u;
            }
        }
        moved += moving;
        if (moving == 0u)
        {
            break;
        }
    }
    return moved;
}

static int settle_links(TreeFrame *earlier, const TreeFrame *later)
{
    const unsigned int objects = earlier->object_count;
    if ((earlier->pool_start == EMBED_NULL) || (earlier->link_start == EMBED_NULL))
    {
        return 1;
    }
    unsigned int *const object_entry =
        (unsigned int *)platform_cell_taken(((embed_word)objects + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const turned = (unsigned char *)platform_cell_cleared(
        (embed_word)earlier->pool_start[objects] + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const survivor =
        (unsigned int *)platform_cell_taken(((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const located = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    if ((object_entry == EMBED_NULL) || (turned == EMBED_NULL) || (survivor == EMBED_NULL) || (located == EMBED_NULL))
    {
        platform_cell_released(object_entry, platform_place_g_program_owner);
        platform_cell_released(turned, platform_place_g_program_owner);
        platform_cell_released(survivor, platform_place_g_program_owner);
        platform_cell_released(located, platform_place_g_program_owner);
        return 0;
    }
    for (unsigned int object = 0u; object < objects; object += 1u)
    {
        const unsigned int linked = (earlier->link_start[object + 1u] > earlier->link_start[object])
                                        ? earlier->link_target[earlier->link_start[object]]
                                        : 0xFFFFFFFFu;
        object_entry[object] = 0xFFFFFFFFu;
        for (unsigned int entry = earlier->pool_start[object]; entry < earlier->pool_start[object + 1u]; entry += 1u)
        {
            object_entry[object] = (earlier->pool_target[entry] == linked) ? entry : object_entry[object];
        }
    }
    unsigned int moving = 1u;
    for (unsigned int round = 0u; (round < SETTLE_ROUNDS) && (moving != 0u); round += 1u)
    {
        for (unsigned int target = 0u; target <= later->object_count; target += 1u)
        {
            survivor[target] = 0xFFFFFFFFu;
            located[target] = 0ULL;
        }
        for (unsigned int object = 0u; object < objects; object += 1u)
        {
            const unsigned int entry = object_entry[object];
            if (entry == 0xFFFFFFFFu)
            {
                continue;
            }
            unsigned long long second = 0ULL;
            for (unsigned int other = earlier->pool_start[object]; other < earlier->pool_start[object + 1u];
                 other += 1u)
            {
                const int open = (turned[other] == 0u) && (other != entry);
                second = ((open != 0) && ((unsigned long long)earlier->pool_weight[other] > second))
                             ? (unsigned long long)earlier->pool_weight[other]
                             : second;
            }
            const unsigned long long mine = (unsigned long long)earlier->pool_weight[entry];
            const unsigned long long delta = (mine > second) ? (mine - second) : 0ULL;
            const unsigned int target = earlier->pool_target[entry];
            const int ahead =
                (delta > located[target]) || ((delta == located[target]) && (survivor[target] == 0xFFFFFFFFu));
            located[target] = (ahead != 0) ? delta : located[target];
            survivor[target] = (ahead != 0) ? object : survivor[target];
        }
        moving = 0u;
        for (unsigned int object = 0u; object < objects; object += 1u)
        {
            const unsigned int entry = object_entry[object];
            if (entry == 0xFFFFFFFFu)
            {
                continue;
            }
            const unsigned int target = earlier->pool_target[entry];
            if (survivor[target] == object)
            {
                continue;
            }
            turned[entry] = 1u;
            unsigned int next = 0xFFFFFFFFu;
            unsigned long long max = 0ULL;
            for (unsigned int other = earlier->pool_start[object]; other < earlier->pool_start[object + 1u];
                 other += 1u)
            {
                const int open = (turned[other] == 0u);
                const int better =
                    (open != 0) && (((unsigned long long)earlier->pool_weight[other] > max) || (next == 0xFFFFFFFFu));
                max = (better != 0) ? (unsigned long long)earlier->pool_weight[other] : max;
                next = (better != 0) ? other : next;
            }
            object_entry[object] = (next != 0xFFFFFFFFu) ? next : entry;
            turned[entry] = (next != 0xFFFFFFFFu) ? 1u : 0u;
            moving += (unsigned int)(next != 0xFFFFFFFFu);
        }
    }
    unsigned int written = 0u;
    for (unsigned int object = 0u; object < objects; object += 1u)
    {
        const unsigned int entry = object_entry[object];
        earlier->link_target[written] = (entry != 0xFFFFFFFFu) ? earlier->pool_target[entry] : 0u;
        written += (unsigned int)(entry != 0xFFFFFFFFu);
        earlier->link_start[object + 1u] = written;
    }
    platform_cell_released(object_entry, platform_place_g_program_owner);
    platform_cell_released(turned, platform_place_g_program_owner);
    platform_cell_released(survivor, platform_place_g_program_owner);
    platform_cell_released(located, platform_place_g_program_owner);
    return 1;
}

int link_objects_unbound(TreeFrame *earlier, const TreeFrame *later, const TreeFrame *before, const TreeFrame *after,
                         const TreeRules *rules)
{
    const unsigned int objects = earlier->object_count;
    const embed_word capacity = (embed_word)earlier->triple_count + (embed_word)earlier->leaf_count + 1u;
    unsigned int *const pool =
        (unsigned int *)platform_cell_taken(((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const cost = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned long long *const weight = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned long long *const under = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const stamp =
        (unsigned int *)platform_cell_cleared((embed_word)later->object_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const place =
        (unsigned int *)platform_cell_cleared((embed_word)later->object_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const votes =
        (rules->vote != 0) ? (unsigned long long *)platform_cell_taken(
                                 ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long),
                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                           : EMBED_NULL;
    unsigned long long *const target_voxels = (unsigned long long *)platform_cell_cleared(
        (embed_word)later->object_count + 1u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    for (unsigned int leaf = 0u; (target_voxels != EMBED_NULL) && (leaf < later->leaf_count); leaf += 1u)
    {
        target_voxels[later->object_of[leaf]] += (unsigned long long)later->sizes[leaf];
    }
    unsigned int *near_start = EMBED_NULL;
    unsigned int *nearby = EMBED_NULL;
    unsigned int *later_near_start = EMBED_NULL;
    unsigned int *later_nearby = EMBED_NULL;
    unsigned int *seen = EMBED_NULL;
    unsigned int mark = 0u;
    if (rules->web != 0)
    {
        const int joined = (frame_contacts(earlier, &near_start, &nearby) != 0) &&
                           (frame_contacts(later, &later_near_start, &later_nearby) != 0);
        seen = (unsigned int *)platform_cell_cleared((embed_word)earlier->leaf_count + 2u, EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((joined == 0) || (seen == EMBED_NULL))
        {
            platform_cell_released(near_start, platform_place_g_program_owner);
            platform_cell_released(nearby, platform_place_g_program_owner);
            platform_cell_released(later_near_start, platform_place_g_program_owner);
            platform_cell_released(later_nearby, platform_place_g_program_owner);
            platform_cell_released(seen, platform_place_g_program_owner);
            near_start = EMBED_NULL;
            nearby = EMBED_NULL;
            later_near_start = EMBED_NULL;
            later_nearby = EMBED_NULL;
            seen = EMBED_NULL;
        }
    }
    // The links and the pool last past this call with the frame, until the frame goes back. No call below the caller
    // holds that life: the persistent tier
    earlier->link_start = (unsigned int *)platform_cell_cleared(
        (embed_word)objects + 2u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->link_target = (unsigned int *)platform_cell_taken(
        capacity * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((pool == EMBED_NULL) || (cost == EMBED_NULL) || (weight == EMBED_NULL) || (under == EMBED_NULL) ||
        (stamp == EMBED_NULL) || (place == EMBED_NULL) || (target_voxels == EMBED_NULL) ||
        (earlier->link_start == EMBED_NULL) || (earlier->link_target == EMBED_NULL))
    {
        platform_cell_released(pool, platform_place_g_program_owner);
        platform_cell_released(cost, platform_place_g_program_owner);
        platform_cell_released(weight, platform_place_g_program_owner);
        platform_cell_released(under, platform_place_g_program_owner);
        platform_cell_released(stamp, platform_place_g_program_owner);
        platform_cell_released(place, platform_place_g_program_owner);
        platform_cell_released(target_voxels, platform_place_g_program_owner);
        platform_cell_released(votes, platform_place_g_program_owner);
        platform_cell_released(near_start, platform_place_g_program_owner);
        platform_cell_released(nearby, platform_place_g_program_owner);
        platform_cell_released(later_near_start, platform_place_g_program_owner);
        platform_cell_released(later_nearby, platform_place_g_program_owner);
        platform_cell_released(seen, platform_place_g_program_owner);
        return 0;
    }
    earlier->pool_start = (unsigned int *)platform_cell_cleared(
        (embed_word)objects + 2u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->pool_target = (unsigned int *)platform_cell_taken(
        capacity * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->pool_weight = (unsigned int *)platform_cell_taken(
        capacity * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->pool_cost = (unsigned long long *)platform_cell_taken(
        capacity * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((earlier->pool_start == EMBED_NULL) || (earlier->pool_target == EMBED_NULL) ||
        (earlier->pool_weight == EMBED_NULL) || (earlier->pool_cost == EMBED_NULL))
    {
        platform_cell_released(earlier->pool_start, platform_place_g_program_owner);
        platform_cell_released(earlier->pool_target, platform_place_g_program_owner);
        platform_cell_released(earlier->pool_weight, platform_place_g_program_owner);
        platform_cell_released(earlier->pool_cost, platform_place_g_program_owner);
        earlier->pool_start = EMBED_NULL;
        earlier->pool_target = EMBED_NULL;
        earlier->pool_weight = EMBED_NULL;
        earlier->pool_cost = EMBED_NULL;
    }
    unsigned int *level = EMBED_NULL;
    if ((rules->damp != 0) && (earlier->forward_lag != EMBED_NULL) && (earlier->leaf_count != 0u))
    {
        level = (unsigned int *)platform_cell_cleared((embed_word)earlier->leaf_count + 2u, EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    }
    unsigned int *spectrum = (level != EMBED_NULL)
                                 ? (unsigned int *)platform_cell_cleared(
                                       (embed_word)DAMP_DIMENSIONS * DAMP_BANDS, EMBED_SIZEOF(unsigned int),
                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                 : EMBED_NULL;
    unsigned int *gain = (spectrum != EMBED_NULL)
                             ? (unsigned int *)platform_cell_cleared(
                                   ((embed_word)earlier->leaf_count + 2u) * DAMP_DIMENSIONS, EMBED_SIZEOF(unsigned int),
                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                             : EMBED_NULL;
    if (gain != EMBED_NULL)
    {
        unsigned long long spread[DAMP_DIMENSIONS] = {0ULL, 0ULL, 0ULL};
        const unsigned long long counted = (unsigned long long)earlier->leaf_count;
        for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
        {
            const int *const own = &earlier->forward_lag[3u * leaf];
            for (unsigned int axis = 0u; axis < DAMP_DIMENSIONS; axis += 1u)
            {
                const int apart = own[axis] - earlier->lag_to_next[axis];
                const unsigned long long far = (unsigned long long)((apart < 0) ? -apart : apart);
                spread[axis] += far;
                spectrum[(axis * DAMP_BANDS) + band_of(far)] += 1u;
            }
        }
        const unsigned int near_band = band_of(counted);
        for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
        {
            const int *const own = &earlier->forward_lag[3u * leaf];
            unsigned int out = 0u;
            for (unsigned int axis = 0u; axis < DAMP_DIMENSIONS; axis += 1u)
            {
                const int apart = own[axis] - earlier->lag_to_next[axis];
                const unsigned long long far = (unsigned long long)((apart < 0) ? -apart : apart);
                const unsigned int far_band = band_of((unsigned long long)spectrum[(axis * DAMP_BANDS) + band_of(far)]);
                gain[(leaf * DAMP_DIMENSIONS) + axis] = (near_band > far_band) ? (near_band - far_band) : 0u;
                out += (unsigned int)((far * counted) > (spread[axis] * DAMP_DEVIATIONS));
            }
            level[leaf] = (out != 0u) ? 1u : 0u;
            s_link_counts.damp_leaves += (unsigned long long)(out != 0u);
        }
    }
    unsigned int written = 0u;
    unsigned int gathered = 0u;
    for (unsigned int object = 0u; object < objects; object += 1u)
    {
        unsigned int filled = 0u;
        for (unsigned int member = earlier->member_start[object]; member < earlier->member_start[object + 1u];
             member += 1u)
        {
            const unsigned int leaf = earlier->members[member];
            const unsigned int first = (earlier->triple_start != EMBED_NULL) ? earlier->triple_start[leaf] : 0u;
            const unsigned int last = (earlier->triple_start != EMBED_NULL) ? earlier->triple_start[leaf + 1u] : 0u;
            for (unsigned int pair = first; pair <= last; pair += 1u)
            {
                const unsigned int quieter = (level != EMBED_NULL) ? level[leaf] : 0u;
                const int landing = ((earlier->forward != EMBED_NULL) && (quieter == 0u)) ? earlier->forward[leaf] : -1;
                s_link_counts.damp_landings +=
                    (unsigned long long)((pair == last) && (quieter != 0u) && (earlier->forward != EMBED_NULL) &&
                                         (earlier->forward[leaf] >= 0));
                const int met = (pair < last) ? (int)earlier->triple_after[pair] : landing;
                if (met < 0)
                {
                    continue;
                }
                const unsigned int other = (unsigned int)met;
                const unsigned int target = later->object_of[other];
                const unsigned int fresh = (unsigned int)(stamp[target] != (object + 1u));
                pool[filled] = target;
                place[target] = (fresh != 0u) ? filled : place[target];
                filled += fresh;
                stamp[target] = object + 1u;
                weight[place[target]] = (fresh != 0u) ? 0ULL : weight[place[target]];
                cost[place[target]] = (fresh != 0u) ? 0xFFFFFFFFFFFFFFFFULL : cost[place[target]];
                const unsigned int *const meeting =
                    (earlier->triple_still != EMBED_NULL) ? earlier->triple_still : earlier->triple_shared;
                weight[place[target]] += (pair < last) ? ((unsigned long long)meeting[pair] >> quieter) : 0ULL;
                const unsigned long long apart =
                    leaf_disagreement(earlier, leaf, later, other,
                                      (gain != EMBED_NULL) ? &gain[(embed_word)leaf * DAMP_DIMENSIONS] : EMBED_NULL);
                cost[place[target]] = (apart < cost[place[target]]) ? apart : cost[place[target]];
            }
        }
        unsigned long long source_voxels = 0ULL;
        for (unsigned int member = earlier->member_start[object]; member < earlier->member_start[object + 1u];
             member += 1u)
        {
            source_voxels += (unsigned long long)earlier->sizes[earlier->members[member]];
        }
        for (unsigned int entry = 0u; (rules->share != 0) && (entry < filled); entry += 1u)
        {
            under[entry] = (source_voxels + target_voxels[pool[entry]]) - weight[entry];
        }
        for (unsigned int entry = 0u; (votes != EMBED_NULL) && (entry < filled); entry += 1u)
        {
            votes[entry] = 0ULL;
        }
        for (unsigned int member = earlier->member_start[object];
             (votes != EMBED_NULL) && (member < earlier->member_start[object + 1u]); member += 1u)
        {
            const unsigned int leaf = earlier->members[member];
            const int landing = (earlier->forward != EMBED_NULL) ? earlier->forward[leaf] : -1;
            const unsigned int target = (landing >= 0) ? later->object_of[(unsigned int)landing] : 0u;
            const unsigned int known = (unsigned int)((landing >= 0) && (stamp[target] == (object + 1u)));
            votes[place[target]] += (known != 0u) ? 1ULL : 0ULL;
        }
        unsigned int leader = 0u;
        for (unsigned int entry = 1u; entry < filled; entry += 1u)
        {
            const int carried = (rules->share != 0)
                                    ? ((weight[entry] * under[leader]) > (weight[leader] * under[entry]))
                                    : (weight[entry] > weight[leader]);
            const int ahead = (votes != EMBED_NULL) ? ((votes[entry] > votes[leader]) ||
                                                       ((votes[entry] == votes[leader]) && (carried != 0)))
                                                    : carried;
            leader = (ahead != 0) ? entry : leader;
        }
        unsigned int company = 0u;
        for (unsigned int entry = 0u; (near_start != EMBED_NULL) && (entry < filled); entry += 1u)
        {
            const int same = ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[leader] >> LINK_MAGNITUDE_BITS));
            const int close = ((weight[entry] * 2ULL) >= weight[leader]);
            company += (unsigned int)((same != 0) && (close != 0) && (entry != leader));
        }
        const unsigned int members = earlier->member_start[object + 1u] - earlier->member_start[object];
        const int queries_web = (near_start != EMBED_NULL) && (company != 0u) && (members <= WEB_MEMBERS);
        s_link_counts.web_queried += (unsigned long long)(queries_web != 0);
        s_link_counts.web_capped +=
            (unsigned long long)((near_start != EMBED_NULL) && (company != 0u) && (members > WEB_MEMBERS));
        unsigned int followed = leader;
        unsigned long long max = 0ULL;
        if (queries_web != 0)
        {
            mark += 1u;
            max = web_count(earlier, object, later, pool[leader], near_start, nearby, later_near_start, later_nearby,
                            seen, mark);
        }
        for (unsigned int entry = 0u; (queries_web != 0) && (entry < filled); entry += 1u)
        {
            const int same = ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[leader] >> LINK_MAGNITUDE_BITS));
            const int close = ((weight[entry] * 2ULL) >= weight[leader]);
            if ((same == 0) || (close == 0) || (entry == leader))
            {
                continue;
            }
            mark += 1u;
            const unsigned long long web_found = web_count(earlier, object, later, pool[entry], near_start, nearby,
                                                           later_near_start, later_nearby, seen, mark);
            followed = (web_found > max) ? entry : followed;
            max = (web_found > max) ? web_found : max;
        }
        s_link_counts.web_moved += (unsigned long long)((queries_web != 0) && (followed != leader));
        leader = (queries_web != 0) ? followed : leader;
        unsigned int contested = 0u;
        for (unsigned int entry = 0u; (rules->arc != 0) && (entry < filled); entry += 1u)
        {
            const int same = ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[leader] >> LINK_MAGNITUDE_BITS));
            const int level = ((weight[entry] * 2ULL) >= weight[leader]);
            contested += (unsigned int)((same != 0) && (level != 0) && (entry != leader));
        }
        unsigned int champion = leader;
        unsigned int inside = 0u;
        for (unsigned int entry = 0u; (contested != 0u) && (entry < filled); entry += 1u)
        {
            const int same = ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[leader] >> LINK_MAGNITUDE_BITS));
            const unsigned long long bend = (same != 0) ? track_bend(before, earlier, object, later, pool[entry], after,
                                                                     (unsigned int)rules->mass_band)
                                                        : 0xFFFFFFFFFFFFFFFFULL;
            const unsigned int walled = (unsigned int)(bend > 0xFFFFFULL);
            const unsigned long long capacity = source_voxels * source_voxels * 64ULL;
            const int bend_fits = (walled == 0u) && ((bend * bend * bend) <= capacity);
            const int ahead = (same != 0) && (bend_fits != 0) && (inside == 0u);
            champion = (ahead != 0) ? entry : champion;
            inside += (unsigned int)((same != 0) && (bend_fits != 0));
            cost[entry] = ((same != 0) && (bend_fits != 0))
                              ? ((cost[entry] & ~LINK_MAGNITUDE_MASK) | (bend & LINK_MAGNITUDE_MASK))
                              : cost[entry];
        }
        const unsigned long long leader_bend =
            (contested != 0u)
                ? track_bend(before, earlier, object, later, pool[leader], after, (unsigned int)rules->mass_band)
                : 0ULL;
        const int leader_fits = (leader_bend <= 0xFFFFULL) &&
                                ((leader_bend * leader_bend * leader_bend) <= (source_voxels * source_voxels * 64ULL));
        const unsigned int winner = ((contested != 0u) && (leader_fits == 0) && (inside != 0u)) ? champion : leader;
        unsigned long long best = 0xFFFFFFFFFFFFFFFFULL;
        for (unsigned int entry = 0u; entry < filled; entry += 1u)
        {
            const int level =
                (contested != 0u)
                    ? ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[winner] >> LINK_MAGNITUDE_BITS))
                    : ((rules->share != 0) ? ((weight[entry] * under[winner]) == (weight[winner] * under[entry]))
                                           : (weight[entry] == weight[winner]));
            best = ((level != 0) && (cost[entry] < best)) ? cost[entry] : best;
        }
        unsigned long long crowned = 0ULL;
        for (unsigned int entry = 0u; entry < filled; entry += 1u)
        {
            const int level =
                (contested != 0u)
                    ? ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[winner] >> LINK_MAGNITUDE_BITS))
                    : ((rules->share != 0) ? ((weight[entry] * under[winner]) == (weight[winner] * under[entry]))
                                           : (weight[entry] == weight[winner]));
            crowned = ((level != 0) && (cost[entry] == best) && (weight[entry] > crowned)) ? weight[entry] : crowned;
        }
        unsigned int web_found = 0u;
        for (unsigned int entry = 0u; entry < filled; entry += 1u)
        {
            const int level =
                (contested != 0u)
                    ? ((cost[entry] >> LINK_MAGNITUDE_BITS) == (cost[winner] >> LINK_MAGNITUDE_BITS))
                    : ((rules->share != 0) ? ((weight[entry] * under[winner]) == (weight[winner] * under[entry]))
                                           : (weight[entry] == weight[winner]));
            earlier->link_target[written + web_found] = pool[entry];
            web_found += (unsigned int)((level != 0) && (cost[entry] == best) && (weight[entry] == crowned));
        }
        earlier->link_start[object + 1u] = web_found;
        written += web_found;
        for (unsigned int entry = 0u; (earlier->pool_target != EMBED_NULL) && (entry < filled); entry += 1u)
        {
            earlier->pool_target[gathered + entry] = pool[entry];
            earlier->pool_weight[gathered + entry] = (unsigned int)weight[entry];
            earlier->pool_cost[gathered + entry] = cost[entry];
        }
        gathered += (earlier->pool_target != EMBED_NULL) ? filled : 0u;
        earlier->pool_start[object + 1u] = gathered;
    }
    for (unsigned int object = 0u; object < objects; object += 1u)
    {
        earlier->link_start[object + 1u] += earlier->link_start[object];
    }
    if ((rules->mutual != 0) && (earlier->pool_start != EMBED_NULL) && (later->backward != EMBED_NULL) &&
        (later->member_start != EMBED_NULL))
    {
        unsigned int *const chooses =
            (unsigned int *)platform_cell_taken(((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned long long *const reached =
            (unsigned long long *)platform_cell_cleared((embed_word)objects + 2u, EMBED_SIZEOF(unsigned long long),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *const claimed = (unsigned char *)platform_cell_cleared(
            (embed_word)later->object_count + 2u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((chooses != EMBED_NULL) && (reached != EMBED_NULL) && (claimed != EMBED_NULL))
        {
            for (unsigned int target = 0u; target < later->object_count; target += 1u)
            {
                const unsigned int first = later->member_start[target];
                const unsigned int last = later->member_start[target + 1u];
                for (unsigned int member = first; member < last; member += 1u)
                {
                    const int back = later->backward[later->members[member]];
                    const unsigned int where = (back >= 0) ? earlier->object_of[(unsigned int)back] : objects;
                    reached[where] += (unsigned long long)later->sizes[later->members[member]];
                }
                unsigned int best = 0xFFFFFFFFu;
                unsigned long long max = 0ULL;
                for (unsigned int member = first; member < last; member += 1u)
                {
                    const int back = later->backward[later->members[member]];
                    const unsigned int where = (back >= 0) ? earlier->object_of[(unsigned int)back] : objects;
                    const int ahead = (back >= 0) && (reached[where] > max);
                    max = (ahead != 0) ? reached[where] : max;
                    best = (ahead != 0) ? where : best;
                }
                for (unsigned int member = first; member < last; member += 1u)
                {
                    const int back = later->backward[later->members[member]];
                    reached[(back >= 0) ? earlier->object_of[(unsigned int)back] : objects] = 0ULL;
                }
                chooses[target] = best;
            }
            for (unsigned int own = 0u; own < objects; own += 1u)
            {
                unsigned int survivors = 0u;
                for (unsigned int entry = earlier->pool_start[own]; entry < earlier->pool_start[own + 1u]; entry += 1u)
                {
                    survivors += (unsigned int)(chooses[earlier->pool_target[entry]] == own);
                }
                s_link_counts.mutual_alone += (unsigned long long)(survivors == 1u);
                s_link_counts.mutual_split += (unsigned long long)(survivors > 1u);
                s_link_counts.mutual_empty += (unsigned long long)(survivors == 0u);
            }
            unsigned int moving = 1u;
            while (moving != 0u)
            {
                moving = 0u;
                for (unsigned int own = 0u; own < objects; own += 1u)
                {
                    const unsigned int links = earlier->link_start[own + 1u] - earlier->link_start[own];
                    unsigned int survivors = 0u;
                    unsigned int only = 0xFFFFFFFFu;
                    for (unsigned int entry = earlier->pool_start[own];
                         (links == 1u) && (entry < earlier->pool_start[own + 1u]); entry += 1u)
                    {
                        const unsigned int candidate = earlier->pool_target[entry];
                        const unsigned int lives =
                            (unsigned int)((chooses[candidate] == own) && (claimed[candidate] == 0u));
                        survivors += lives;
                        only = (lives != 0u) ? candidate : only;
                    }
                    const unsigned int at = earlier->link_start[own];
                    const unsigned int taken = (links == 1u) ? earlier->link_target[at] : 0xFFFFFFFFu;
                    const unsigned int settles = (unsigned int)((links == 1u) && (survivors == 1u));
                    const unsigned int changes = (unsigned int)((settles != 0u) && (only != taken));
                    earlier->link_target[(links == 1u) ? at : 0u] =
                        (settles != 0u) ? only : ((links == 1u) ? taken : earlier->link_target[0u]);
                    claimed[(settles != 0u) ? only : later->object_count] =
                        (settles != 0u) ? 1u : claimed[later->object_count];
                    s_link_counts.mutual_moved += (unsigned long long)changes;
                    moving += changes;
                }
            }
        }
        platform_cell_released(chooses, platform_place_g_program_owner);
        platform_cell_released(reached, platform_place_g_program_owner);
        platform_cell_released(claimed, platform_place_g_program_owner);
    }
    if ((rules->forest != 0) && (earlier->pool_start != EMBED_NULL) && (earlier->link_start != EMBED_NULL))
    {
        const unsigned int capacity = earlier->pool_start[objects];
        unsigned long long *const order =
            (unsigned long long *)platform_cell_taken(((embed_word)capacity + 1u) * EMBED_SIZEOF(unsigned long long),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *const taken = (unsigned char *)platform_cell_cleared(
            (embed_word)later->object_count + 2u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *const settled = (unsigned char *)platform_cell_cleared(
            (embed_word)objects + 2u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((order != EMBED_NULL) && (taken != EMBED_NULL) && (settled != EMBED_NULL))
        {
            unsigned int order_count = 0u;
            for (unsigned int own = 0u; own < objects; own += 1u)
            {
                for (unsigned int entry = earlier->pool_start[own]; entry < earlier->pool_start[own + 1u]; entry += 1u)
                {
                    const unsigned long long strength = (unsigned long long)earlier->pool_weight[entry];
                    order[order_count] = (strength << 32u) | (unsigned long long)entry;
                    order_count += 1u;
                }
            }
            radix_sort_keys(order, order_count);
            for (unsigned int at = order_count; at > 0u; at -= 1u)
            {
                const unsigned int entry = (unsigned int)(order[at - 1u] & 0xFFFFFFFFULL);
                const unsigned int candidate = earlier->pool_target[entry];
                unsigned int own = 0u;
                unsigned int low = 0u;
                unsigned int high = objects;
                while ((high - low) > 1u)
                {
                    const unsigned int middle = low + ((high - low) / 2u);
                    low = (earlier->pool_start[middle] <= entry) ? middle : low;
                    high = (earlier->pool_start[middle] <= entry) ? high : middle;
                }
                own = low;
                const unsigned int links = earlier->link_start[own + 1u] - earlier->link_start[own];
                const unsigned int free_pair =
                    (unsigned int)((links == 1u) && (settled[own] == 0u) && (taken[candidate] == 0u));
                earlier->link_target[(links == 1u) ? earlier->link_start[own] : 0u] =
                    (free_pair != 0u) ? candidate : earlier->link_target[(links == 1u) ? earlier->link_start[own] : 0u];
                settled[own] = (free_pair != 0u) ? 1u : settled[own];
                taken[candidate] = (free_pair != 0u) ? 1u : taken[candidate];
                s_forest_placed += (unsigned long long)(free_pair != 0u);
            }
            for (unsigned int own = 0u; own < objects; own += 1u)
            {
                const unsigned int links = earlier->link_start[own + 1u] - earlier->link_start[own];
                s_forest_retained += (unsigned long long)((links == 1u) && (settled[own] == 0u));
            }
        }
        platform_cell_released(order, platform_place_g_program_owner);
        platform_cell_released(taken, platform_place_g_program_owner);
        platform_cell_released(settled, platform_place_g_program_owner);
    }
    const int settled = (rules->settle != 0) ? settle_links(earlier, later) : 1;
    platform_cell_released(pool, platform_place_g_program_owner);
    platform_cell_released(cost, platform_place_g_program_owner);
    platform_cell_released(weight, platform_place_g_program_owner);
    platform_cell_released(under, platform_place_g_program_owner);
    platform_cell_released(stamp, platform_place_g_program_owner);
    platform_cell_released(place, platform_place_g_program_owner);
    platform_cell_released(target_voxels, platform_place_g_program_owner);
    platform_cell_released(votes, platform_place_g_program_owner);
    platform_cell_released(near_start, platform_place_g_program_owner);
    platform_cell_released(nearby, platform_place_g_program_owner);
    platform_cell_released(later_near_start, platform_place_g_program_owner);
    platform_cell_released(later_nearby, platform_place_g_program_owner);
    platform_cell_released(seen, platform_place_g_program_owner);
    platform_cell_released(level, platform_place_g_program_owner);
    platform_cell_released(spectrum, platform_place_g_program_owner);
    platform_cell_released(gain, platform_place_g_program_owner);
    return settled;
}

int link_objects(TreeFrame *earlier, const TreeFrame *later, const TreeRules *rules)
{
    unsigned long long *const candidate = (unsigned long long *)platform_cell_taken(
        ((embed_word)earlier->leaf_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned long long *const confirmed = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->leaf_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const incoming =
        (unsigned int *)platform_cell_cleared((embed_word)later->object_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // The links last past this call with the frame, until the frame goes back. No call below the caller holds that
    // life: the persistent tier
    earlier->link_start =
        (unsigned int *)platform_cell_cleared((embed_word)earlier->object_count + 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->link_target =
        (unsigned int *)platform_cell_taken(((embed_word)earlier->leaf_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned int *const mutual =
        (unsigned int *)platform_cell_taken(((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const weight = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned long long *const under = (unsigned long long *)platform_cell_taken(
        ((embed_word)later->object_count + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    if ((candidate == EMBED_NULL) || (confirmed == EMBED_NULL) || (incoming == EMBED_NULL) ||
        (earlier->link_start == EMBED_NULL) || (earlier->link_target == EMBED_NULL) || (mutual == EMBED_NULL) ||
        (weight == EMBED_NULL) || (under == EMBED_NULL))
    {
        platform_cell_released(candidate, platform_place_g_program_owner);
        platform_cell_released(confirmed, platform_place_g_program_owner);
        platform_cell_released(incoming, platform_place_g_program_owner);
        platform_cell_released(mutual, platform_place_g_program_owner);
        platform_cell_released(weight, platform_place_g_program_owner);
        platform_cell_released(under, platform_place_g_program_owner);
        return 0;
    }
    unsigned int candidates = 0u;
    for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
    {
        if (earlier->forward[leaf] >= 0)
        {
            candidate[candidates] = ((unsigned long long)earlier->object_of[leaf] << 32u) |
                                    later->object_of[(unsigned int)earlier->forward[leaf]];
            candidates += 1u;
        }
    }
    candidates = engine_sort_unique(candidate, candidates);
    unsigned int confirmations = 0u;
    for (unsigned int leaf = 0u; leaf < later->leaf_count; leaf += 1u)
    {
        if (later->backward[leaf] >= 0)
        {
            confirmed[confirmations] = ((unsigned long long)later->object_of[leaf] << 32u) |
                                       earlier->object_of[(unsigned int)later->backward[leaf]];
            confirmations += 1u;
        }
    }
    confirmations = engine_sort_unique(confirmed, confirmations);
    for (unsigned int position = 0u; position < candidates; position += 1u)
    {
        incoming[(unsigned int)(candidate[position] & 0xFFFFFFFFULL)] += 1u;
    }

    unsigned int written = 0u;
    unsigned int position = 0u;
    while (position < candidates)
    {
        const unsigned int source = (unsigned int)(candidate[position] >> 32u);
        unsigned int end = position;
        while ((end < candidates) && ((unsigned int)(candidate[end] >> 32u) == source))
        {
            end += 1u;
        }
        unsigned int mutual_count = 0u;
        for (unsigned int entry = position; entry < end; entry += 1u)
        {
            const unsigned int target = (unsigned int)(candidate[entry] & 0xFFFFFFFFULL);
            int retain = (rules->forward_only != 0);
            if (retain == 0)
            {
                const unsigned long long sought = ((unsigned long long)target << 32u) | source;
                const void *const found = platform_sorted_found(&sought, confirmed, confirmations,
                                                                EMBED_SIZEOF(unsigned long long), engine_order_keys);
                retain = (found != EMBED_NULL);
                if ((retain == 0) && (rules->merge_target != 0))
                {
                    retain = (incoming[target] >= 2u);
                }
            }
            if (retain != 0)
            {
                mutual[mutual_count] = target;
                mutual_count += 1u;
            }
        }
        if ((rules->pick != 0) && (mutual_count >= 2u))
        {
            for (unsigned int entry = 0u; entry < mutual_count; entry += 1u)
            {
                weight[entry] = 0ULL;
            }
            unsigned long long source_voxels = 0ULL;
            for (unsigned int member = earlier->member_start[source]; member < earlier->member_start[source + 1u];
                 member += 1u)
            {
                source_voxels += (unsigned long long)earlier->sizes[earlier->members[member]];
            }
            for (unsigned int member = earlier->member_start[source]; member < earlier->member_start[source + 1u];
                 member += 1u)
            {
                const unsigned int leaf = earlier->members[member];
                for (unsigned int pair = earlier->triple_start[leaf]; pair < earlier->triple_start[leaf + 1u];
                     pair += 1u)
                {
                    const unsigned int after_object = later->object_of[earlier->triple_after[pair]];
                    for (unsigned int entry = 0u; entry < mutual_count; entry += 1u)
                    {
                        if (mutual[entry] == after_object)
                        {
                            weight[entry] += earlier->triple_shared[pair];
                            break;
                        }
                    }
                }
            }
            for (unsigned int entry = 0u; (rules->share != 0) && (entry < mutual_count); entry += 1u)
            {
                unsigned long long target_voxels = 0ULL;
                for (unsigned int member = later->member_start[mutual[entry]];
                     member < later->member_start[mutual[entry] + 1u]; member += 1u)
                {
                    target_voxels += (unsigned long long)later->sizes[later->members[member]];
                }
                under[entry] = (source_voxels + target_voxels) - weight[entry];
            }
            unsigned int leader = 0u;
            for (unsigned int entry = 1u; entry < mutual_count; entry += 1u)
            {
                const int ahead = (rules->share != 0)
                                      ? ((weight[entry] * under[leader]) > (weight[leader] * under[entry]))
                                      : (weight[entry] > weight[leader]);
                leader = (ahead != 0) ? entry : leader;
            }
            if (weight[leader] > 0ULL)
            {
                unsigned int narrowed = 0u;
                for (unsigned int entry = 0u; entry < mutual_count; entry += 1u)
                {
                    const int level = (rules->share != 0)
                                          ? ((weight[entry] * under[leader]) == (weight[leader] * under[entry]))
                                          : (weight[entry] == weight[leader]);
                    mutual[narrowed] = mutual[entry];
                    narrowed += (unsigned int)(level != 0);
                }
                mutual_count = narrowed;
            }
        }
        for (unsigned int entry = 0u; entry < mutual_count; entry += 1u)
        {
            earlier->link_target[written] = mutual[entry];
            written += 1u;
        }
        earlier->link_start[source + 1u] = mutual_count;
        position = end;
    }
    for (unsigned int object = 0u; object < earlier->object_count; object += 1u)
    {
        earlier->link_start[object + 1u] += earlier->link_start[object];
    }
    platform_cell_released(candidate, platform_place_g_program_owner);
    platform_cell_released(confirmed, platform_place_g_program_owner);
    platform_cell_released(incoming, platform_place_g_program_owner);
    platform_cell_released(mutual, platform_place_g_program_owner);
    platform_cell_released(weight, platform_place_g_program_owner);
    platform_cell_released(under, platform_place_g_program_owner);
    return 1;
}
