// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_tower.c: the engine's 5/3 tower on the host: its plan, its lift and its lower, to the coefficients of tower.cu
#include "kcr_internal.h"

long long kcr_floor_shift(long long value, unsigned int shift)
{
    return (value >= 0LL) ? (value >> shift) : -(((-value) + (1LL << shift) - 1LL) >> shift);
}

void kcr_tower_plan(const unsigned long long extent[4], KcrTower *tower)
{
    tower->stride[3] = 1ULL;
    tower->stride[2] = extent[3];
    tower->stride[1] = extent[2] * extent[3];
    tower->stride[0] = extent[1] * extent[2] * extent[3];
    unsigned long long at[4];
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        tower->extent[axis] = extent[axis];
        at[axis] = extent[axis];
    }
    tower->count = 0u;
    while (((at[0] > 1ULL) || (at[1] > 1ULL) || (at[2] > 1ULL) || (at[3] > 1ULL)) && (tower->count < KCR_FLOORS_MAX))
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            tower->floor[tower->count].extent[axis] = at[axis];
            at[axis] = (at[axis] + 1ULL) / 2ULL;
        }
        tower->count += 1u;
    }
}

void kcr_tower_limit(KcrTower *tower, unsigned int floors)
{
    tower->count = (floors < tower->count) ? floors : tower->count;
}

// The 5/3 forward step of one line, as tower_forward_span. The highs come first from the evens, then the lows from the
// highs. An index past either end reads that end. Returns 1 where each coefficient stays inside KCR_COEFFICIENT_LIMIT,
// as tower_forward_span flags it. Returns 0 where one reaches it, and the line is then no crystal
static unsigned int kcr_line_forward(const int *in, int *out, unsigned long long length)
{
    const unsigned long long lows = (length + 1ULL) / 2ULL;
    const unsigned long long highs = length / 2ULL;
    unsigned int inside = 1u;
    for (unsigned long long j = 0ULL; j < highs; j += 1ULL)
    {
        const long long left = in[2ULL * j];
        const long long right = ((2ULL * j + 2ULL) < length) ? (long long)in[2ULL * j + 2ULL] : left;
        const long long high = (long long)in[2ULL * j + 1ULL] - kcr_floor_shift(left + right, 1u);
        inside &= ((high < KCR_COEFFICIENT_LIMIT) && (high > -KCR_COEFFICIENT_LIMIT)) ? 1u : 0u;
        out[lows + j] = (int)high;
    }
    for (unsigned long long i = 0ULL; i < lows; i += 1ULL)
    {
        const long long before = out[lows + ((i > 0ULL) ? (i - 1ULL) : 0ULL)];
        const long long after = (i < highs) ? (long long)out[lows + i] : before;
        const long long low = (long long)in[2ULL * i] + kcr_floor_shift(before + after + 2LL, 2u);
        inside &= ((low < KCR_COEFFICIENT_LIMIT) && (low > -KCR_COEFFICIENT_LIMIT)) ? 1u : 0u;
        out[i] = (int)low;
    }
    return inside;
}

static void kcr_line_inverse(const int *in, int *out, unsigned long long length)
{
    const unsigned long long lows = (length + 1ULL) / 2ULL;
    const unsigned long long highs = length / 2ULL;
    for (unsigned long long i = 0ULL; i < lows; i += 1ULL)
    {
        const long long before = in[lows + ((i > 0ULL) ? (i - 1ULL) : 0ULL)];
        const long long after = (i < highs) ? (long long)in[lows + i] : before;
        out[2ULL * i] = (int)((long long)in[i] - kcr_floor_shift(before + after + 2LL, 2u));
    }
    for (unsigned long long j = 0ULL; j < highs; j += 1ULL)
    {
        const long long left = out[2ULL * j];
        const long long right = ((2ULL * j + 2ULL) < length) ? (long long)out[2ULL * j + 2ULL] : left;
        out[2ULL * j + 1ULL] = (int)((long long)in[lows + j] + kcr_floor_shift(left + right, 1u));
    }
}

// Every line of the region `region` along `axis`, gathered into `line`, stepped, and scattered back. 1, or 0 where a
// forward step reached the coefficient limit on any line
static unsigned int kcr_axis_step(const KcrTower *tower, const unsigned long long region[4], unsigned int axis,
                                  int *values, int *line, int forward)
{
    unsigned int inside = 1u;
    const unsigned long long length = region[axis];
    const unsigned long long stride = tower->stride[axis];
    int *stepped = line + length;
    unsigned long long span[4];
    for (unsigned int other = 0u; other < 4u; other += 1u)
    {
        span[other] = (other == axis) ? 1ULL : region[other];
    }
    for (unsigned long long t = 0ULL; t < span[0]; t += 1ULL)
    {
        for (unsigned long long z = 0ULL; z < span[1]; z += 1ULL)
        {
            for (unsigned long long y = 0ULL; y < span[2]; y += 1ULL)
            {
                for (unsigned long long x = 0ULL; x < span[3]; x += 1ULL)
                {
                    const unsigned long long base = (t * tower->stride[0]) + (z * tower->stride[1]) +
                                                    (y * tower->stride[2]) + (x * tower->stride[3]);
                    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
                    {
                        line[at] = values[base + (at * stride)];
                    }
                    if (forward != 0)
                    {
                        inside &= kcr_line_forward(line, stepped, length);
                    }
                    else
                    {
                        kcr_line_inverse(line, stepped, length);
                    }
                    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
                    {
                        values[base + (at * stride)] = stepped[at];
                    }
                }
            }
        }
    }
    return inside;
}

int kcr_tower_lift(const KcrTower *tower, int *values, int *line)
{
    for (unsigned int level = 0u; level < tower->count; level += 1u)
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            if ((tower->floor[level].extent[axis] >= 2ULL) &&
                (kcr_axis_step(tower, tower->floor[level].extent, axis, values, line, 1) == 0u))
            {
                return 0;
            }
        }
    }
    return 1;
}

void kcr_tower_lower(const KcrTower *tower, int *values, int *line)
{
    for (unsigned int level = tower->count; level > 0u; level -= 1u)
    {
        for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
        {
            if (tower->floor[level - 1u].extent[axis - 1u] >= 2ULL)
            {
                (void)kcr_axis_step(tower, tower->floor[level - 1u].extent, axis - 1u, values, line, 0);
            }
        }
    }
}
