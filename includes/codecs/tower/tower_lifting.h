// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_lifting.h: the 5/3 step of the tower along one axis, and the plan of its floors. The device's kernels and the
// host's lift (tower_host.c) read this one text. Thus the host and the device give the same coefficients, and no second
// copy of the transform exists
#ifndef TOWER_LIFTING_H
#define TOWER_LIFTING_H

#include "../../file_defs/kcr/tower_format.h"
#include "embed_types.h"

// One step of the tower. It holds the region of a floor over the strides of the whole extent, its values, and the axis
// that the step lifts
typedef struct TowerStep
{
    unsigned long long extent[4];
    unsigned long long stride[4];
    unsigned long long count;
    unsigned int axis;
} TowerStep;

// the floors that an extent takes at max. Each floor halves every extent. An extent below 2^64 reaches 1 in 64
#define TOWER_FLOORS_MAX 65u

// the floors of a tower, from the whole extent up, and their count
typedef struct TowerFloors
{
    TowerStep step[TOWER_FLOORS_MAX];
    unsigned int count;
} TowerFloors;

#ifdef __cplusplus
extern "C"
{
#endif

    // The floors of `extent`: each halves every extent, the odd one up, until each reaches 1
    void tower_floors(const unsigned long long *extent, TowerFloors *floors);

#ifdef __cplusplus
}
#endif

// floor(value / 2^shift) for either sign, toward minus infinity
EMBED_HOST_DEVICE static inline long long tower_floor_shift(long long value, unsigned int shift)
{
    return (value >= 0LL) ? (value >> shift) : -(((-value) + (1LL << shift) - 1LL) >> shift);
}

// The lane where the line of `index` starts, with the place along the step's axis into `along`
EMBED_HOST_DEVICE static inline unsigned long long tower_line(const TowerStep *step, unsigned long long index,
                                                              unsigned long long *along)
{
    unsigned long long offset = 0ULL;
    unsigned long long rest = index;
    for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
    {
        const unsigned long long digit = rest % step->extent[axis - 1u];
        rest /= step->extent[axis - 1u];
        offset += digit * step->stride[axis - 1u];
        if ((axis - 1u) == step->axis)
        {
            *along = digit;
        }
    }
    return offset - (*along * step->stride[step->axis]);
}

EMBED_HOST_DEVICE static inline long long tower_high(const int *from, unsigned long long line,
                                                     unsigned long long stride, unsigned long long length,
                                                     unsigned long long j)
{
    const long long left = from[line + (2ULL * j * stride)];
    const long long right = ((2ULL * j + 2ULL) < length) ? (long long)from[line + ((2ULL * j + 2ULL) * stride)] : left;
    return (long long)from[line + ((2ULL * j + 1ULL) * stride)] - tower_floor_shift(left + right, 1u);
}

// The forward step's value at `along` on the line that starts at `line`: the lows of the line first and its highs
// after them. The device's walk and the host's lines both read it
EMBED_HOST_DEVICE static inline long long tower_forward_at(const int *from, unsigned long long line,
                                                           unsigned long long stride, unsigned long long length,
                                                           unsigned long long along)
{
    const unsigned long long lows = (length + 1ULL) / 2ULL;
    const unsigned long long highs = length / 2ULL;
    if (along >= lows)
    {
        return tower_high(from, line, stride, length, along - lows);
    }
    const long long before = (along > 0ULL) ? tower_high(from, line, stride, length, along - 1ULL)
                                            : tower_high(from, line, stride, length, 0ULL);
    const long long after = (along < highs) ? tower_high(from, line, stride, length, along) : before;
    return (long long)from[line + (2ULL * along * stride)] + tower_floor_shift(before + after + 2LL, 2u);
}

// The forward step from `from` into `to` for the indexes from `first` on, `jump` apart. A value past
// ENGINE_COEFFICIENT_LIMIT sets `*overflow`
EMBED_HOST_DEVICE static inline void tower_forward_span(const int *from, int *to, TowerStep step,
                                                        unsigned int *overflow, unsigned long long first,
                                                        unsigned long long jump)
{
    for (unsigned long long index = first; index < step.count; index += jump)
    {
        unsigned long long along = 0ULL;
        const unsigned long long line = tower_line(&step, index, &along);
        const unsigned long long stride = step.stride[step.axis];
        const long long value = tower_forward_at(from, line, stride, step.extent[step.axis], along);
        if ((value >= ENGINE_COEFFICIENT_LIMIT) || (value <= -ENGINE_COEFFICIENT_LIMIT))
        {
#if defined(__CUDA_ARCH__)
            atomicOr(overflow, 1u);
#else
            *overflow |= 1u;
#endif
        }
        to[line + (along * stride)] = (int)value;
    }
}

EMBED_HOST_DEVICE static inline long long tower_even(const int *from, unsigned long long line,
                                                     unsigned long long stride, unsigned long long lows,
                                                     unsigned long long highs, unsigned long long i)
{
    const long long before = (long long)from[line + ((lows + ((i > 0ULL) ? (i - 1ULL) : 0ULL)) * stride)];
    const long long after = (i < highs) ? (long long)from[line + ((lows + i) * stride)] : before;
    return (long long)from[line + (i * stride)] - tower_floor_shift(before + after + 2LL, 2u);
}

// The inverse step's value at `along` on the line that starts at `line`
EMBED_HOST_DEVICE static inline long long tower_inverse_at(const int *from, unsigned long long line,
                                                           unsigned long long stride, unsigned long long length,
                                                           unsigned long long along)
{
    const unsigned long long lows = (length + 1ULL) / 2ULL;
    const unsigned long long highs = length / 2ULL;
    const unsigned long long j = along / 2ULL;
    if ((along % 2ULL) == 0ULL)
    {
        return tower_even(from, line, stride, lows, highs, j);
    }
    const long long left = tower_even(from, line, stride, lows, highs, j);
    const long long right = ((2ULL * j + 2ULL) < length) ? tower_even(from, line, stride, lows, highs, j + 1ULL) : left;
    return (long long)from[line + ((lows + j) * stride)] + tower_floor_shift(left + right, 1u);
}

// The inverse step from `from` into `to` for the indexes from `first` on, `jump` apart
EMBED_HOST_DEVICE static inline void tower_inverse_span(const int *from, int *to, TowerStep step,
                                                        unsigned long long first, unsigned long long jump)
{
    for (unsigned long long index = first; index < step.count; index += jump)
    {
        unsigned long long along = 0ULL;
        const unsigned long long line = tower_line(&step, index, &along);
        const unsigned long long stride = step.stride[step.axis];
        to[line + (along * stride)] = (int)tower_inverse_at(from, line, stride, step.extent[step.axis], along);
    }
}

// The region of the step copied from `from` into `to` for the indexes from `first` on, `jump` apart
EMBED_HOST_DEVICE static inline void tower_copy_span(const int *from, int *to, TowerStep step, unsigned long long first,
                                                     unsigned long long jump)
{
    for (unsigned long long index = first; index < step.count; index += jump)
    {
        unsigned long long along = 0ULL;
        const unsigned long long lane = tower_line(&step, index, &along) + (along * step.stride[step.axis]);
        to[lane] = from[lane];
    }
}

#endif
