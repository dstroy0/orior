// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_scales.c: the scale strips, the step and the ranks. Each maps the lane's alphabet onto itself and back, and so
// the strip is a bijection on every field that it takes. The strip refuses a field whose samples leave the map. It
// checks every sample before one moves.
//
// The step came from the common factor (the ledger, "Frames apart and a common factor, run in arto itself"). There
// MR-MONO2-8-16x-heart kept its samples on a step of 4, and the crystal of the quotients took 201,203 bytes against
// 380,868. The ranks came from the ledger's entry on uniform noise. There the palette and the labels, each value mapped
// to its rank, took under two thirds of their bytes
#include "../../platform/platform.h"
#include "noise_catalog.h"

#define NOISE_LANE_VALUES 65536u

static int noise_scale_empty(const NoiseField *field)
{
    return (field == (const NoiseField *)0) || (field->samples == (unsigned short *)0) || (field->frames == 0u) ||
           (field->rows == 0u) || (field->columns == 0u);
}

static unsigned long long noise_scale_samples(const NoiseField *field)
{
    return (unsigned long long)field->frames * field->rows * field->columns;
}

static unsigned int noise_divisor(unsigned int left, unsigned int right)
{
    while (right != 0u)
    {
        const unsigned int rest = left % right;
        left = right;
        right = rest;
    }
    return left;
}

int noise_step_read(const NoiseField *field, unsigned short *least, unsigned short *step)
{
    if (noise_scale_empty(field) || (least == (unsigned short *)0) || (step == (unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    unsigned short low = field->samples[0];
    for (unsigned long long at = 1ULL; at < samples; at += 1ULL)
    {
        low = (field->samples[at] < low) ? field->samples[at] : low;
    }
    unsigned int divisor = 0u;
    for (unsigned long long at = 0ULL; (at < samples) && (divisor != 1u); at += 1ULL)
    {
        divisor = noise_divisor((unsigned int)(field->samples[at] - low), divisor);
    }
    *least = low;
    *step = (unsigned short)((divisor == 0u) ? 1u : divisor);
    return 1;
}

int noise_step_stripped(NoiseField *field, unsigned short least, unsigned short step)
{
    if (noise_scale_empty(field) || (step == 0u))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        const unsigned short sample = field->samples[at];
        if ((sample < least) || (((unsigned int)(sample - least) % step) != 0u))
        {
            return 0;
        }
    }
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        field->samples[at] = (unsigned short)((unsigned int)(field->samples[at] - least) / step);
    }
    return 1;
}

int noise_step_restored(NoiseField *field, unsigned short least, unsigned short step)
{
    if (noise_scale_empty(field) || (step == 0u))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        field->samples[at] = (unsigned short)(least + (step * (unsigned int)field->samples[at]));
    }
    return 1;
}

int noise_ranks_read(const NoiseField *field, unsigned short *values, unsigned int *count, unsigned int place)
{
    if (noise_scale_empty(field) || (values == (unsigned short *)0) || (count == (unsigned int *)0))
    {
        return 0;
    }
    unsigned char *const present =
        (unsigned char *)platform_cell_cleared(NOISE_LANE_VALUES, 1ULL, place, PLATFORM_TIER_TEMPORARY);
    if (present == (unsigned char *)0)
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        present[field->samples[at]] = 1u;
    }
    unsigned int found = 0u;
    for (unsigned int value = 0u; value < NOISE_LANE_VALUES; value += 1u)
    {
        if (present[value] != 0u)
        {
            values[found] = (unsigned short)value;
            found += 1u;
        }
    }
    platform_cell_released(present, place);
    *count = found;
    return 1;
}

// The rank of each value, or the count past the last rank for a value that is not present. A count of 65,536 leaves
// no word of 16 bits free for that mark, and so the map holds words of 32 bits
int noise_ranks_stripped(NoiseField *field, const unsigned short *values, unsigned int count, unsigned int place)
{
    if (noise_scale_empty(field) || (values == (const unsigned short *)0) || (count > NOISE_LANE_VALUES))
    {
        return 0;
    }
    unsigned int *const rank = (unsigned int *)platform_cell_taken(
        (unsigned long long)NOISE_LANE_VALUES * sizeof(unsigned int), place, PLATFORM_TIER_TEMPORARY);
    if (rank == (unsigned int *)0)
    {
        return 0;
    }
    for (unsigned int value = 0u; value < NOISE_LANE_VALUES; value += 1u)
    {
        rank[value] = NOISE_LANE_VALUES;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        rank[values[at]] = at;
    }
    const unsigned long long samples = noise_scale_samples(field);
    int ok = 1;
    for (unsigned long long at = 0ULL; ok && (at < samples); at += 1ULL)
    {
        ok = rank[field->samples[at]] != NOISE_LANE_VALUES;
    }
    for (unsigned long long at = 0ULL; ok && (at < samples); at += 1ULL)
    {
        field->samples[at] = (unsigned short)rank[field->samples[at]];
    }
    platform_cell_released(rank, place);
    return ok;
}

int noise_ranks_restored(NoiseField *field, const unsigned short *values, unsigned int count)
{
    if (noise_scale_empty(field) || (values == (const unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        if (field->samples[at] >= count)
        {
            return 0;
        }
    }
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        field->samples[at] = values[field->samples[at]];
    }
    return 1;
}
