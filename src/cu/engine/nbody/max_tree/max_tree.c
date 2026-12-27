// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree.c: the tree built
#include "max_tree.h"
#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../includes/platform/platform.h"
#include "max_tree_internal.h"

#include "memoria_operor/memoria_operor.h"

static void max_tree_compare_ready(void);

static int max_tree_selects(const unsigned int *residual, unsigned int voxel);

static int max_tree_before(const unsigned int *residual, unsigned int left, unsigned int right);

static int max_tree_same(const unsigned int *residual, unsigned int left, unsigned int right);

static unsigned int max_tree_root(unsigned int *zpar, unsigned int from);

static OriorExactInteger s_compare_left;

static OriorExactInteger s_compare_right;

static unsigned int s_compare_ready = 0u;

static void max_tree_exact_of(const unsigned int *residual, unsigned int voxel, OriorExactInteger *value)
{
    const unsigned int *const limbs = &residual[(embed_word)voxel * ENGINE_RESIDUAL_LIMBS];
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

static void max_tree_compare_ready(void)
{
    if (s_compare_ready == 0u)
    {
        orior_exact_zero(&s_compare_left);
        orior_exact_zero(&s_compare_right);
        s_compare_ready = 1u;
    }
}

static int max_tree_selects(const unsigned int *residual, unsigned int voxel)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, voxel, &s_compare_left);
    return (s_compare_left.sign > 0) ? 1 : 0;
}

static int max_tree_before(const unsigned int *residual, unsigned int left, unsigned int right)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, left, &s_compare_left);
    max_tree_exact_of(residual, right, &s_compare_right);
    const int order = orior_exact_compare(&s_compare_left, &s_compare_right);
    if (order != 0)
    {
        return (order > 0) ? -1 : 1;
    }
    return (left < right) ? -1 : 1;
}

static int max_tree_same(const unsigned int *residual, unsigned int left, unsigned int right)
{
    max_tree_compare_ready();
    max_tree_exact_of(residual, left, &s_compare_left);
    max_tree_exact_of(residual, right, &s_compare_right);
    return orior_exact_equal(&s_compare_left, &s_compare_right);
}

static const unsigned int *s_ordering_residual = EMBED_NULL;

static int max_tree_compare(const void *left, const void *right)
{
    return max_tree_before(s_ordering_residual, *(const unsigned int *)left, *(const unsigned int *)right);
}

