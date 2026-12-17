// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_host.c: the plan of the tower's floors, its subbands, and its lift and lower on the host. The 5/3 step is
// tower_lifting.h's, the one that the device's kernels run, in the order of tower_lift and tower_lower. Thus a host
// with no device gives the engine's coefficients, and no second transform exists. The host also lifts by a ruleset of
// TowerLiftingStep, which the device does not
#include "tower_format.h"
#include "tower_lifting.h"

void tower_floors(const unsigned long long *extent, TowerFloors *floors)
{
    floors->count = 0u;
    TowerStep step;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        step.extent[axis] = extent[axis];
    }
    step.stride[3] = 1ULL;
    step.stride[2] = extent[3];
    step.stride[1] = extent[2] * extent[3];
    step.stride[0] = extent[1] * extent[2] * extent[3];
    step.count = 0ULL;
    step.axis = 0u;
    // each floor halves every extent, and so the floors stop inside TOWER_FLOORS_MAX
    while (((step.extent[0] > 1ULL) || (step.extent[1] > 1ULL) || (step.extent[2] > 1ULL) || (step.extent[3] > 1ULL)) &&
           (floors->count < TOWER_FLOORS_MAX))
    {
        step.count = step.extent[0] * step.extent[1] * step.extent[2] * step.extent[3];
        floors->step[floors->count] = step;
        floors->count += 1u;
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            step.extent[axis] = (step.extent[axis] + 1ULL) / 2ULL;
        }
    }
}

unsigned int tower_split(const unsigned long long extent[4])
{
    unsigned int mask = 0u;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if (extent[axis] >= 2ULL)
        {
            mask |= 1u << axis;
        }
    }
    return mask;
}

void tower_subband(const unsigned long long extent[4], unsigned int split, unsigned int high,
                   unsigned long long origin[4], unsigned long long size[4])
{
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        const unsigned int bit = 1u << axis;
        if ((split & bit) == 0u)
        {
            origin[axis] = 0ULL;
            size[axis] = extent[axis];
        }
        else if ((high & bit) != 0u)
        {
            origin[axis] = (extent[axis] + 1ULL) / 2ULL;
            size[axis] = extent[axis] / 2ULL;
        }
        else
        {
            origin[axis] = 0ULL;
            size[axis] = (extent[axis] + 1ULL) / 2ULL;
        }
    }
}

