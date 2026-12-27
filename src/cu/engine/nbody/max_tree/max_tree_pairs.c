// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_pairs.c: pairs and overlap sums
#include "../../../../../includes/platform/platform.h"
#include "max_tree_internal.h"
#include "memoria_operor/memoria_operor.h"

unsigned int max_tree_probe_partition(const unsigned int *sorted, const unsigned int *own_level,
                                      const unsigned int *joined, unsigned int probe_count, unsigned int level,
                                      unsigned int *part)
{
    if ((sorted == EMBED_NULL) || (own_level == EMBED_NULL) || (part == EMBED_NULL) ||
        ((probe_count > 1u) && (joined == EMBED_NULL)))
    {
        return 0u;
    }
    unsigned int parts = 0u;
    int open = 0;
    for (unsigned int at = 0u; at < probe_count; at += 1u)
    {
        const unsigned int probe = sorted[at];
        if ((at > 0u) && (joined[at - 1u] < level))
        {
            open = 0;
        }
        if ((own_level[probe] == 0u) || (own_level[probe] < level))
        {
            part[probe] = MAX_TREE_ABSENT;
            open = 0;
            continue;
        }
        if (open == 0)
        {
            open = 1;
            parts += 1u;
        }
        part[probe] = parts - 1u;
    }
    return parts;
}

