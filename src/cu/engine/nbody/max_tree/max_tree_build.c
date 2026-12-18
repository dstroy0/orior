// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_build.c: the tree built
#include "../../../../../includes/platform/platform.h"
#include "max_tree_internal.h"
#include "memoria_operor/memoria_operor.h"

OriorExactInteger g_compare_left;
OriorExactInteger g_compare_right;
static unsigned int s_compare_ready = 0u;

static void max_tree_exact_of(const unsigned int *residual, unsigned int voxel, OriorExactInteger *value)
{
    const unsigned int *const limbs = &residual[(size_t)voxel * ENGINE_RESIDUAL_LIMBS];
    const unsigned int negative = (limbs[ENGINE_RESIDUAL_LIMBS - 1u] >> 31u) & 1u;
    const unsigned int flip = 0u - negative;
    unsigned long long carry = (unsigned long long)negative;
    unsigned int any = 0u;
    for (unsigned int limb = 0u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
    {
        const unsigned long long total = (unsigned long long)(limbs[limb] ^ flip) + carry;
        value->limb[limb] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
        any |= value->limb[limb];
    }
    for (unsigned int limb = ENGINE_RESIDUAL_LIMBS; limb < MAX_TREE_KEY_LIMBS; limb += 1u)
    {
        value->limb[limb] = 0u;
    }
    const int magnitude = (any != 0u) ? 1 : 0;
    value->sign = magnitude * ((negative != 0u) ? -1 : 1);
}

void max_tree_compare_ready(void)
{
    if (s_compare_ready == 0u)
    {
        orior_exact_zero(&g_compare_left);
        orior_exact_zero(&g_compare_right);
        s_compare_ready = 1u;
    }
}

int max_tree_selects(const unsigned int *residual, unsigned int voxel)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, voxel, &g_compare_left);
    return (g_compare_left.sign > 0) ? 1 : 0;
}

int max_tree_before(const unsigned int *residual, unsigned int left, unsigned int right)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, left, &g_compare_left);
    max_tree_exact_of(residual, right, &g_compare_right);
    const int order = orior_exact_compare(&g_compare_left, &g_compare_right);
    if (order != 0)
    {
        return (order > 0) ? -1 : 1;
    }
    return (left < right) ? -1 : 1;
}

int max_tree_same(const unsigned int *residual, unsigned int left, unsigned int right)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, left, &g_compare_left);
    max_tree_exact_of(residual, right, &g_compare_right);
    return orior_exact_equal(&g_compare_left, &g_compare_right);
}

static const unsigned int *s_ordering_residual = NULL;

static int max_tree_compare(const void *left, const void *right)
{
    return max_tree_before(s_ordering_residual, *(const unsigned int *)left, *(const unsigned int *)right);
}

unsigned int max_tree_root(unsigned int *zpar, unsigned int from)
{
    unsigned int at = from;
    while (zpar[at] != at)
    {
        zpar[at] = zpar[zpar[at]];
        at = zpar[at];
    }
    return at;
}

