// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_readers.c: the readers of the shapes that need no bound of their own: the page, the depths and the scalar.
// Each reads the field as it stands, after the terms that the sieve kept before it. A page read after a kept page thus
// reads what the first page left. A coordinate needs a bound on a departure from the noise, and has no reader yet.
//
// The walks run along the rows of each frame, the order of the samples in memory. A sum over the frames thus keeps one
// word for each pixel or column in a cell, and no walk strides across the frames
#include "../../../platform/platform.h"
#include "noise_catalog.h"

static int noise_field_empty(const NoiseField *field)
{
    return (field == (const NoiseField *)0) || (field->samples == (unsigned short *)0) || (field->frames == 0u) ||
           (field->rows == 0u) || (field->columns == 0u);
}

static unsigned short noise_rounded_mean(unsigned long long sum, unsigned long long count)
{
    return (unsigned short)((sum + (count / 2ULL)) / count);
}

unsigned short noise_field_level(const NoiseField *field)
{
    if (noise_field_empty(field))
    {
        return 0u;
    }
    const unsigned long long samples = (unsigned long long)field->frames * field->rows * field->columns;
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < samples; at += 1ULL)
    {
        sum += field->samples[at];
    }
    return noise_rounded_mean(sum, samples);
}

int noise_page_read(const NoiseField *field, unsigned short level, unsigned short *page, unsigned int place)
{
    if (noise_field_empty(field) || (page == (unsigned short *)0))
    {
        return 0;
    }
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    unsigned long long *const sums = (unsigned long long *)platform_cell_cleared(
        plane, EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY);
    if (sums == (unsigned long long *)0)
    {
        return 0;
    }
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        const unsigned short *const samples = &field->samples[frame * plane];
        for (unsigned long long at = 0ULL; at < plane; at += 1ULL)
        {
            sums[at] += samples[at];
        }
    }
    for (unsigned long long at = 0ULL; at < plane; at += 1ULL)
    {
        page[at] = (unsigned short)(noise_rounded_mean(sums[at], field->frames) - level);
    }
    platform_cell_released(sums, place);
    return 1;
}

// The rows and the frames: each line lies whole in memory, and its sum needs no cell
static void noise_lines_read(const NoiseField *field, unsigned int axis, unsigned short level, unsigned short *values)
{
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        const unsigned short *const samples = &field->samples[frame * plane];
        unsigned long long frame_sum = 0ULL;
        for (unsigned long long row = 0ULL; row < field->rows; row += 1ULL)
        {
            unsigned long long row_sum = 0ULL;
            for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
            {
                row_sum += samples[(row * field->columns) + column];
            }
            frame_sum += row_sum;
            if (axis == NOISE_AXIS_ROW)
            {
                values[(frame * field->rows) + row] =
                    (unsigned short)(noise_rounded_mean(row_sum, field->columns) - level);
            }
        }
        if (axis == NOISE_AXIS_FRAME)
        {
            values[frame] = (unsigned short)(noise_rounded_mean(frame_sum, plane) - level);
        }
    }
}

int noise_depth_read(const NoiseField *field, unsigned int axis, unsigned short level, unsigned short *values,
                     unsigned int place)
{
    if (noise_field_empty(field) || (values == (unsigned short *)0) || (axis >= NOISE_AXES))
    {
        return 0;
    }
    if (axis != NOISE_AXIS_COLUMN)
    {
        noise_lines_read(field, axis, level, values);
        return 1;
    }
    // a column runs across the rows, and so its sum gathers in a cell as the walk goes down the rows
    unsigned long long *const sums = (unsigned long long *)platform_cell_taken(
        (unsigned long long)field->columns * EMBED_SIZEOF(unsigned long long), place, PLATFORM_TIER_TEMPORARY);
    if (sums == (unsigned long long *)0)
    {
        return 0;
    }
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        const unsigned short *const samples = &field->samples[frame * plane];
        for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
        {
            sums[column] = 0ULL;
        }
        for (unsigned long long row = 0ULL; row < field->rows; row += 1ULL)
        {
            for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
            {
                sums[column] += samples[(row * field->columns) + column];
            }
        }
        for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
        {
            values[(frame * field->columns) + column] =
                (unsigned short)(noise_rounded_mean(sums[column], field->rows) - level);
        }
    }
    platform_cell_released(sums, place);
    return 1;
}

int noise_pages_read(const NoiseField *field, unsigned int parts, unsigned short *pages, unsigned int place)
{
    if (noise_field_empty(field) || (pages == (unsigned short *)0) || (parts == 0u) || ((field->frames % parts) != 0u))
    {
        return 0;
    }
    const unsigned int frames = field->frames / parts;
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    int ok = 1;
    for (unsigned int part = 0u; ok && (part < parts); part += 1u)
    {
        const NoiseField run = {.samples = &field->samples[(unsigned long long)part * frames * plane],
                                .frames = frames,
                                .rows = field->rows,
                                .columns = field->columns};
        ok = noise_page_read(&run, 0u, &pages[part * plane], place);
    }
    return ok;
}

// The lower median by halves over the lane: 16 counts of the run, each a plain walk that the compiler makes wide. A
// census of the run would clear 65,536 words for a run of a few hundred samples
static unsigned short noise_lower_median(const unsigned short *samples, unsigned int count)
{
    unsigned int low = 0u;
    unsigned int high = 65535u;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        unsigned int below = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            below += (samples[at] <= middle) ? 1u : 0u;
        }
        // the half rounds up, and so twice the count needs no wider word
        if (below >= (count - (count / 2u)))
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return (unsigned short)low;
}

int noise_row_medians_read(const NoiseField *field, unsigned int parts, unsigned short *values)
{
    if (noise_field_empty(field) || (values == (unsigned short *)0) || (parts == 0u) ||
        ((field->columns % parts) != 0u))
    {
        return 0;
    }
    const unsigned int span = field->columns / parts;
    const unsigned long long runs = (unsigned long long)field->frames * field->rows * parts;
    for (unsigned long long run = 0ULL; run < runs; run += 1ULL)
    {
        values[run] = noise_lower_median(&field->samples[run * span], span);
    }
    return 1;
}