void max_tree_pairs_release(MaxTreePairs *pairs)
{
    if (pairs == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(pairs->earlier, platform_place_g_program_owner);
    platform_cell_released(pairs->later, platform_place_g_program_owner);
    platform_cell_released(pairs->voxels, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pairs, .bytes = EMBED_SIZEOF(*pairs), .val = 0);
}

long max_tree_pairs(const MaxTreePairsRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const MaxTreeNodes *const earlier = request->earlier;
    const MaxTreeNodes *const later = request->later;
    MaxTreePairs *const pairs = request->pairs;
    if (!MAX_TREE_HOST_CHECK((earlier != EMBED_NULL) && (later != EMBED_NULL) && (pairs != EMBED_NULL) &&
                                 (earlier->own != EMBED_NULL) && (later->own != EMBED_NULL),
                             request, error, ENGINE_ERROR_REQUEST) ||
        !MAX_TREE_HOST_CHECK((earlier->depth == later->depth) && (earlier->height == later->height) &&
                                 (earlier->width == later->width) && (earlier->voxels == later->voxels),
                             later, error, ENGINE_ERROR_REQUEST))
    {
        return MAX_TREE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pairs, .bytes = EMBED_SIZEOF(*pairs), .val = 0);
    const embed_word voxels = earlier->voxels;
    const embed_word plane = (embed_word)earlier->height * earlier->width;
    unsigned long long *const keys = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((voxels + 1u) * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (!MAX_TREE_HOST_CHECK(keys != EMBED_NULL, request, error, ENGINE_ERROR_RESOURCE))
    {
        return MAX_TREE_ERROR;
    }
    embed_word found = 0u;
    for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
    {
        const unsigned int from = earlier->own[voxel];
        if (from == MAX_TREE_ABSENT)
        {
            continue;
        }
        // each coordinate is below its extent, far under 2^63, and the lag is an int
        const long long z = (long long)(voxel / plane) + request->lag[0];
        const long long y = (long long)((voxel % plane) / earlier->width) + request->lag[1];
        const long long x = (long long)((voxel % plane) % earlier->width) + request->lag[2];
        if ((z < 0) || (z >= (long long)earlier->depth) || (y < 0) || (y >= (long long)earlier->height) || (x < 0) ||
            (x >= (long long)earlier->width))
        {
            continue;
        }
        // the target lies inside the extent: its index is below the voxel count
        const embed_word target =
            (embed_word)((((z * (long long)earlier->height) + y) * (long long)earlier->width) + x);
        const unsigned int to = later->own[target];
        if (to == MAX_TREE_ABSENT)
        {
            continue;
        }
        keys[found] = ((unsigned long long)from << 32u) | to;
        found += 1u;
    }
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(found) * (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = found, .order = max_tree_key_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    unsigned int distinct = 0u;
    for (embed_word at = 0u; at < found; at += 1u)
    {
        distinct += ((at == 0u) || (keys[at] != keys[at - 1u])) ? 1u : 0u;
    }
    // The pairs last past this call until the caller releases them, and no call below the caller holds that life: the
    // persistent tier
    pairs->earlier = (unsigned int *)platform_cell_taken(((embed_word)distinct + 1u) * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    pairs->later = (unsigned int *)platform_cell_taken(((embed_word)distinct + 1u) * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    pairs->voxels =
        (unsigned long long *)platform_cell_taken(((embed_word)distinct + 1u) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!MAX_TREE_HOST_CHECK((pairs->earlier != EMBED_NULL) && (pairs->later != EMBED_NULL) &&
                                 (pairs->voxels != EMBED_NULL),
                             request, error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
        max_tree_pairs_release(pairs);
        return MAX_TREE_ERROR;
    }
    unsigned int entry = 0u;
    for (embed_word at = 0u; at < found; at += 1u)
    {
        if ((at != 0u) && (keys[at] == keys[at - 1u]))
        {
            pairs->voxels[entry - 1u] += 1ULL;
            continue;
        }
        // the high word is the earlier node and the low word the later one
        pairs->earlier[entry] = (unsigned int)(keys[at] >> 32u);
        pairs->later[entry] = (unsigned int)(keys[at] & 0xFFFFFFFFULL);
        pairs->voxels[entry] = 1ULL;
        entry += 1u;
    }
    platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
    pairs->count = distinct;
    return (long)distinct;
}

static void max_tree_fenwick_add(unsigned long long *fenwick, unsigned int size, unsigned int at,
                                 unsigned long long amount)
{
    for (unsigned int tree_at = at + 1u; tree_at <= size; tree_at += tree_at & (0u - tree_at))
    {
        fenwick[tree_at] += amount;
    }
}

static unsigned long long max_tree_fenwick_below(const unsigned long long *fenwick, unsigned int end)
{
    unsigned long long total = 0ULL;
    for (unsigned int tree_at = end; tree_at > 0u; tree_at -= tree_at & (0u - tree_at))
    {
        total += fenwick[tree_at];
    }
    return total;
}

long max_tree_overlap_sums(const MaxTreeOverlapSumsRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const MaxTreeNodes *const earlier = request->earlier;
    const MaxTreeNodes *const later = request->later;
    const MaxTreePairs *const pairs = request->pairs;
    const unsigned int pair_count = request->pair_count;
    if (!MAX_TREE_HOST_CHECK(
            (earlier != EMBED_NULL) && (later != EMBED_NULL) && (pairs != EMBED_NULL) && (pair_count <= 0x7FFFFFFFu) &&
                ((pair_count == 0u) || ((request->earlier_nodes != EMBED_NULL) &&
                                        (request->later_nodes != EMBED_NULL) && (request->sums != EMBED_NULL))),
            request, error, ENGINE_ERROR_REQUEST))
    {
        return MAX_TREE_ERROR;
    }
    for (unsigned int entry = 0u; entry < pairs->count; entry += 1u)
    {
        // the sweep reads the table in the order max_tree_pairs positions it out, sorted by the earlier node
        if (!MAX_TREE_HOST_CHECK((pairs->earlier[entry] < earlier->count) && (pairs->later[entry] < later->count) &&
                                     ((entry == 0u) || (pairs->earlier[entry - 1u] <= pairs->earlier[entry])),
                                 &pairs->earlier[entry], error, ENGINE_ERROR_REQUEST))
        {
            return MAX_TREE_ERROR;
        }
    }
    for (unsigned int query = 0u; query < pair_count; query += 1u)
    {
        if (!MAX_TREE_HOST_CHECK((request->earlier_nodes[query] < earlier->count) &&
                                     (request->later_nodes[query] < later->count),
                                 &request->earlier_nodes[query], error, ENGINE_ERROR_REQUEST))
        {
            return MAX_TREE_ERROR;
        }
    }
    if (pair_count == 0u)
    {
        return 0L;
    }
    const embed_word events = 2u * (embed_word)pair_count;
    unsigned long long *const keys =
        (unsigned long long *)platform_cell_taken((unsigned long long)(events * EMBED_SIZEOF(unsigned long long)),
                                                  (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const below = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)pair_count * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const fenwick = (unsigned long long *)platform_cell_cleared(
        (unsigned long long)((embed_word)later->count + 1u), (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (!MAX_TREE_HOST_CHECK((keys != EMBED_NULL) && (below != EMBED_NULL) && (fenwick != EMBED_NULL), request, error,
                             ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(below, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(fenwick, (unsigned int)platform_place_g_engine_owner);
        return MAX_TREE_ERROR;
    }
    for (unsigned int query = 0u; query < pair_count; query += 1u)
    {
        const unsigned int node = request->earlier_nodes[query];
        // an event's low word is twice the query, plus 1 for the range's lower edge; the high word is the row edge
        keys[2u * (embed_word)query] = ((unsigned long long)earlier->subtree_end[node] << 32u) | (2ULL * query);
        keys[(2u * (embed_word)query) + 1u] = ((unsigned long long)node << 32u) | ((2ULL * query) + 1ULL);
    }
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(events) * (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = events, .order = max_tree_key_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    unsigned int entry = 0u;
    for (embed_word at = 0u; at < events; at += 1u)
    {
        // the high word is a node index or a subtree's end, each below 2^32
        const unsigned int edge = (unsigned int)(keys[at] >> 32u);
        while ((entry < pairs->count) && (pairs->earlier[entry] < edge))
        {
            max_tree_fenwick_add(fenwick, later->count, pairs->later[entry], pairs->voxels[entry]);
            entry += 1u;
        }
        // the low word is twice the query plus the edge, below 2^32
        const unsigned int event = (unsigned int)(keys[at] & 0xFFFFFFFFULL);
        const unsigned int query = event / 2u;
        const unsigned int node = request->later_nodes[query];
        const unsigned long long sum =
            max_tree_fenwick_below(fenwick, later->subtree_end[node]) - max_tree_fenwick_below(fenwick, node);
        if ((event % 2u) == 0u)
        {
            request->sums[query] = sum;
        }
        else
        {
            below[query] = sum;
        }
    }
    int ok = 1;
    for (unsigned int query = 0u; (ok != 0) && (query < pair_count); query += 1u)
    {
        // the rows below a subtree's start are a subset of the rows below its end
        ok =
            MAX_TREE_HOST_CHECK(request->sums[query] >= below[query], &request->sums[query], error, ENGINE_ERROR_LOGIC);
        request->sums[query] -= (ok != 0) ? below[query] : 0ULL;
    }
    platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(below, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(fenwick, (unsigned int)platform_place_g_engine_owner);
    return (ok != 0) ? (long)pair_count : MAX_TREE_ERROR;
}