const TowerLiftingStep TOWER_RULESET_97M[2] = {
    {TOWER_BAND_HIGH, -1, 4u, {-1, 0, 1, 2, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 8u, 4u},
    {TOWER_BAND_LOW, 1, 2u, {-1, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0, 0}, 2u, 2u}};

const TowerLiftingStep TOWER_RULESET_137[2] = {
    {TOWER_BAND_HIGH, -1, 4u, {-1, 0, 1, 2, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 8u, 4u},
    {TOWER_BAND_LOW, 1, 4u, {-2, -1, 0, 1, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 16u, 5u}};

// One line by `rules`. Forward, the evens go to the lows and the odds to the highs in `out`, and each step runs in
// order. Inverse, the bands in `in` take each step back, the last first, and interleave into `out`. An index past
// either end of the other band reads that end. 1, or 0 where a forward step takes a coefficient to the limit
static unsigned int tower_host_line(const TowerLiftingStep *rules, unsigned int rule_count, int *in, int *out,
                                    unsigned long long length, int forward)
{
    const unsigned long long lows = (length + 1ULL) / 2ULL;
    const unsigned long long highs = length / 2ULL;
    int *low = (forward != 0) ? out : in;
    int *high = low + lows;
    unsigned int inside = 1u;
    if (forward != 0)
    {
        for (unsigned long long i = 0ULL; i < lows; i += 1ULL)
        {
            low[i] = in[2ULL * i];
        }
        for (unsigned long long j = 0ULL; j < highs; j += 1ULL)
        {
            high[j] = in[(2ULL * j) + 1ULL];
        }
    }
    for (unsigned int listed = 0u; listed < rule_count; listed += 1u)
    {
        const unsigned int index = (forward != 0) ? listed : (rule_count - 1u - listed);
        const TowerLiftingStep *rule = &rules[index];
        int *target = (rule->target == TOWER_BAND_LOW) ? low : high;
        const int *other = (rule->target == TOWER_BAND_LOW) ? high : low;
        const long long target_count = (long long)((rule->target == TOWER_BAND_LOW) ? lows : highs);
        const long long other_count = (long long)((rule->target == TOWER_BAND_LOW) ? highs : lows);
        const long long sign = (forward != 0) ? (long long)rule->sign : -(long long)rule->sign;
        for (long long at = 0LL; (other_count > 0LL) && (at < target_count); at += 1LL)
        {
            long long sum = (long long)rule->rounding;
            for (unsigned int tap = 0u; tap < rule->taps; tap += 1u)
            {
                long long read = at + rule->offset[tap];
                read = (read < 0LL) ? 0LL : ((read >= other_count) ? (other_count - 1LL) : read);
                sum += (long long)rule->weight[tap] * (long long)other[read];
            }
            const long long moved = (long long)target[at] + (sign * tower_floor_shift(sum, rule->shift));
            inside &= ((moved < ENGINE_COEFFICIENT_LIMIT) && (moved > -ENGINE_COEFFICIENT_LIMIT)) ? 1u : 0u;
            target[at] = (int)moved;
        }
    }
    if (forward == 0)
    {
        for (unsigned long long i = 0ULL; i < lows; i += 1ULL)
        {
            out[2ULL * i] = low[i];
        }
        for (unsigned long long j = 0ULL; j < highs; j += 1ULL)
        {
            out[(2ULL * j) + 1ULL] = high[j];
        }
    }
    return inside;
}

// Every line of the step's region along its axis by `rules`, gathered into `line`, stepped into the room after it,
// and scattered back. A line along another axis than x takes its neighbors along x with it, up to TOWER_HOST_BLOCK
// lines. Their values share cache lines, and one gather of them all reads each cache line once. A lone line over a
// stride of a power of two reads each value from a set of the cache that its neighbors evict. 1, or 0 where a
// forward step reached the limit on any line
static unsigned int tower_host_axis(const TowerLiftingStep *rules, unsigned int rule_count, const TowerStep *step,
                                    int *values, int *line, int forward)
{
    unsigned int inside = 1u;
    const unsigned long long length = step->extent[step->axis];
    const unsigned long long stride = step->stride[step->axis];
    unsigned long long span[4];
    for (unsigned int other = 0u; other < 4u; other += 1u)
    {
        span[other] = (other == step->axis) ? 1ULL : step->extent[other];
    }
    // the lines along x lie apart in memory already, and they thus go one at a time
    const unsigned long long block =
        (step->axis == 3u) ? 1ULL : ((span[3] < TOWER_HOST_BLOCK) ? span[3] : TOWER_HOST_BLOCK);
    int *const stepped = line + (block * length);
    for (unsigned long long t = 0ULL; t < span[0]; t += 1ULL)
    {
        for (unsigned long long z = 0ULL; z < span[1]; z += 1ULL)
        {
            for (unsigned long long y = 0ULL; y < span[2]; y += 1ULL)
            {
                for (unsigned long long x = 0ULL; x < span[3]; x += block)
                {
                    const unsigned long long base = (t * step->stride[0]) + (z * step->stride[1]) +
                                                    (y * step->stride[2]) + (x * step->stride[3]);
                    const unsigned long long lines = ((span[3] - x) < block) ? (span[3] - x) : block;
                    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
                    {
                        for (unsigned long long one = 0ULL; one < lines; one += 1ULL)
                        {
                            line[(one * length) + at] = values[base + (at * stride) + one];
                        }
                    }
                    for (unsigned long long one = 0ULL; one < lines; one += 1ULL)
                    {
                        int *const in = line + (one * length);
                        int *const out = stepped + (one * length);
                        if (rules != 0)
                        {
                            inside &= tower_host_line(rules, rule_count, in, out, length, forward);
                        }
                        else
                        {
                            // the 5/3 of the device's kernels, value by value along the gathered line
                            for (unsigned long long at = 0ULL; at < length; at += 1ULL)
                            {
                                const long long value = (forward != 0) ? tower_forward_at(in, 0ULL, 1ULL, length, at)
                                                                       : tower_inverse_at(in, 0ULL, 1ULL, length, at);
                                inside &= ((value < ENGINE_COEFFICIENT_LIMIT) && (value > -ENGINE_COEFFICIENT_LIMIT))
                                              ? 1u
                                              : 0u;
                                out[at] = (int)value;
                            }
                        }
                    }
                    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
                    {
                        for (unsigned long long one = 0ULL; one < lines; one += 1ULL)
                        {
                            values[base + (at * stride) + one] = stepped[(one * length) + at];
                        }
                    }
                }
            }
        }
    }
    return inside;
}

unsigned long long tower_host_scratch_ints(const unsigned long long extent[4])
{
    // the first floor's steps span the whole extent, and each later floor's are no longer
    const unsigned long long across = (extent[3] < TOWER_HOST_BLOCK) ? extent[3] : TOWER_HOST_BLOCK;
    unsigned long long ints = 2ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        const unsigned long long lines = (axis == 3u) ? 1ULL : ((across != 0ULL) ? across : 1ULL);
        const unsigned long long need = 2ULL * extent[axis] * lines;
        ints = (need > ints) ? need : ints;
    }
    return ints;
}

long tower_host_lift_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                        unsigned int floors_max, int *values, int *scratch, unsigned int *floors)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    plan.count = (floors_max < plan.count) ? floors_max : plan.count;
    unsigned int overflow = 0u;
    for (unsigned int level = 0u; (level < plan.count) && (overflow == 0u); level += 1u)
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            TowerStep step = plan.step[level];
            if (step.extent[axis] < 2ULL)
            {
                continue;
            }
            step.axis = axis;
            overflow |= (tower_host_axis(rules, rule_count, &step, values, scratch, 1) == 0u) ? 1u : 0u;
        }
    }
    *floors = plan.count;
    return (overflow == 0u) ? 0L : TOWER_ERROR;
}

long tower_host_lower_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                         unsigned int floors_max, int *values, int *scratch)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    plan.count = (floors_max < plan.count) ? floors_max : plan.count;
    for (unsigned int level = plan.count; level > 0u; level -= 1u)
    {
        for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
        {
            TowerStep step = plan.step[level - 1u];
            if (step.extent[axis - 1u] < 2ULL)
            {
                continue;
            }
            step.axis = axis - 1u;
            (void)tower_host_axis(rules, rule_count, &step, values, scratch, 0);
        }
    }
    return 0L;
}

long tower_host_lift(const unsigned long long extent[4], int *values, int *scratch, unsigned int *floors)
{
    return tower_host_lift_by(extent, 0, 0u, TOWER_FLOORS_MAX, values, scratch, floors);
}

long tower_host_lower(const unsigned long long extent[4], int *values, int *scratch)
{
    return tower_host_lower_by(extent, 0, 0u, TOWER_FLOORS_MAX, values, scratch);
}
