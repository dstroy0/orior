// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shaped_field.c: the noise, its transform, the shape, the transform back, and the levels
#include "shaped_field.h"
#include "../fourier/fourier.h"
#include "base/arith/arith.h"
#include "platform/platform.h"

#define SHAPED_FIELD_LEVEL_MOST 255.0

// the distance of a frequency from the center, with each axis over its own length
static double shaped_field_radius(const ShapedFieldCfg *args, unsigned int at)
{
    double squares = 0.0;
    // the last axis changes first
    for (unsigned int axis = args->dims; axis > 0u; axis -= 1u)
    {
        const unsigned int here = at % args->side;
        const double frequency =
            (here >= ((args->side + 1u) / 2u)) ? ((double)here - (double)args->side) : (double)here;
        const double over = frequency / (args->stretched ? (1.0 + (2.0 * ((double)axis - 1.0))) : 1.0);
        squares += over * over;
        at /= args->side;
    }
    return arith_root(squares);
}

// each value as a level of a byte, with the mean at the middle. 1, or 0 where the field does not change
static int shaped_field_levels(const FourierValue *field, unsigned int count, double *levels)
{
    double sum = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sum += field[at].real;
    }
    const double mean = sum / (double)count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        squares += (field[at].real - mean) * (field[at].real - mean);
    }
    const double deviation = arith_root(squares / (double)count);
    for (unsigned int at = 0u; (deviation > 0.0) && (at < count); at += 1u)
    {
        const double level = (((field[at].real - mean) / deviation) * SHAPED_FIELD_LEVELS) + SHAPED_FIELD_MIDDLE;
        levels[at] = arith_clamp(arith_round_even(level), 0.0, SHAPED_FIELD_LEVEL_MOST);
    }
    return deviation > 0.0;
}

int shaped_field_made(const ShapedFieldCfg *args)
{
    FourierPlan plan;
    unsigned int count = 1u;
    if ((args->dims == 0u) || (args->dims > SHAPED_FIELD_DIMS_MOST))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < args->dims; axis += 1u)
    {
        count *= args->side;
    }
    // the cell goes back at the end of this call: the temporary tier
    FourierValue *const field = (FourierValue *)platform_cell_cleared(
        (unsigned long long)count + 1ULL, EMBED_SIZEOF(FourierValue), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = fourier_planned(args->side, args->place, &plan) && (field != EMBED_NULL);
    if (ok)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            field[at].real = pcg64_normal(args->draw);
        }
        fourier_set(&plan, field, args->dims, 0);
        // the center has no distance, and the field has no mean
        field[0] = (FourierValue){0.0, 0.0};
        for (unsigned int at = 1u; at < count; at += 1u)
        {
            const double shape = arith_pow(shaped_field_radius(args, at), -args->slope / 2.0);
            field[at].real *= shape;
            field[at].imaginary *= shape;
        }
        fourier_set(&plan, field, args->dims, 1);
        ok = shaped_field_levels(field, count, args->levels);
    }
    fourier_released(&plan);
    platform_cell_released(field, args->place);
    return ok;
}
