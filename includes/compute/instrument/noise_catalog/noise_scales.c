// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_scales.c: the scale strips, the step and the ranks. Each maps the lane's alphabet onto itself and back, and so
// the strip is a bijection on every field that it takes. The strip refuses a field whose samples leave the map. It
// checks every sample before one moves.
//
// The step came from the common factor (the ledger, "Frames apart and a common factor, run in arto itself"). There
// MR-MONO2-8-16x-heart kept its samples on a step of 4, and the crystal of the quotients took 201,203 bytes against
// 380,868. The ranks came from the ledger's entry on uniform noise. There the palette and the labels, each value mapped
// to its rank, took under two thirds of their bytes.
//
// The sites and the remainders came from the 40 camera raws (the ledger, "The 40 camera raws against the general
// coders"). The ranks at each site of the mosaic gave the least bytes on 29 of the 40. On the HUAWEI VOG-L29, three
// sites keep a step of 4, and the fourth leaves it 92,749 times. Its quotients and remainders ended under xz.
//
// The bands of rows came from the controls of the sites (the ledger, "Seven noise categories and the readout of a
// detector"). On HST ACS and Keck LRIS the ranks in bands took fewer bytes than the ranks at each site
#include "../../../platform/platform.h"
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

static int noise_side_held(unsigned int side)
{
    return (side != 0u) && (side <= NOISE_MOSAIC_SIDE_MOST);
}

// How the ranks split a field: into the sites of a mosaic of `side`, or into `bands` of rows where that is not 0. One
// walk serves both, since a band is a site whose columns and rows all follow each other
typedef struct
{
    unsigned int side;
    unsigned int bands;
} NoiseSplit;

static unsigned int noise_split_sites(const NoiseSplit *split)
{
    return (split->bands != 0u) ? split->bands : (split->side * split->side);
}

static int noise_split_held(const NoiseField *field, const NoiseSplit *split)
{
    return (split->bands != 0u) ? ((split->bands <= NOISE_RANK_BANDS_MOST) && (split->bands <= field->rows))
                                : noise_side_held(split->side);
}

// The first row of a band: the least row r with r * bands / rows at the band. Past the last band, the count of the rows
static unsigned int noise_band_row(const NoiseField *field, unsigned int bands, unsigned int band)
{
    return (unsigned int)((((unsigned long long)field->rows * band) + bands - 1ULL) / bands);
}

// The samples of one site, frame by frame: the rows and the columns from the site's own remainders, by steps of the
// side. Each site loop thus visits its own samples alone, with no division at a sample
typedef struct
{
    unsigned long long frame;
    unsigned int row;
    unsigned int column;
    unsigned int side;
    unsigned int first_column;
    unsigned int first_row;
    unsigned int rows_end;
} NoiseSiteWalk;

static NoiseSiteWalk noise_site_walk(const NoiseField *field, const NoiseSplit *split, unsigned int site)
{
    const unsigned int side = split->side;
    if (split->bands != 0u)
    {
        const unsigned int first = noise_band_row(field, split->bands, site);
        const NoiseSiteWalk band = {0ULL, first, 0u, 1u, 0u, first, noise_band_row(field, split->bands, site + 1u)};
        return band;
    }
    const NoiseSiteWalk walk = {0ULL, site / side, site % side, side, site % side, site / side, field->rows};
    return walk;
}

// The place of the walk's sample in the field. Past the last frame, the count of the samples
static unsigned long long noise_site_at(const NoiseField *field, const NoiseSiteWalk *walk)
{
    if ((walk->frame >= field->frames) || (walk->row >= walk->rows_end) || (walk->column >= field->columns))
    {
        return noise_scale_samples(field);
    }
    return (((walk->frame * field->rows) + walk->row) * field->columns) + walk->column;
}

static void noise_site_next(const NoiseField *field, NoiseSiteWalk *walk)
{
    walk->column += walk->side;
    if (walk->column >= field->columns)
    {
        walk->column = walk->first_column;
        walk->row += walk->side;
    }
    if (walk->row >= walk->rows_end)
    {
        walk->row = walk->first_row;
        walk->frame += 1ULL;
    }
}