static long max_tree_grow(const unsigned int *residual, unsigned int depth, unsigned int height, unsigned int width,
                          const unsigned char *bound, MaxTree *tree)
{
    if ((residual == NULL) || (tree == NULL) || (depth == 0u) || (height == 0u) || (width == 0u))
    {
        return MAX_TREE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = sizeof(*tree), .val = 0);
    const size_t voxels = (size_t)depth * height * width;
    if (voxels > 0xFFFFFFFEu)
    {
        return MAX_TREE_ERROR;
    }
    tree->voxels = (unsigned int)voxels;
    tree->depth = depth;
    tree->height = height;
    tree->width = width;
    // The tree's parents and order last past this call until max_tree_free, and no call below the caller holds that
    // life: the persistent tier
    tree->parent = (unsigned int *)platform_cell_taken(voxels * sizeof(unsigned int), platform_place_g_program_owner,
                                                       PLATFORM_TIER_PERSISTENT);
    unsigned int *const zpar =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * sizeof(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const arrived =
        (unsigned char *)platform_cell_cleared((unsigned long long)(voxels), (unsigned long long)(1u),
                                               (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if ((tree->parent == NULL) || (zpar == NULL) || (arrived == NULL))
    {
        platform_cell_released(tree->parent, platform_place_g_program_owner);
        platform_cell_released(zpar, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(arrived, (unsigned int)platform_place_g_engine_owner);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = sizeof(*tree), .val = 0);
        return MAX_TREE_ERROR;
    }
    unsigned int admitted = 0u;
    for (size_t voxel = 0u; voxel < voxels; voxel += 1u)
    {
        tree->parent[voxel] = MAX_TREE_ABSENT;
        admitted += (unsigned int)max_tree_selects(residual, (unsigned int)voxel);
    }
    tree->admitted = admitted;
    tree->order = (unsigned int *)platform_cell_taken(((size_t)admitted + 1u) * sizeof(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (tree->order == NULL)
    {
        platform_cell_released(tree->parent, platform_place_g_program_owner);
        platform_cell_released(zpar, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(arrived, (unsigned int)platform_place_g_engine_owner);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = sizeof(*tree), .val = 0);
        return MAX_TREE_ERROR;
    }
    unsigned int order_count = 0u;
    for (size_t voxel = 0u; voxel < voxels; voxel += 1u)
    {
        if (max_tree_selects(residual, (unsigned int)voxel) != 0)
        {
            tree->order[order_count] = (unsigned int)voxel;
            order_count += 1u;
        }
    }
    s_ordering_residual = residual;
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(order_count) * (unsigned long long)(sizeof(unsigned int)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tree->order, .bytes = sizeof(unsigned int),
                         .scratch = sort_room, .count = order_count, .order = max_tree_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    s_ordering_residual = NULL;

    const size_t plane = (size_t)height * width;
    const unsigned int every = (unsigned int)(bound == NULL);
    for (unsigned int at = 0u; at < order_count; at += 1u)
    {
        const unsigned int voxel = tree->order[at];
        tree->parent[voxel] = voxel;
        zpar[voxel] = voxel;
        arrived[voxel] = 1u;
        const long long z = (long long)(voxel / plane);
        const long long y = (long long)((voxel % plane) / width);
        const long long x = (long long)((voxel % plane) % width);
        const long long steps[6][3] = {
            {-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1},
        };
        for (unsigned int step = 0u; step < 6u; step += 1u)
        {
            const long long near_z = z + steps[step][0];
            const long long near_y = y + steps[step][1];
            const long long near_x = x + steps[step][2];
            if ((near_z < 0) || (near_z >= (long long)depth) || (near_y < 0) || (near_y >= (long long)height) ||
                (near_x < 0) || (near_x >= (long long)width))
            {
                continue;
            }
            const unsigned int near =
                (unsigned int)(((near_z * (long long)height) + near_y) * (long long)width + near_x);
            const unsigned int axis = step / 2u;
            const unsigned int lower = ((step % 2u) != 0u) ? voxel : near;
            const int passes = (every != 0u) || (bound[((size_t)lower * 3u) + axis] != 0u);
            if ((arrived[near] == 0u) || (passes == 0))
            {
                continue;
            }
            const unsigned int root = max_tree_root(zpar, near);
            if (root != voxel)
            {
                tree->parent[root] = voxel;
                zpar[root] = voxel;
            }
        }
    }
    for (unsigned int at = order_count; at > 0u; at -= 1u)
    {
        const unsigned int voxel = tree->order[at - 1u];
        const unsigned int above = tree->parent[voxel];
        if ((above != MAX_TREE_ABSENT) && (above != voxel))
        {
            const unsigned int over = tree->parent[above];
            const int same = (over != MAX_TREE_ABSENT) && (max_tree_same(residual, above, over) != 0);
            tree->parent[voxel] = (same != 0) ? over : above;
        }
    }
    platform_cell_released(zpar, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(arrived, (unsigned int)platform_place_g_engine_owner);
    return (long)admitted;
}

long max_tree_build(const unsigned int *residual, unsigned int depth, unsigned int height, unsigned int width,
                    MaxTree *tree)
{
    return max_tree_grow(residual, depth, height, width, NULL, tree);
}

long max_tree_build_bound(const unsigned int *residual, unsigned int depth, unsigned int height, unsigned int width,
                          const unsigned char *bound, MaxTree *tree)
{
    if (bound == NULL)
    {
        return MAX_TREE_ERROR;
    }
    return max_tree_grow(residual, depth, height, width, bound, tree);
}

int max_tree_equal(const MaxTree *left, const MaxTree *right)
{
    if ((left == NULL) || (right == NULL) || (left->parent == NULL) || (right->parent == NULL) ||
        (left->voxels != right->voxels) || (left->admitted != right->admitted))
    {
        return 0;
    }
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->parent, .other = right->parent,
                       .bytes = (size_t)left->voxels * sizeof(unsigned int)) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->order, .other = right->order,
                       .bytes = (size_t)left->admitted * sizeof(unsigned int)) == 0);
}

void max_tree_release(MaxTree *tree)
{
    if (tree == NULL)
    {
        return;
    }
    platform_cell_released(tree->parent, platform_place_g_program_owner);
    platform_cell_released(tree->order, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = sizeof(*tree), .val = 0);
}

static int max_tree_ranges(const unsigned int *residual, unsigned int voxel, unsigned int level)
{
    return (max_tree_before(residual, voxel, level) < 0) || (max_tree_same(residual, voxel, level) != 0);
}

int max_tree_valid(const unsigned int *residual, const MaxTree *tree, unsigned int levels)
{
    if ((residual == NULL) || (tree == NULL) || (tree->parent == NULL) || (tree->admitted == 0u) || (levels == 0u))
    {
        return 0;
    }
    const size_t voxels = tree->voxels;
    const size_t plane = (size_t)tree->height * tree->width;
    unsigned int *const located =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * sizeof(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const flooded =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * sizeof(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const waiting =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * sizeof(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (located != NULL) && (flooded != NULL) && (waiting != NULL);
    for (unsigned int taken = 0u; (ok != 0) && (taken < levels); taken += 1u)
    {
        const unsigned int level = tree->order[(size_t)(taken + 1u) * tree->admitted / (levels + 1u)];

        for (size_t voxel = 0u; voxel < voxels; voxel += 1u)
        {
            located[voxel] = MAX_TREE_ABSENT;
        }
        for (unsigned int at = 0u; at < tree->admitted; at += 1u)
        {
            const unsigned int voxel = tree->order[at];
            if (max_tree_ranges(residual, voxel, level) == 0)
            {
                continue;
            }
            unsigned int walk = voxel;
            while ((tree->parent[walk] != walk) && (tree->parent[walk] != MAX_TREE_ABSENT) &&
                   (max_tree_ranges(residual, tree->parent[walk], level) != 0))
            {
                walk = tree->parent[walk];
            }
            located[voxel] = walk;
        }

        for (size_t voxel = 0u; voxel < voxels; voxel += 1u)
        {
            flooded[voxel] = MAX_TREE_ABSENT;
        }
        unsigned int marks = 0u;
        for (size_t seed = 0u; seed < voxels; seed += 1u)
        {
            if ((flooded[seed] != MAX_TREE_ABSENT) || (max_tree_selects(residual, (unsigned int)seed) == 0) ||
                (max_tree_ranges(residual, (unsigned int)seed, level) == 0))
            {
                continue;
            }
            unsigned int wanted = 0u;
            waiting[wanted] = (unsigned int)seed;
            wanted += 1u;
            flooded[seed] = marks;
            while (wanted != 0u)
            {
                wanted -= 1u;
                const unsigned int voxel = waiting[wanted];
                const long long z = (long long)(voxel / plane);
                const long long y = (long long)((voxel % plane) / tree->width);
                const long long x = (long long)((voxel % plane) % tree->width);
                const long long steps[6][3] = {
                    {-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1},
                };
                for (unsigned int step = 0u; step < 6u; step += 1u)
                {
                    const long long near_z = z + steps[step][0];
                    const long long near_y = y + steps[step][1];
                    const long long near_x = x + steps[step][2];
                    if ((near_z < 0) || (near_z >= (long long)tree->depth) || (near_y < 0) ||
                        (near_y >= (long long)tree->height) || (near_x < 0) || (near_x >= (long long)tree->width))
                    {
                        continue;
                    }
                    const unsigned int near =
                        (unsigned int)(((near_z * (long long)tree->height) + near_y) * (long long)tree->width + near_x);
                    if ((flooded[near] != MAX_TREE_ABSENT) || (max_tree_selects(residual, near) == 0) ||
                        (max_tree_ranges(residual, near, level) == 0))
                    {
                        continue;
                    }
                    flooded[near] = marks;
                    waiting[wanted] = near;
                    wanted += 1u;
                }
            }
            marks += 1u;
        }

        for (size_t voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
        {
            if (located[voxel] == MAX_TREE_ABSENT)
            {
                ok = (flooded[voxel] == MAX_TREE_ABSENT) ? ok : 0;
                continue;
            }
            ok = (flooded[voxel] != MAX_TREE_ABSENT) ? ok : 0;
            ok = ((ok != 0) && (flooded[voxel] == flooded[located[voxel]])) ? ok : 0;
        }
    }
    platform_cell_released(located, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(flooded, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(waiting, (unsigned int)platform_place_g_engine_owner);
    return ok;
}