static unsigned int max_tree_root(unsigned int *zpar, unsigned int from)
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
    if ((residual == EMBED_NULL) || (tree == EMBED_NULL) || (depth == 0u) || (height == 0u) || (width == 0u))
    {
        return MAX_TREE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = EMBED_SIZEOF(*tree), .val = 0);
    const embed_word voxels = (embed_word)depth * height * width;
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
    tree->parent = (unsigned int *)platform_cell_taken(voxels * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned int *const zpar =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const arrived =
        (unsigned char *)platform_cell_cleared((unsigned long long)(voxels), (unsigned long long)(1u),
                                               (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if ((tree->parent == EMBED_NULL) || (zpar == EMBED_NULL) || (arrived == EMBED_NULL))
    {
        platform_cell_released(tree->parent, platform_place_g_program_owner);
        platform_cell_released(zpar, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(arrived, (unsigned int)platform_place_g_engine_owner);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = EMBED_SIZEOF(*tree), .val = 0);
        return MAX_TREE_ERROR;
    }
    unsigned int admitted = 0u;
    for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
    {
        tree->parent[voxel] = MAX_TREE_ABSENT;
        admitted += (unsigned int)max_tree_selects(residual, (unsigned int)voxel);
    }
    tree->admitted = admitted;
    tree->order = (unsigned int *)platform_cell_taken(((embed_word)admitted + 1u) * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (tree->order == EMBED_NULL)
    {
        platform_cell_released(tree->parent, platform_place_g_program_owner);
        platform_cell_released(zpar, (unsigned int)platform_place_g_engine_owner);
        platform_cell_released(arrived, (unsigned int)platform_place_g_engine_owner);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = EMBED_SIZEOF(*tree), .val = 0);
        return MAX_TREE_ERROR;
    }
    unsigned int order_count = 0u;
    for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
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
            platform_cell_taken((unsigned long long)(order_count) * (unsigned long long)(EMBED_SIZEOF(unsigned int)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tree->order, .bytes = EMBED_SIZEOF(unsigned int),
                         .scratch = sort_room, .count = order_count, .order = max_tree_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    s_ordering_residual = EMBED_NULL;

    const embed_word plane = (embed_word)height * width;
    const unsigned int every = (unsigned int)(bound == EMBED_NULL);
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
            const int passes = (every != 0u) || (bound[((embed_word)lower * 3u) + axis] != 0u);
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
    return max_tree_grow(residual, depth, height, width, EMBED_NULL, tree);
}

long max_tree_build_bound(const unsigned int *residual, unsigned int depth, unsigned int height, unsigned int width,
                          const unsigned char *bound, MaxTree *tree)
{
    if (bound == EMBED_NULL)
    {
        return MAX_TREE_ERROR;
    }
    return max_tree_grow(residual, depth, height, width, bound, tree);
}

int max_tree_equal(const MaxTree *left, const MaxTree *right)
{
    if ((left == EMBED_NULL) || (right == EMBED_NULL) || (left->parent == EMBED_NULL) ||
        (right->parent == EMBED_NULL) || (left->voxels != right->voxels) || (left->admitted != right->admitted))
    {
        return 0;
    }
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->parent, .other = right->parent,
                       .bytes = (embed_word)left->voxels * EMBED_SIZEOF(unsigned int)) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->order, .other = right->order,
                       .bytes = (embed_word)left->admitted * EMBED_SIZEOF(unsigned int)) == 0);
}

void max_tree_release(MaxTree *tree)
{
    if (tree == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(tree->parent, platform_place_g_program_owner);
    platform_cell_released(tree->order, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tree, .bytes = EMBED_SIZEOF(*tree), .val = 0);
}

static int max_tree_ranges(const unsigned int *residual, unsigned int voxel, unsigned int level)
{
    return (max_tree_before(residual, voxel, level) < 0) || (max_tree_same(residual, voxel, level) != 0);
}

int max_tree_valid(const unsigned int *residual, const MaxTree *tree, unsigned int levels)
{
    if ((residual == EMBED_NULL) || (tree == EMBED_NULL) || (tree->parent == EMBED_NULL) || (tree->admitted == 0u) ||
        (levels == 0u))
    {
        return 0;
    }
    const embed_word voxels = tree->voxels;
    const embed_word plane = (embed_word)tree->height * tree->width;
    unsigned int *const located =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const flooded =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const waiting =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (located != EMBED_NULL) && (flooded != EMBED_NULL) && (waiting != EMBED_NULL);
    for (unsigned int taken = 0u; (ok != 0) && (taken < levels); taken += 1u)
    {
        const unsigned int level = tree->order[(embed_word)(taken + 1u) * tree->admitted / (levels + 1u)];

        for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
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

        for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
        {
            flooded[voxel] = MAX_TREE_ABSENT;
        }
        unsigned int marks = 0u;
        for (embed_word seed = 0u; seed < voxels; seed += 1u)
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

        for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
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

// Nodes and probes

static void max_tree_part(const unsigned int *residual, const MaxTree *theirs, const MaxTree *mine)
{
    unsigned int *const place = (unsigned int *)platform_cell_taken(
        (unsigned long long)((embed_word)theirs->voxels * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (place == EMBED_NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < theirs->admitted; at += 1u)
    {
        place[theirs->order[at]] = at;
    }
    unsigned int differing = 0u;
    unsigned int first = MAX_TREE_ABSENT;
    for (unsigned int at = 0u; at < theirs->admitted; at += 1u)
    {
        const unsigned int voxel = theirs->order[at];
        const unsigned int parts = (unsigned int)(theirs->parent[voxel] != mine->parent[voxel]);
        differing += parts;
        first = ((parts != 0u) && (first == MAX_TREE_ABSENT)) ? voxel : first;
    }
    if (first != MAX_TREE_ABSENT)
    {
        const unsigned int their_parent = theirs->parent[first];
        const unsigned int my_parent = mine->parent[first];
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    part: ");
            mmgr_line_decimal(output_line, differing, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, theirs->admitted, 1u);
            mmgr_line_put(output_line, " voxels differ; first voxel ");
            mmgr_line_decimal(output_line, first, 1u);
            mmgr_line_put(output_line, " at ");
            mmgr_line_decimal(output_line, place[first], 1u);
            mmgr_line_put(output_line, ", reference parent ");
            mmgr_line_decimal(output_line, their_parent, 1u);
            mmgr_line_put(output_line, " at ");
            mmgr_line_decimal(output_line, place[their_parent], 1u);
            mmgr_line_put(output_line, ", queried parent ");
            mmgr_line_decimal(output_line, my_parent, 1u);
            mmgr_line_put(output_line, " at ");
            mmgr_line_decimal(output_line, place[my_parent], 1u);
            mmgr_line_put(output_line, "; voxel level equals reference parent ");
            mmgr_line_decimal_signed(output_line, max_tree_same(residual, first, their_parent));
            mmgr_line_put(output_line, ", queried parent ");
            mmgr_line_decimal_signed(output_line, max_tree_same(residual, first, my_parent));
            mmgr_line_put(output_line, "; parents equal ");
            mmgr_line_decimal_signed(output_line, max_tree_same(residual, their_parent, my_parent));
            mmgr_line_put(output_line, "; reference parent's parent ");
            mmgr_line_decimal(output_line, theirs->parent[their_parent], 1u);
            mmgr_line_put(output_line, ", queried parent's parent ");
            mmgr_line_decimal(output_line, mine->parent[my_parent], 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_cell_released(place, (unsigned int)platform_place_g_engine_owner);
}

static void max_tree_key_encode(const unsigned int *residual, unsigned int weaker, unsigned int name, unsigned int *key)
{
    const unsigned int *const limbs = &residual[(embed_word)weaker * ENGINE_RESIDUAL_LIMBS];
    key[0] = ~name;
    for (unsigned int limb = 0u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
    {
        key[limb + 1u] = limbs[limb];
    }
}

static void max_tree_key_exact(const unsigned int *key, OriorExactInteger *value)
{
    unsigned int any = 0u;
    for (unsigned int limb = 0u; limb < MAX_TREE_KEY_LIMBS; limb += 1u)
    {
        value->limb[limb] = key[limb];
        any |= key[limb];
    }
    value->sign = (any != 0u) ? 1 : 0;
}

static int max_tree_stronger(const unsigned int *keys, unsigned int face, unsigned int located)
{
    max_tree_compare_ready();
    max_tree_key_exact(&keys[(embed_word)face * MAX_TREE_KEY_LIMBS], &s_compare_left);
    max_tree_key_exact(&keys[(embed_word)located * MAX_TREE_KEY_LIMBS], &s_compare_right);
    return (orior_exact_compare(&s_compare_left, &s_compare_right) > 0) ? 1 : 0;
}

int max_tree_poc(const unsigned int *residual, unsigned int depth, unsigned int height, unsigned int width,
                 unsigned char *bound, unsigned int *rounds)
{
    MaxTree reference;
    if ((bound == EMBED_NULL) || (max_tree_build(residual, depth, height, width, &reference) < 0L))
    {
        return 0;
    }
    const embed_word voxels = (embed_word)depth * height * width;
    const embed_word plane = (embed_word)height * width;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bound, .bytes = voxels * 3u, .val = 0);
    unsigned int *const left =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * 3u * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const right =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * 3u * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const axes =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * 3u * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const keys = (unsigned int *)platform_cell_taken(
        (unsigned long long)(voxels * 3u * MAX_TREE_KEY_LIMBS * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const belongs =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const strongest =
        (unsigned int *)platform_cell_taken((unsigned long long)(voxels * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (left != EMBED_NULL) && (right != EMBED_NULL) && (axes != EMBED_NULL) && (keys != EMBED_NULL) &&
             (belongs != EMBED_NULL) && (strongest != EMBED_NULL);
    unsigned int faces = 0u;
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        const unsigned int here = (unsigned int)voxel;
        if (max_tree_selects(residual, here) == 0)
        {
            continue;
        }
        const long long z = (long long)(voxel / plane);
        const long long y = (long long)((voxel % plane) / width);
        const long long x = (long long)((voxel % plane) % width);
        const long long steps[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (unsigned int step = 0u; step < 3u; step += 1u)
        {
            const long long near_z = z + steps[step][0];
            const long long near_y = y + steps[step][1];
            const long long near_x = x + steps[step][2];
            if ((near_z >= (long long)depth) || (near_y >= (long long)height) || (near_x >= (long long)width))
            {
                continue;
            }
            const unsigned int near =
                (unsigned int)(((near_z * (long long)height) + near_y) * (long long)width + near_x);
            if (max_tree_selects(residual, near) == 0)
            {
                continue;
            }
            left[faces] = here;
            right[faces] = near;
            axes[faces] = step;
            const unsigned int weaker = (max_tree_before(residual, here, near) < 0) ? near : here;
            max_tree_key_encode(residual, weaker, (here * 3u) + step, &keys[(embed_word)faces * MAX_TREE_KEY_LIMBS]);
            faces += 1u;
        }
    }
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        belongs[voxel] = (unsigned int)voxel;
    }
    unsigned int turns = 0u;
    unsigned int moving = 1u;
    while ((ok != 0) && (moving != 0u))
    {
        moving = 0u;
        turns += 1u;
        for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
        {
            strongest[voxel] = MAX_TREE_ABSENT;
        }
        for (unsigned int face = 0u; face < faces; face += 1u)
        {
            const unsigned int one = max_tree_root(belongs, left[face]);
            const unsigned int other = max_tree_root(belongs, right[face]);
            if (one == other)
            {
                continue;
            }
            const unsigned int located_one = strongest[one];
            const unsigned int located_other = strongest[other];
            if ((located_one == MAX_TREE_ABSENT) || (max_tree_stronger(keys, face, located_one) != 0))
            {
                strongest[one] = face;
            }
            if ((located_other == MAX_TREE_ABSENT) || (max_tree_stronger(keys, face, located_other) != 0))
            {
                strongest[other] = face;
            }
        }
        for (embed_word voxel = 0u; voxel < voxels; voxel += 1u)
        {
            if (strongest[voxel] == MAX_TREE_ABSENT)
            {
                continue;
            }
            const unsigned int face = strongest[voxel];
            const unsigned int one = max_tree_root(belongs, left[face]);
            const unsigned int other = max_tree_root(belongs, right[face]);
            if (one == other)
            {
                continue;
            }
            belongs[(one < other) ? other : one] = (one < other) ? one : other;
            bound[((embed_word)left[face] * 3u) + axes[face]] = 1u;
            moving += 1u;
        }
    }
    if (rounds != EMBED_NULL)
    {
        *rounds = turns;
    }

    MaxTree tree;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tree, .bytes = EMBED_SIZEOF(tree), .val = 0);
    ok = (ok != 0) && (max_tree_build_bound(residual, depth, height, width, bound, &tree) >= 0L);
    const int built = ok;
    ok = (ok != 0) && (max_tree_equal(&reference, &tree) != 0);
    if ((built != 0) && (ok == 0))
    {
        max_tree_part(residual, &reference, &tree);
    }
    max_tree_release(&tree);
    platform_cell_released(left, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(right, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(axes, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(belongs, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(strongest, (unsigned int)platform_place_g_engine_owner);
    max_tree_release(&reference);
    return ok;
}

int max_tree_key_compare(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

void max_tree_nodes_release(MaxTreeNodes *nodes)
{
    if (nodes == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(nodes->voxel, platform_place_g_program_owner);
    platform_cell_released(nodes->parent, platform_place_g_program_owner);
    platform_cell_released(nodes->level, platform_place_g_program_owner);
    platform_cell_released(nodes->subtree_end, platform_place_g_program_owner);
    platform_cell_released(nodes->root, platform_place_g_program_owner);
    platform_cell_released(nodes->own, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = nodes, .bytes = EMBED_SIZEOF(*nodes), .val = 0);
}

// the node arrays, numbered in DFS order from the canonical voxels. `node_of` names the place of each canonical voxel
// among them in voxel order, and `rank` the dense rank of each admitted voxel. The return is 0 where the parent of a
// voxel is not canonical
static int max_tree_nodes_build(const MaxTree *tree, const unsigned int *node_of, const unsigned int *rank,
                                unsigned int count, MaxTreeNodes *nodes, EngineError *error)
{
    const embed_word voxels = tree->voxels;
    unsigned int *const starts = (unsigned int *)platform_cell_cleared(
        (unsigned long long)((embed_word)count + 2u), (unsigned long long)(EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const children =
        (unsigned int *)platform_cell_taken((unsigned long long)(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const canonical =
        (unsigned int *)platform_cell_taken((unsigned long long)(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const filled =
        (unsigned int *)platform_cell_taken((unsigned long long)(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const placed =
        (unsigned int *)platform_cell_taken((unsigned long long)(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const waiting =
        (unsigned int *)platform_cell_taken((unsigned long long)(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok = MAX_TREE_HOST_CHECK((starts != EMBED_NULL) && (children != EMBED_NULL) && (canonical != EMBED_NULL) &&
                                     (filled != EMBED_NULL) && (placed != EMBED_NULL) && (waiting != EMBED_NULL),
                                 tree, error, ENGINE_ERROR_RESOURCE);
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        if (node_of[voxel] == MAX_TREE_ABSENT)
        {
            continue;
        }
        // a voxel index is below the tree's voxel count, which max_tree_grow bounds below 2^32 - 1
        canonical[node_of[voxel]] = (unsigned int)voxel;
        const unsigned int above = tree->parent[voxel];
        if (above == voxel)
        {
            continue;
        }
        // a canonical voxel's parent is the canonical voxel of the node below it
        ok = MAX_TREE_HOST_CHECK(node_of[above] != MAX_TREE_ABSENT, &tree->parent[voxel], error, ENGINE_ERROR_LOGIC);
        starts[node_of[above] + 1u] += (ok != 0) ? 1u : 0u;
    }
    for (unsigned int node = 0u; (ok != 0) && (node < count); node += 1u)
    {
        starts[node + 1u] += starts[node];
    }
    for (unsigned int node = 0u; (ok != 0) && (node < count); node += 1u)
    {
        filled[node] = starts[node];
    }
    for (unsigned int node = 0u; (ok != 0) && (node < count); node += 1u)
    {
        const unsigned int voxel = canonical[node];
        const unsigned int above = tree->parent[voxel];
        if (above != voxel)
        {
            children[filled[node_of[above]]] = node;
            filled[node_of[above]] += 1u;
        }
    }
    unsigned int waiting_count = 0u;
    for (unsigned int node = count; (ok != 0) && (node > 0u); node -= 1u)
    {
        if (tree->parent[canonical[node - 1u]] == canonical[node - 1u])
        {
            waiting[waiting_count] = node - 1u;
            waiting_count += 1u;
        }
    }
    unsigned int next = 0u;
    while ((ok != 0) && (waiting_count != 0u))
    {
        waiting_count -= 1u;
        const unsigned int node = waiting[waiting_count];
        placed[node] = next;
        next += 1u;
        for (unsigned int child = starts[node + 1u]; child > starts[node]; child -= 1u)
        {
            waiting[waiting_count] = children[child - 1u];
            waiting_count += 1u;
        }
    }
    ok = (ok != 0) && MAX_TREE_HOST_CHECK(next == count, tree, error, ENGINE_ERROR_LOGIC);
    for (unsigned int node = 0u; (ok != 0) && (node < count); node += 1u)
    {
        const unsigned int voxel = canonical[node];
        const unsigned int at = placed[node];
        const unsigned int above = tree->parent[voxel];
        nodes->voxel[at] = voxel;
        nodes->level[at] = rank[voxel];
        nodes->parent[at] = (above == voxel) ? at : placed[node_of[above]];
        nodes->subtree_end[at] = 1u;
    }
    for (unsigned int at = count; (ok != 0) && (at > 0u); at -= 1u)
    {
        const unsigned int node = at - 1u;
        if (nodes->parent[node] != node)
        {
            nodes->subtree_end[nodes->parent[node]] += nodes->subtree_end[node];
        }
    }
    for (unsigned int node = 0u; (ok != 0) && (node < count); node += 1u)
    {
        nodes->subtree_end[node] += node;
        nodes->root[node] = (nodes->parent[node] == node) ? node : nodes->root[nodes->parent[node]];
    }
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        const unsigned int above = tree->parent[voxel];
        if (above == MAX_TREE_ABSENT)
        {
            nodes->own[voxel] = MAX_TREE_ABSENT;
            continue;
        }
        const unsigned int node_at = (node_of[voxel] != MAX_TREE_ABSENT) ? node_of[voxel] : node_of[above];
        // an admitted voxel that is not canonical points at its node's canonical voxel
        ok = MAX_TREE_HOST_CHECK(node_at != MAX_TREE_ABSENT, &tree->parent[voxel], error, ENGINE_ERROR_LOGIC);
        nodes->own[voxel] = (ok != 0) ? placed[node_at] : MAX_TREE_ABSENT;
    }
    platform_cell_released(starts, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(children, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(canonical, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(filled, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(placed, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(waiting, (unsigned int)platform_place_g_engine_owner);
    return ok;
}

long max_tree_nodes(const MaxTreeNodesRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    if (!MAX_TREE_HOST_CHECK((request->residual != EMBED_NULL) && (request->tree != EMBED_NULL) &&
                                 (request->nodes != EMBED_NULL) && (request->tree->parent != EMBED_NULL) &&
                                 (request->tree->order != EMBED_NULL),
                             request, error, ENGINE_ERROR_REQUEST))
    {
        return MAX_TREE_ERROR;
    }
    const unsigned int *const residual = request->residual;
    const MaxTree *const tree = request->tree;
    MaxTreeNodes *const nodes = request->nodes;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = nodes, .bytes = EMBED_SIZEOF(*nodes), .val = 0);
    const embed_word voxels = tree->voxels;
    const unsigned int admitted = tree->admitted;
    unsigned int *const rank =
        (unsigned int *)platform_cell_taken((unsigned long long)((voxels + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const node_of =
        (unsigned int *)platform_cell_taken((unsigned long long)((voxels + 1u) * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok =
        MAX_TREE_HOST_CHECK((rank != EMBED_NULL) && (node_of != EMBED_NULL), request, error, ENGINE_ERROR_RESOURCE);
    unsigned int levels = 0u;
    for (unsigned int at = admitted; (ok != 0) && (at > 0u); at -= 1u)
    {
        const unsigned int voxel = tree->order[at - 1u];
        levels += ((at == admitted) || (max_tree_same(residual, voxel, tree->order[at]) == 0)) ? 1u : 0u;
        rank[voxel] = levels;
    }
    unsigned int count = 0u;
    for (embed_word voxel = 0u; (ok != 0) && (voxel < voxels); voxel += 1u)
    {
        const unsigned int above = tree->parent[voxel];
        // a voxel index is below the tree's voxel count, which max_tree_grow bounds below 2^32 - 1
        const unsigned int here = (unsigned int)voxel;
        const int canonical =
            (above != MAX_TREE_ABSENT) && ((above == here) || (max_tree_same(residual, here, above) == 0));
        node_of[voxel] = (canonical != 0) ? count : MAX_TREE_ABSENT;
        count += (canonical != 0) ? 1u : 0u;
    }
    if (ok != 0)
    {
        // The node arrays last past this call until max_tree_nodes_release, and no call below the caller holds that
        // life: the persistent tier
        nodes->voxel = (unsigned int *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        nodes->parent = (unsigned int *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        nodes->level = (unsigned int *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        nodes->subtree_end =
            (unsigned int *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        nodes->root = (unsigned int *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        nodes->own = (unsigned int *)platform_cell_taken((voxels + 1u) * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        ok = MAX_TREE_HOST_CHECK((nodes->voxel != EMBED_NULL) && (nodes->parent != EMBED_NULL) &&
                                     (nodes->level != EMBED_NULL) && (nodes->subtree_end != EMBED_NULL) &&
                                     (nodes->root != EMBED_NULL) && (nodes->own != EMBED_NULL),
                                 request, error, ENGINE_ERROR_RESOURCE);
    }
    ok = (ok != 0) && max_tree_nodes_build(tree, node_of, rank, count, nodes, error);
    platform_cell_released(rank, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(node_of, (unsigned int)platform_place_g_engine_owner);
    if (ok == 0)
    {
        max_tree_nodes_release(nodes);
        return MAX_TREE_ERROR;
    }
    nodes->count = count;
    nodes->levels = levels;
    nodes->voxels = tree->voxels;
    nodes->depth = tree->depth;
    nodes->height = tree->height;
    nodes->width = tree->width;
    return (long)count;
}

unsigned int max_tree_node_at(const MaxTreeNodes *nodes, unsigned int node, unsigned int level)
{
    if ((nodes == EMBED_NULL) || (node >= nodes->count) || (nodes->level[node] < level))
    {
        return MAX_TREE_ABSENT;
    }
    unsigned int at = node;
    while ((nodes->parent[at] != at) && (nodes->level[nodes->parent[at]] >= level))
    {
        at = nodes->parent[at];
    }
    return at;
}

long max_tree_probe_levels(const MaxTreeProbeRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const MaxTreeNodes *const nodes = request->nodes;
    const unsigned int probes = request->probe_count;
    if (!MAX_TREE_HOST_CHECK(
            (nodes != EMBED_NULL) && (nodes->own != EMBED_NULL) &&
                ((probes == 0u) || ((request->probe_voxels != EMBED_NULL) && (request->sorted != EMBED_NULL) &&
                                    (request->own_level != EMBED_NULL) && (request->joined != EMBED_NULL))),
            request, error, ENGINE_ERROR_REQUEST))
    {
        return MAX_TREE_ERROR;
    }
    for (unsigned int probe = 0u; probe < probes; probe += 1u)
    {
        if (!MAX_TREE_HOST_CHECK(request->probe_voxels[probe] < nodes->voxels, &request->probe_voxels[probe], error,
                                 ENGINE_ERROR_REQUEST))
        {
            return MAX_TREE_ERROR;
        }
    }
    if (probes == 0u)
    {
        return 0L;
    }
    unsigned long long *const keys = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)probes * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (!MAX_TREE_HOST_CHECK(keys != EMBED_NULL, request, error, ENGINE_ERROR_RESOURCE))
    {
        return MAX_TREE_ERROR;
    }
    for (unsigned int probe = 0u; probe < probes; probe += 1u)
    {
        const unsigned int own = nodes->own[request->probe_voxels[probe]];
        request->own_level[probe] = (own == MAX_TREE_ABSENT) ? 0u : nodes->level[own];
        // MAX_TREE_ABSENT in the high word puts a probe that the tree did not admit after every node in the sort
        keys[probe] = ((unsigned long long)own << 32u) | probe;
    }
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(probes) * (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = probes, .order = max_tree_key_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    for (unsigned int at = 0u; at < probes; at += 1u)
    {
        // the low word of a key is the probe's index
        request->sorted[at] = (unsigned int)(keys[at] & 0xFFFFFFFFULL);
    }
    for (unsigned int at = 0u; (at + 1u) < probes; at += 1u)
    {
        const unsigned int one = nodes->own[request->probe_voxels[request->sorted[at]]];
        const unsigned int other = nodes->own[request->probe_voxels[request->sorted[at + 1u]]];
        unsigned int joined = 0u;
        if ((one != MAX_TREE_ABSENT) && (other != MAX_TREE_ABSENT) && (one == other))
        {
            joined = nodes->level[one];
        }
        else if ((one != MAX_TREE_ABSENT) && (other != MAX_TREE_ABSENT) && (nodes->root[one] == nodes->root[other]))
        {
            // every node in (one, other] lies under the LCA, and the LCA's child toward other is one of them
            unsigned int lowest = nodes->level[nodes->parent[one + 1u]];
            for (unsigned int node = one + 2u; node <= other; node += 1u)
            {
                const unsigned int above = nodes->level[nodes->parent[node]];
                lowest = (above < lowest) ? above : lowest;
            }
            joined = lowest;
        }
        request->joined[at] = joined;
    }
    platform_cell_released(keys, (unsigned int)platform_place_g_engine_owner);
    return (long)probes;
}
