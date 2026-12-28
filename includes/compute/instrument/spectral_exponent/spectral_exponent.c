// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// spectral_exponent.c: the power by its frequency into the bands, and the line through their logarithms
#include "spectral_exponent.h"
#include "../fourier/fourier.h"
#include "base/arith/arith.h"
#include "platform/platform.h"

// The bounds of the bands, whole frequencies with no two alike. Band `at` goes from bound `at` to below the next one
typedef struct
{
    double bounds[SPECTRAL_BANDS];
    double sums[SPECTRAL_BANDS];
    unsigned int held[SPECTRAL_BANDS];
    unsigned int count;
} SpectralBands;

static void spectral_bounds(double highest, SpectralBands *bands)
{
    const double first = arith_log10(SPECTRAL_LOW);
    const double step = (arith_log10(highest) - first) / ((double)SPECTRAL_BANDS - 1.0);
    *bands = (SpectralBands){.count = 0u};
    for (unsigned int at = 0u; at < SPECTRAL_BANDS; at += 1u)
    {
        const double power = ((at + 1u) == SPECTRAL_BANDS) ? arith_log10(highest) : (first + ((double)at * step));
        const double bound = arith_round_even(arith_pow(10.0, power));
        if ((bands->count == 0u) || (bound > bands->bounds[bands->count - 1u]))
        {
            bands->bounds[bands->count] = bound;
            bands->count += 1u;
        }
    }
}

// the power at a frequency into its band, where it has one
static void spectral_added(SpectralBands *bands, double frequency, double power)
{
    if ((bands->count < 2u) || (frequency < bands->bounds[0]) || (frequency >= bands->bounds[bands->count - 1u]))
    {
        return;
    }
    unsigned int low = 0u;
    unsigned int high = bands->count - 1u;
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past = bands->bounds[middle] > frequency;
        high = past ? middle : high;
        low = past ? low : middle;
    }
    bands->sums[low] += power;
    bands->held[low] += 1u;
}

// less the slope of the line of least squares through the logarithms of the bands
static SpectralAnswer spectral_fitted(const SpectralBands *bands, double *exponent)
{
    double across[SPECTRAL_BANDS];
    double up[SPECTRAL_BANDS];
    double middle = 0.0;
    double height = 0.0;
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at + 1u) < bands->count; at += 1u)
    {
        if (bands->held[at] != 0u)
        {
            across[count] = arith_log10(arith_root(bands->bounds[at] * bands->bounds[at + 1u]));
            up[count] = arith_log10(bands->sums[at] / (double)bands->held[at]);
            middle += across[count];
            height += up[count];
            count += 1u;
        }
    }
    if (count < SPECTRAL_BANDS_LEAST)
    {
        return SPECTRAL_NONE;
    }
    middle /= (double)count;
    height /= (double)count;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        products += (across[at] - middle) * (up[at] - height);
        squares += (across[at] - middle) * (across[at] - middle);
    }
    *exponent = -(products / squares);
    return SPECTRAL_MADE;
}

// The values less their mean as the start of a transform. 1, or 0 where they do not change
static int spectral_centered(const double *values, unsigned int count, FourierValue *line)
{
    double sum = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sum += values[at];
    }
    const double mean = sum / (double)count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        line[at] = (FourierValue){.real = values[at] - mean};
        squares += line[at].real * line[at].real;
    }
    return squares > 0.0;
}

static double spectral_power(FourierValue value)
{
    return (value.real * value.real) + (value.imaginary * value.imaginary);
}

SpectralAnswer spectral_exponent_line(const double *values, unsigned int count, unsigned int place, double *exponent)
{
    FourierPlan plan;
    // the cells go back at the end of this call: the temporary tier
    FourierValue *const line = (FourierValue *)platform_cell_cleared(
        (unsigned long long)count + 1ULL, EMBED_SIZEOF(FourierValue), place, PLATFORM_TIER_TEMPORARY);
    const int ok = fourier_planned(count, place, &plan) && (line != EMBED_NULL);
    SpectralAnswer answer = ok ? SPECTRAL_NONE : SPECTRAL_NO_ROOM;
    // the last frequency of a line of real values is half its length
    if (ok && ((count / 2u) > 4u) && spectral_centered(values, count, line))
    {
        SpectralBands bands;
        fourier_line(&plan, line, 0);
        spectral_bounds((double)(count / 2u), &bands);
        for (unsigned int at = 1u; at <= (count / 2u); at += 1u)
        {
            spectral_added(&bands, (double)at, spectral_power(line[at]));
        }
        answer = spectral_fitted(&bands, exponent);
    }
    fourier_released(&plan);
    platform_cell_released(line, place);
    return answer;
}

// the distance of a value of the transform from the center of frequency
static double spectral_radius(unsigned int at, unsigned int side, unsigned int dims)
{
    double squares = 0.0;
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        const double here = (double)(at % side);
        // the upper half of an axis has the frequencies below zero
        const double frequency = ((at % side) >= ((side + 1u) / 2u)) ? (here - (double)side) : here;
        squares += frequency * frequency;
        at /= side;
    }
    return arith_root(squares);
}

SpectralAnswer spectral_exponent_set(const double *values, unsigned int side, unsigned int dims, unsigned int place,
                                     double *exponent)
{
    FourierPlan plan;
    unsigned int count = 1u;
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        count *= side;
    }
    // the cell goes back at the end of this call: the temporary tier
    FourierValue *const line = (FourierValue *)platform_cell_cleared(
        (unsigned long long)count + 1ULL, EMBED_SIZEOF(FourierValue), place, PLATFORM_TIER_TEMPORARY);
    const int ok = fourier_planned(side, place, &plan) && (line != EMBED_NULL);
    SpectralAnswer answer = ok ? SPECTRAL_NONE : SPECTRAL_NO_ROOM;
    if (ok && ((double)side > (2.0 * SPECTRAL_LOW)) && spectral_centered(values, count, line))
    {
        SpectralBands bands;
        fourier_set(&plan, line, dims, 0);
        // the furthest value is the corner, half a side from the center on each axis
        spectral_bounds(arith_root((double)dims) * (double)(side / 2u), &bands);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            spectral_added(&bands, spectral_radius(at, side, dims), spectral_power(line[at]));
        }
        answer = spectral_fitted(&bands, exponent);
    }
    fourier_released(&plan);
    platform_cell_released(line, place);
    return answer;
}
