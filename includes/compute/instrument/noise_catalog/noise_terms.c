// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_terms.c: the strip and the restore of a term in the 16-bit lane, and the sieve. The strip and the restore share
// one walk, and only the sign differs. A sum modulo 65,536 undoes a difference modulo 65,536 for every pair of words,
// which Strip.lean's `lane_restore_strip` proves. No sample can then fall out of the lane
#include "noise_catalog.h"

// The length of a depth's axis. The frame axis holds one value in each frame. Along that axis the Lean's depth reads
// its value at the frame's own index, and one value per frame renders the same field
static unsigned long long noise_axis_length(const NoiseField *field, unsigned int axis)
{
    if (axis == NOISE_AXIS_ROW)
    {
        return field->rows;
    }
    return (axis == NOISE_AXIS_COLUMN) ? field->columns : 1ULL;
}

// The term may touch the field only where every sample it names lies in it. The walk below then never reads past the
// caller's arrays, and a refusal leaves the field whole
static int noise_term_fits(const NoiseField *field, const NoiseTerm *term)
{
    if ((field == (const NoiseField *)0) || (term == (const NoiseTerm *)0) || (field->samples == (unsigned short *)0))
    {
        return 0;
    }
    if (term->shape == NOISE_SHAPE_COORDINATE)
    {
        if ((term->points == (const NoisePoint *)0) && (term->point_count != 0ULL))
        {
            return 0;
        }
        for (unsigned long long at = 0ULL; at < term->point_count; at += 1ULL)
        {
            const NoisePoint *const point = &term->points[at];
            if ((point->frame >= field->frames) || (point->row >= field->rows) || (point->column >= field->columns))
            {
                return 0;
            }
        }
        return 1;
    }
    if (term->shape >= NOISE_SHAPE_NONE)
    {
        return 0;
    }
    if ((term->shape == NOISE_SHAPE_DEPTH) && (term->axis >= NOISE_AXES))
    {
        return 0;
    }
    if (term->parts > 1u)
    {
        // a part that does not divide its axis would leave the last run short, and its values would lie past the array
        const int pages = (term->shape == NOISE_SHAPE_PAGE) && ((field->frames % term->parts) == 0u);
        const int spans = (term->shape == NOISE_SHAPE_DEPTH) && (term->axis == NOISE_AXIS_ROW) &&
                          ((field->columns % term->parts) == 0u);
        if (!pages && !spans)
        {
            return 0;
        }
    }
    return term->values != (const unsigned short *)0;
}

// the value of a page, depth or scalar term at one place
static unsigned short noise_term_value(const NoiseField *field, const NoiseTerm *term, unsigned long long frame,
                                       unsigned long long row, unsigned long long column)
{
    if (term->shape == NOISE_SHAPE_PAGE)
    {
        const unsigned long long part = (term->parts > 1u) ? (frame / (field->frames / term->parts)) : 0ULL;
        return term->values[(((part * field->rows) + row) * field->columns) + column];
    }
    if (term->parts > 1u)
    {
        const unsigned long long part = column / (field->columns / term->parts);
        return term->values[(((frame * field->rows) + row) * term->parts) + part];
    }
    if (term->shape == NOISE_SHAPE_SCALAR)
    {
        return term->values[frame];
    }
    unsigned long long index = 0ULL;
    if (term->axis == NOISE_AXIS_ROW)
    {
        index = row;
    }
    else if (term->axis == NOISE_AXIS_COLUMN)
    {
        index = column;
    }
    return term->values[(frame * noise_axis_length(field, term->axis)) + index];
}

// Each sample plus `sign` times the term, where `sign` is 1 or 65,535. In the lane 65,535 is -1, and so one walk
// serves the strip and the restore
static int noise_term_applied(NoiseField *field, const NoiseTerm *term, unsigned int sign)
{
    if (!noise_term_fits(field, term))
    {
        return 0;
    }
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    if (term->shape == NOISE_SHAPE_COORDINATE)
    {
        for (unsigned long long at = 0ULL; at < term->point_count; at += 1ULL)
        {
            const NoisePoint *const point = &term->points[at];
            unsigned short *const sample =
                &field->samples[(point->frame * plane) + ((unsigned long long)point->row * field->columns) +
                                point->column];
            *sample = (unsigned short)(*sample + (sign * point->value));
        }
        return 1;
    }
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        unsigned short *const page = &field->samples[frame * plane];
        for (unsigned long long row = 0ULL; row < field->rows; row += 1ULL)
        {
            for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
            {
                unsigned short *const sample = &page[(row * field->columns) + column];
                *sample = (unsigned short)(*sample + (sign * noise_term_value(field, term, frame, row, column)));
            }
        }
    }
    return 1;
}

int noise_term_stripped(NoiseField *field, const NoiseTerm *term)
{
    return noise_term_applied(field, term, 65535u);
}

int noise_term_restored(NoiseField *field, const NoiseTerm *term)
{
    return noise_term_applied(field, term, 1u);
}

int noise_term_lowest(const NoiseField *field, const NoiseTerm *term, long long *lowest)
{
    if ((lowest == (long long *)0) || (term == (const NoiseTerm *)0) || (term->shape == NOISE_SHAPE_COORDINATE) ||
        !noise_term_fits(field, term))
    {
        return 0;
    }
    long long least = 65535LL;
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        const unsigned short *const page = &field->samples[frame * plane];
        for (unsigned long long row = 0ULL; row < field->rows; row += 1ULL)
        {
            for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
            {
                const long long rest = (long long)page[(row * field->columns) + column] -
                                       (long long)noise_term_value(field, term, frame, row, column);
                least = (rest < least) ? rest : least;
            }
        }
    }
    *lowest = least;
    return 1;
}

// Strip.lean's `sieve` and `kept`, one offer at a time. The caller prices each offer with the terms it kept before, and
// so the sieve can only hold a count that a real split reached
int noise_sieve_offered(NoiseSieve *sieve, unsigned long long offer)
{
    const unsigned int at = sieve->offered;
    sieve->offered += 1u;
    if (offer >= sieve->held)
    {
        return 0;
    }
    sieve->held = offer;
    sieve->kept[sieve->kept_count] = at;
    sieve->kept_count += 1u;
    return 1;
}
