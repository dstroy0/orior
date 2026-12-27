// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_points.c: the readers of coordinate terms, the clips and the impulses. A point leaves the value of its nearer
// row neighbor in place of its sample. A coder expects that value there, and the point's own value pays for the
// rest.
//
// The impulses need a bound on a departure from the noise. The transfer line cannot give it on every set. On HeLa every
// static pixel sat at one dark level. No line through one level has a slope (the ledger, "The line of HeLa's transfer
// sums over the static pixels").
//
// The bound thus reads the field's own departures. Tukey's far-out fence, Q3 + 3 (Q3 - Q1), marks a value far out of
// the middle half of a set (Tukey, Exploratory Data Analysis, 1977). It takes no constant from the sets that the sieve
// measures
#include "../../../platform/platform.h"
#include "noise_catalog.h"

#define NOISE_DEPARTURES 65536u

static int noise_points_empty(const NoiseField *field)
{
    return (field == (const NoiseField *)0) || (field->samples == (unsigned short *)0) || (field->frames == 0u) ||
           (field->rows == 0u) || (field->columns == 0u);
}

// The prediction is the neighbor in the row nearer the sample, the left one on a tie. At an end the prediction takes
// the neighbor there, and in a row of one column the sample itself. A mean of both neighbors would put half an impulse
// into each neighbor's departure, and the fence would mark the neighbors too. The nearer neighbor of a sample beside an
// impulse lies on its other side. A sample on an edge meets the neighbor on its own side of the edge
static unsigned int noise_row_prediction(const unsigned short *row, unsigned int columns, unsigned int column)
{
    if (columns == 1u)
    {
        return row[0];
    }
    if (column == 0u)
    {
        return row[1];
    }
    if (column == (columns - 1u))
    {
        return row[column - 1u];
    }
    const unsigned int sample = row[column];
    const unsigned int left = row[column - 1u];
    const unsigned int right = row[column + 1u];
    const unsigned int to_left = (sample >= left) ? (sample - left) : (left - sample);
    const unsigned int to_right = (sample >= right) ? (sample - right) : (right - sample);
    return (to_right < to_left) ? right : left;
}

static void noise_point_put(NoisePoint *points, unsigned long long room, unsigned long long *count, unsigned int frame,
                            unsigned int row, unsigned int column, unsigned short value)
{
    if (*count < room)
    {
        points[*count] = (NoisePoint){.frame = frame, .row = row, .column = column, .value = value};
    }
    *count += 1ULL;
}

int noise_clips_read(const NoiseField *field, unsigned short top, NoisePoint *points, unsigned long long room,
                     unsigned long long *count)
{
    if (noise_points_empty(field) || (count == (unsigned long long *)0) ||
        ((points == (NoisePoint *)0) && (room != 0ULL)))
    {
        return 0;
    }
    *count = 0ULL;
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    for (unsigned int frame = 0u; frame < field->frames; frame += 1u)
    {
        for (unsigned int row = 0u; row < field->rows; row += 1u)
        {
            const unsigned short *const line =
                &field->samples[(frame * plane) + ((unsigned long long)row * field->columns)];
            for (unsigned int column = 0u; column < field->columns; column += 1u)
            {
                if ((line[column] == 0u) || (line[column] == top))
                {
                    const unsigned int expected = noise_row_prediction(line, field->columns, column);
                    noise_point_put(points, room, count, frame, row, column, (unsigned short)(line[column] - expected));
                }
            }
        }
    }
    return 1;
}

// the magnitude of a sample's departure from its row neighbors, an exact integer under 65,536
static unsigned int noise_departure(const unsigned short *line, unsigned int columns, unsigned int column)
{
    const unsigned int expected = noise_row_prediction(line, columns, column);
    return (line[column] >= expected) ? (line[column] - expected) : (expected - line[column]);
}

// The least magnitude whose running count reaches `rank`, counted from 1. That is the exact quantile of the census,
// with no mean of two values and no fraction
static unsigned long long noise_census_rank(const unsigned long long *census, unsigned long long rank)
{
    unsigned long long seen = 0ULL;
    for (unsigned int magnitude = 0u; magnitude < NOISE_DEPARTURES; magnitude += 1u)
    {
        seen += census[magnitude];
        if (seen >= rank)
        {
            return magnitude;
        }
    }
    return NOISE_DEPARTURES - 1u;
}

int noise_impulses_read(const NoiseField *field, NoisePoint *points, unsigned long long room, unsigned long long *count,
                        unsigned int place)
{
    if (noise_points_empty(field) || (count == (unsigned long long *)0) ||
        ((points == (NoisePoint *)0) && (room != 0ULL)))
    {
        return 0;
    }
    unsigned long long *const census = (unsigned long long *)platform_cell_cleared(
        NOISE_DEPARTURES, EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY);
    if (census == (unsigned long long *)0)
    {
        return 0;
    }
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    const unsigned long long lines = (unsigned long long)field->frames * field->rows;
    for (unsigned long long at = 0ULL; at < lines; at += 1ULL)
    {
        const unsigned short *const line = &field->samples[at * field->columns];
        for (unsigned int column = 0u; column < field->columns; column += 1u)
        {
            census[noise_departure(line, field->columns, column)] += 1ULL;
        }
    }
    // the quartiles at the ranks n / 4 and 3 n / 4, each rounded up, as the least count that reaches them
    const unsigned long long samples = lines * field->columns;
    const unsigned long long first = noise_census_rank(census, (samples + 3ULL) / 4ULL);
    const unsigned long long third = noise_census_rank(census, ((3ULL * samples) + 3ULL) / 4ULL);
    platform_cell_released(census, place);
    const unsigned long long fence = third + (3ULL * (third - first));
    *count = 0ULL;
    for (unsigned int frame = 0u; frame < field->frames; frame += 1u)
    {
        for (unsigned int row = 0u; row < field->rows; row += 1u)
        {
            const unsigned short *const line =
                &field->samples[(frame * plane) + ((unsigned long long)row * field->columns)];
            for (unsigned int column = 0u; column < field->columns; column += 1u)
            {
                if (noise_departure(line, field->columns, column) > fence)
                {
                    const unsigned int expected = noise_row_prediction(line, field->columns, column);
                    noise_point_put(points, room, count, frame, row, column, (unsigned short)(line[column] - expected));
                }
            }
        }
    }
    return 1;
}
