// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_tower.c: the lattice of a frame, its lift by the 5/3 of the engine, and the groups of its levels
#include "exact_counts_frames.h"

void exact_tower_plan(const unsigned long long extent[4], ExactTower *tower)
{
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        tower->extent[axis] = extent[axis];
    }
    tower->stride[3] = 1ULL;
    tower->stride[2] = extent[3];
    tower->stride[1] = extent[2] * extent[3];
    tower->stride[0] = extent[1] * extent[2] * extent[3];
    tower_floors(extent, &tower->plan);
}

// The engine's 5/3 on the host, `line` the tower's scratch (tower_host_scratch_ints): 1, or 0 where a coefficient
// passes the limit
int exact_tower_lift(const ExactTower *tower, int *values, int *line)
{
    unsigned int floors = 0u;
    return tower_host_lift(tower->extent, values, line, &floors) == 0L;
}

void exact_tower_lower(const ExactTower *tower, int *values, int *line)
{
    (void)tower_host_lower(tower->extent, values, line);
}

// the indexes of one subband in raster order, after the `n` that `index` holds already: the count of both
static unsigned long long exact_frames_subband(const ExactTower *tower, const unsigned long long origin[4],
                                               const unsigned long long size[4], unsigned long long *index,
                                               unsigned long long n)
{
    for (unsigned long long t = 0ULL; t < size[0]; t += 1ULL)
    {
        for (unsigned long long z = 0ULL; z < size[1]; z += 1ULL)
        {
            for (unsigned long long y = 0ULL; y < size[2]; y += 1ULL)
            {
                for (unsigned long long x = 0ULL; x < size[3]; x += 1ULL)
                {
                    index[n] = ((origin[0] + t) * tower->stride[0]) + ((origin[1] + z) * tower->stride[1]) +
                               ((origin[2] + y) * tower->stride[2]) + ((origin[3] + x) * tower->stride[3]);
                    n += 1ULL;
                }
            }
        }
    }
    return n;
}

// F2 by decomposition level, as C0 takes it: the root, then each floor from the coarsest, the subbands of a floor one
// group
int exact_frames_tower(ExactCountsCtx *counts, const ExactTower *tower, const int *values, unsigned long long *index,
                       ExactCountsBound *bound)
{
    unsigned long long origin[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long size[4];
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        size[axis] = (tower->plan.count == 0u)
                         ? tower->extent[axis]
                         : ((tower->plan.step[tower->plan.count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    if (!exact_counts_group(counts, values, index, exact_frames_subband(tower, origin, size, index, 0ULL), bound))
    {
        return 0;
    }
    for (unsigned int level = tower->plan.count; level > 0u; level -= 1u)
    {
        const unsigned long long *extent = tower->plan.step[level - 1u].extent;
        const unsigned int split = tower_split(extent);
        unsigned long long n = 0ULL;
        for (unsigned int high = 1u; high < 16u; high += 1u)
        {
            if ((high & ~split) == 0u)
            {
                tower_subband(extent, split, high, origin, size);
                n = exact_frames_subband(tower, origin, size, index, n);
            }
        }
        if (!exact_counts_group(counts, values, index, n, bound))
        {
            return 0;
        }
    }
    return 1;
}

// The groups of a lifted frame, as F2 takes them: the root, then each floor's subbands from the coarsest. `index`
// gets their indexes in order and `starts` the first of each, with the end after them. The count of groups
unsigned int exact_frames_groups(const ExactTower *tower, unsigned long long *index, unsigned long long *starts)
{
    unsigned long long origin[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long size[4];
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        size[axis] = (tower->plan.count == 0u)
                         ? tower->extent[axis]
                         : ((tower->plan.step[tower->plan.count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    unsigned int groups = 0u;
    starts[0] = 0ULL;
    unsigned long long n = exact_frames_subband(tower, origin, size, index, 0ULL);
    groups += 1u;
    starts[groups] = n;
    for (unsigned int level = tower->plan.count; level > 0u; level -= 1u)
    {
        const unsigned long long *extent = tower->plan.step[level - 1u].extent;
        const unsigned int split = tower_split(extent);
        for (unsigned int high = 1u; high < 16u; high += 1u)
        {
            if ((high & ~split) == 0u)
            {
                tower_subband(extent, split, high, origin, size);
                n = exact_frames_subband(tower, origin, size, index, n);
            }
        }
        groups += 1u;
        starts[groups] = n;
    }
    return groups;
}