int noise_step_read(const NoiseField *field, unsigned int side, unsigned short *least, unsigned short *steps)
{
    if (noise_scale_empty(field) || !noise_side_held(side) || (least == (unsigned short *)0) ||
        (steps == (unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    unsigned short low = field->samples[0];
    for (unsigned long long at = 1ULL; at < samples; at += 1ULL)
    {
        low = (field->samples[at] < low) ? field->samples[at] : low;
    }
    const NoiseSplit split = {side, 0u};
    for (unsigned int site = 0u; site < noise_split_sites(&split); site += 1u)
    {
        unsigned int divisor = 0u;
        NoiseSiteWalk walk = noise_site_walk(field, &split, site);
        for (unsigned long long at = noise_site_at(field, &walk); (at < samples) && (divisor != 1u);
             at = noise_site_at(field, &walk))
        {
            divisor = noise_divisor((unsigned int)(field->samples[at] - low), divisor);
            noise_site_next(field, &walk);
        }
        steps[site] = (unsigned short)((divisor == 0u) ? 1u : divisor);
    }
    *least = low;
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

int noise_remainders_stripped(NoiseField *field, unsigned short least, unsigned short step, unsigned short *remainders)
{
    if (noise_scale_empty(field) || (step == 0u) || (remainders == (unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        if (field->samples[at] < least)
        {
            return 0;
        }
    }
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        const unsigned int offset = (unsigned int)(field->samples[at] - least);
        remainders[at] = (unsigned short)(offset % step);
        field->samples[at] = (unsigned short)(offset / step);
    }
    return 1;
}

int noise_remainders_restored(NoiseField *field, unsigned short least, unsigned short step,
                              const unsigned short *remainders)
{
    if (noise_scale_empty(field) || (step == 0u) || (remainders == (const unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        if (remainders[at] >= step)
        {
            return 0;
        }
    }
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        field->samples[at] =
            (unsigned short)(least + (step * (unsigned int)field->samples[at]) + (unsigned int)remainders[at]);
    }
    return 1;
}

static int noise_split_read(const NoiseField *field, const NoiseSplit *split, unsigned short *values,
                            unsigned int *counts, unsigned int place)
{
    if (noise_scale_empty(field) || !noise_split_held(field, split) || (values == (unsigned short *)0) ||
        (counts == (unsigned int *)0))
    {
        return 0;
    }
    unsigned char *const present =
        (unsigned char *)platform_cell_taken(NOISE_LANE_VALUES, place, PLATFORM_TIER_TEMPORARY);
    if (present == (unsigned char *)0)
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned int site = 0u; site < noise_split_sites(split); site += 1u)
    {
        for (unsigned int value = 0u; value < NOISE_LANE_VALUES; value += 1u)
        {
            present[value] = 0u;
        }
        NoiseSiteWalk walk = noise_site_walk(field, split, site);
        for (unsigned long long at = noise_site_at(field, &walk); at < samples; at = noise_site_at(field, &walk))
        {
            present[field->samples[at]] = 1u;
            noise_site_next(field, &walk);
        }
        unsigned short *const site_values = &values[(unsigned long long)site * NOISE_SITE_VALUES];
        unsigned int found = 0u;
        for (unsigned int value = 0u; value < NOISE_LANE_VALUES; value += 1u)
        {
            if (present[value] != 0u)
            {
                site_values[found] = (unsigned short)value;
                found += 1u;
            }
        }
        counts[site] = found;
    }
    platform_cell_released(present, place);
    return 1;
}

// The rank of each value of one site, or the count past the last rank for a value that is not present there. A count
// of 65,536 leaves no word of 16 bits free for that mark, and so the map holds words of 32 bits
static void noise_site_ranks(unsigned int *rank, const unsigned short *site_values, unsigned int count)
{
    for (unsigned int value = 0u; value < NOISE_LANE_VALUES; value += 1u)
    {
        rank[value] = NOISE_LANE_VALUES;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        rank[site_values[at]] = at;
    }
}

// The ranks of every sample of the field, site by site. Where `write` is 0, the pass checks alone that each sample is
// among its site's values. 1, or 0 where one is not
static int noise_ranks_pass(NoiseField *field, const NoiseSplit *split, const unsigned short *values,
                            const unsigned int *counts, unsigned int *rank, int write)
{
    const unsigned long long samples = noise_scale_samples(field);
    int ok = 1;
    for (unsigned int site = 0u; ok && (site < noise_split_sites(split)); site += 1u)
    {
        noise_site_ranks(rank, &values[(unsigned long long)site * NOISE_SITE_VALUES], counts[site]);
        NoiseSiteWalk walk = noise_site_walk(field, split, site);
        for (unsigned long long at = noise_site_at(field, &walk); ok && (at < samples);
             at = noise_site_at(field, &walk))
        {
            const unsigned int one = rank[field->samples[at]];
            ok = one != NOISE_LANE_VALUES;
            field->samples[at] = (ok && write) ? (unsigned short)one : field->samples[at];
            noise_site_next(field, &walk);
        }
    }
    return ok;
}

static int noise_split_stripped(NoiseField *field, const NoiseSplit *split, const unsigned short *values,
                                const unsigned int *counts, unsigned int place)
{
    if (noise_scale_empty(field) || !noise_split_held(field, split) || (values == (const unsigned short *)0) ||
        (counts == (const unsigned int *)0))
    {
        return 0;
    }
    for (unsigned int site = 0u; site < noise_split_sites(split); site += 1u)
    {
        if (counts[site] > NOISE_SITE_VALUES)
        {
            return 0;
        }
    }
    unsigned int *const rank = (unsigned int *)platform_cell_taken(
        (unsigned long long)NOISE_LANE_VALUES * EMBED_SIZEOF(unsigned int), place, PLATFORM_TIER_TEMPORARY);
    if (rank == (unsigned int *)0)
    {
        return 0;
    }
    // the first pass checks every sample before the second moves one. A refusal thus leaves the field as it came
    const int ok = noise_ranks_pass(field, split, values, counts, rank, 0) &&
                   noise_ranks_pass(field, split, values, counts, rank, 1);
    platform_cell_released(rank, place);
    return ok;
}

static int noise_split_restored(NoiseField *field, const NoiseSplit *split, const unsigned short *values,
                                const unsigned int *counts)
{
    if (noise_scale_empty(field) || !noise_split_held(field, split) || (values == (const unsigned short *)0) ||
        (counts == (const unsigned int *)0))
    {
        return 0;
    }
    const unsigned long long samples = noise_scale_samples(field);
    for (unsigned int site = 0u; site < noise_split_sites(split); site += 1u)
    {
        NoiseSiteWalk walk = noise_site_walk(field, split, site);
        for (unsigned long long at = noise_site_at(field, &walk); at < samples; at = noise_site_at(field, &walk))
        {
            if (field->samples[at] >= counts[site])
            {
                return 0;
            }
            noise_site_next(field, &walk);
        }
    }
    for (unsigned int site = 0u; site < noise_split_sites(split); site += 1u)
    {
        const unsigned short *const site_values = &values[(unsigned long long)site * NOISE_SITE_VALUES];
        NoiseSiteWalk walk = noise_site_walk(field, split, site);
        for (unsigned long long at = noise_site_at(field, &walk); at < samples; at = noise_site_at(field, &walk))
        {
            field->samples[at] = site_values[field->samples[at]];
            noise_site_next(field, &walk);
        }
    }
    return 1;
}

int noise_ranks_read(const NoiseField *field, unsigned int side, unsigned short *values, unsigned int *counts,
                     unsigned int place)
{
    const NoiseSplit split = {side, 0u};
    return noise_split_read(field, &split, values, counts, place);
}

int noise_ranks_stripped(NoiseField *field, unsigned int side, const unsigned short *values, const unsigned int *counts,
                         unsigned int place)
{
    const NoiseSplit split = {side, 0u};
    return noise_split_stripped(field, &split, values, counts, place);
}

int noise_ranks_restored(NoiseField *field, unsigned int side, const unsigned short *values, const unsigned int *counts)
{
    const NoiseSplit split = {side, 0u};
    return noise_split_restored(field, &split, values, counts);
}

// a count of 0 would read as a mosaic of side 0, which the walk refuses. The bands thus need no check of their own
int noise_band_ranks_read(const NoiseField *field, unsigned int bands, unsigned short *values, unsigned int *counts,
                          unsigned int place)
{
    const NoiseSplit split = {0u, bands};
    return noise_split_read(field, &split, values, counts, place);
}

int noise_band_ranks_stripped(NoiseField *field, unsigned int bands, const unsigned short *values,
                              const unsigned int *counts, unsigned int place)
{
    const NoiseSplit split = {0u, bands};
    return noise_split_stripped(field, &split, values, counts, place);
}

int noise_band_ranks_restored(NoiseField *field, unsigned int bands, const unsigned short *values,
                              const unsigned int *counts)
{
    const NoiseSplit split = {0u, bands};
    return noise_split_restored(field, &split, values, counts);
}
