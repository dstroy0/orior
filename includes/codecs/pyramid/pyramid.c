// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pyramid.c: the rules of pyramid.h. Each rule weighs the pixels of the level above on each axis apart, and a pixel's
// weight is the product of its two axes' weights. Thus one tap function for each axis serves every rule, and a pixel
// reads only the pixels of the level above that its weights cover
#include "pyramid.h"

// The weights of one pixel sum to the whole, and a value is at most 65535. A whole at or under 2^47 thus keeps each
// sum under 2^63
#define PYRAMID_WHOLE_MAX (1ULL << 47u)

// The taps of one axis: from `source` pixels to `target` pixels, the rule's weights for target pixel `at`. They
// cover the pixels `first` to `last` of the source, and they sum to `whole`
typedef struct
{
    unsigned int rule;
    unsigned long long source;
    unsigned long long target;
    unsigned long long at;
    unsigned long long first;
    unsigned long long last;
    unsigned long long whole;
    // linear alone: the two pixels and the weight of the second
    unsigned long long low;
    unsigned long long high;
    unsigned long long fraction;
} PyramidTaps;

// The whole of one axis's weights. Linear puts the center of target pixel j at ((2j + 1) source - target) / (2 target)
// source pixels. Its weights are thus in halves of a target pixel. Area measures each span in units of
// 1 / (source x target), where a target pixel is `source` units long. Mean adds two pixels
static unsigned long long pyramid_axis_whole(unsigned int rule, unsigned long long source, unsigned long long target)
{
    return (rule == PYRAMID_RULE_LINEAR) ? (2ULL * target) : ((rule == PYRAMID_RULE_AREA) ? source : 2ULL);
}

static void pyramid_taps(PyramidTaps *taps, unsigned long long at)
{
    const unsigned long long source = taps->source;
    const unsigned long long target = taps->target;
    taps->at = at;
    if (taps->rule == PYRAMID_RULE_LINEAR)
    {
        // the target is at most the source, and so the center is never left of the first source pixel
        const unsigned long long place = ((2ULL * at) + 1ULL) * source - target;
        const unsigned long long low = place / taps->whole;
        taps->fraction = place - (low * taps->whole);
        taps->low = (low < source) ? low : (source - 1ULL);
        taps->high = ((low + 1ULL) < source) ? (low + 1ULL) : (source - 1ULL);
        taps->first = taps->low;
        taps->last = taps->high;
    }
    else if (taps->rule == PYRAMID_RULE_AREA)
    {
        taps->first = (at * source) / target;
        taps->last = ((((at + 1ULL) * source) - 1ULL) / target);
    }
    else
    {
        taps->first = 2ULL * at;
        taps->last = (2ULL * at) + 1ULL;
    }
}

// the weight of source pixel `pixel`, one of the taps' pixels
static unsigned long long pyramid_weight(const PyramidTaps *taps, unsigned long long pixel)
{
    if (taps->rule == PYRAMID_RULE_LINEAR)
    {
        // at the last pixel the two taps are one pixel, and its weight is then the whole
        return ((pixel == taps->low) ? (taps->whole - taps->fraction) : 0ULL) +
               ((pixel == taps->high) ? taps->fraction : 0ULL);
    }
    if (taps->rule == PYRAMID_RULE_AREA)
    {
        const unsigned long long start = taps->at * taps->source;
        const unsigned long long end = start + taps->source;
        const unsigned long long pixel_start = pixel * taps->target;
        const unsigned long long pixel_end = pixel_start + taps->target;
        const unsigned long long from = (pixel_start > start) ? pixel_start : start;
        const unsigned long long to = (pixel_end < end) ? pixel_end : end;
        return (to > from) ? (to - from) : 0ULL;
    }
    return 1ULL;
}

static int pyramid_sizes_taken(const PyramidLevel *level)
{
    const int sized = (level->above != 0) && (level->out != 0) && (level->planes != 0ULL) && (level->rows != 0ULL) &&
                      (level->columns != 0ULL) && (level->rows <= level->above_rows) &&
                      (level->columns <= level->above_columns) && (level->rule != PYRAMID_RULE_NONE) &&
                      (level->rule <= PYRAMID_RULE_LAST);
    const int halved = (level->rule != PYRAMID_RULE_MEAN) || (((2ULL * level->rows) <= level->above_rows) &&
                                                              ((2ULL * level->columns) <= level->above_columns));
    // each axis's whole is under 2^33 where a size is under 2^32, and their product then fits a word before the check
    const int bounded = (level->above_rows < (1ULL << 32u)) && (level->above_columns < (1ULL << 32u));
    if (!(sized && halved && bounded))
    {
        return 0;
    }
    const unsigned long long whole = pyramid_axis_whole(level->rule, level->above_rows, level->rows) *
                                     pyramid_axis_whole(level->rule, level->above_columns, level->columns);
    return whole <= PYRAMID_WHOLE_MAX;
}

int pyramid_level_made(const PyramidLevel *level)
{
    if ((level == 0) || !pyramid_sizes_taken(level))
    {
        return 0;
    }
    PyramidTaps rows = {level->rule,
                        level->above_rows,
                        level->rows,
                        0ULL,
                        0ULL,
                        0ULL,
                        pyramid_axis_whole(level->rule, level->above_rows, level->rows),
                        0ULL,
                        0ULL,
                        0ULL};
    PyramidTaps columns = {level->rule,
                           level->above_columns,
                           level->columns,
                           0ULL,
                           0ULL,
                           0ULL,
                           pyramid_axis_whole(level->rule, level->above_columns, level->columns),
                           0ULL,
                           0ULL,
                           0ULL};
    const unsigned long long whole = rows.whole * columns.whole;
    const unsigned long long above_plane = level->above_rows * level->above_columns;
    unsigned short *out = level->out;
    for (unsigned long long plane = 0ULL; plane < level->planes; plane += 1ULL)
    {
        const unsigned short *const above = level->above + (plane * above_plane);
        for (unsigned long long row = 0ULL; row < level->rows; row += 1ULL)
        {
            pyramid_taps(&rows, row);
            for (unsigned long long column = 0ULL; column < level->columns; column += 1ULL)
            {
                pyramid_taps(&columns, column);
                unsigned long long total = 0ULL;
                for (unsigned long long y = rows.first; y <= rows.last; y += 1ULL)
                {
                    const unsigned long long row_weight = pyramid_weight(&rows, y);
                    const unsigned short *const line = above + (y * level->above_columns);
                    unsigned long long row_total = 0ULL;
                    for (unsigned long long x = columns.first; x <= columns.last; x += 1ULL)
                    {
                        row_total += pyramid_weight(&columns, x) * (unsigned long long)line[x];
                    }
                    total += row_weight * row_total;
                }
                *out = (unsigned short)((total + (whole / 2ULL)) / whole);
                out += 1;
            }
        }
    }
    return 1;
}
