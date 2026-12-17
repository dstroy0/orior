// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_level.c: the rules of tower_level.h on the host. Each rule weighs the samples of the level above on each axis
// apart, and a pixel's weight is the product of its two axes' weights. Thus one tap function for each axis serves
// every rule, and a pixel reads only the samples that its weights cover
#include "tower_level.h"
#include "tower_format.h"

static void tower_level_axis(TowerLevelAxis *axis, unsigned int rule, unsigned long long source,
                             unsigned long long target)
{
    axis->rule = rule;
    axis->source = source;
    axis->target = target;
    axis->whole = tower_level_whole(rule, source, target);
}

// 1 where the rule takes the sizes of one level from the level above, with no bound on the whole
static int tower_level_sizes_taken(unsigned int rule, unsigned long long above_rows, unsigned long long above_columns,
                                   unsigned long long rows, unsigned long long columns)
{
    const int sized = (rows != 0ULL) && (columns != 0ULL) && (rows <= above_rows) && (columns <= above_columns) &&
                      (rule != TOWER_LEVEL_NONE) && (rule <= TOWER_LEVEL_LAST);
    const int halved =
        (rule != TOWER_LEVEL_MEAN) || (((2ULL * rows) <= above_rows) && ((2ULL * columns) <= above_columns));
    // each axis's whole is under 2^33 where a size is under 2^32, and their product then fits a word before a check
    const int bounded = (above_rows < (1ULL << 32u)) && (above_columns < (1ULL << 32u));
    return sized && halved && bounded;
}

static unsigned long long tower_level_plane_whole(unsigned int rule, unsigned long long above_rows,
                                                  unsigned long long above_columns, unsigned long long rows,
                                                  unsigned long long columns)
{
    return tower_level_whole(rule, above_rows, rows) * tower_level_whole(rule, above_columns, columns);
}

int tower_level_made(const TowerLevel *level)
{
    if ((level == 0) || (level->above == 0) || (level->out == 0) || (level->planes == 0ULL) ||
        !tower_level_sizes_taken(level->rule, level->above_rows, level->above_columns, level->rows, level->columns) ||
        (tower_level_plane_whole(level->rule, level->above_rows, level->above_columns, level->rows, level->columns) >
         TOWER_LEVEL_WHOLE_MAX))
    {
        return 0;
    }
    TowerLevelAxis rows;
    TowerLevelAxis columns;
    tower_level_axis(&rows, level->rule, level->above_rows, level->rows);
    tower_level_axis(&columns, level->rule, level->above_columns, level->columns);
    const unsigned long long whole = rows.whole * columns.whole;
    const unsigned long long above_plane = level->above_rows * level->above_columns;
    unsigned short *out = level->out;
    for (unsigned long long plane = 0ULL; plane < level->planes; plane += 1ULL)
    {
        const unsigned short *const above = level->above + (plane * above_plane);
        for (unsigned long long row = 0ULL; row < level->rows; row += 1ULL)
        {
            TowerLevelTaps row_taps;
            tower_level_taps(&rows, row, &row_taps);
            for (unsigned long long column = 0ULL; column < level->columns; column += 1ULL)
            {
                TowerLevelTaps column_taps;
                tower_level_taps(&columns, column, &column_taps);
                unsigned long long total = 0ULL;
                for (unsigned long long y = row_taps.first; y <= row_taps.last; y += 1ULL)
                {
                    const unsigned long long row_weight = tower_level_weight(&rows, &row_taps, row, y);
                    const unsigned short *const line = above + (y * level->above_columns);
                    unsigned long long row_total = 0ULL;
                    for (unsigned long long x = column_taps.first; x <= column_taps.last; x += 1ULL)
                    {
                        row_total +=
                            tower_level_weight(&columns, &column_taps, column, x) * (unsigned long long)line[x];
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

int tower_level_coherent(unsigned int rule, unsigned long long source, unsigned long long target)
{
    if (!tower_level_sizes_taken(rule, source, source, target, target))
    {
        return 0;
    }
    TowerLevelAxis axis;
    tower_level_axis(&axis, rule, source, target);
    // The pixels' taps run in order. A sample that two pixels weigh is thus the last tap of one and a tap of the
    // next. A low that is not its own pixel's to weigh breaks the floor too
    unsigned long long weighed_to = 0ULL; // one past the last sample that an earlier pixel weighs
    int coherent = 1;
    for (unsigned long long at = 0ULL; coherent && (at < target); at += 1ULL)
    {
        TowerLevelTaps taps;
        tower_level_taps(&axis, at, &taps);
        coherent = (tower_level_weight(&axis, &taps, at, taps.first) != 0ULL) && (taps.first >= weighed_to);
        for (unsigned long long sample = taps.first; coherent && (sample <= taps.last); sample += 1ULL)
        {
            weighed_to = (tower_level_weight(&axis, &taps, at, sample) != 0ULL) ? (sample + 1ULL) : weighed_to;
        }
    }
    return coherent;
}

// floor(value / whole) for either sign, toward minus infinity
static long long tower_level_floor_div(long long value, long long whole)
{
    const long long quotient = value / whole;
    return (((value % whole) != 0LL) && (value < 0LL)) ? (quotient - 1LL) : quotient;
}

// 1 where the floor assembles on both axes and its sums fit a word
static int tower_level_floor_taken(const TowerLevelFloor *floor, TowerLevelAxis *rows, TowerLevelAxis *columns)
{
    if ((floor == 0) || (floor->values == 0) || (floor->planes == 0ULL) ||
        !tower_level_coherent(floor->rule, floor->above_rows, floor->rows) ||
        !tower_level_coherent(floor->rule, floor->above_columns, floor->columns) ||
        (tower_level_plane_whole(floor->rule, floor->above_rows, floor->above_columns, floor->rows, floor->columns) >=
         TOWER_LEVEL_FLOOR_WHOLE_MAX))
    {
        return 0;
    }
    tower_level_axis(rows, floor->rule, floor->above_rows, floor->rows);
    tower_level_axis(columns, floor->rule, floor->above_columns, floor->columns);
    return 1;
}

// The rule's sum of the differences of pixel (row, column): each tap's two weights times its difference from the
// pixel's low. The low's own difference is 0, and so the sum passes over it. On a coherent floor, each other tap is a
// high that the pixel owns
static long long tower_level_sum(const TowerLevelAxis *rows, const TowerLevelAxis *columns, const int *plane,
                                 unsigned long long row, unsigned long long column)
{
    TowerLevelTaps row_taps;
    TowerLevelTaps column_taps;
    tower_level_taps(rows, row, &row_taps);
    tower_level_taps(columns, column, &column_taps);
    long long sum = 0LL;
    for (unsigned long long y = row_taps.first; y <= row_taps.last; y += 1ULL)
    {
        const long long row_weight = (long long)tower_level_weight(rows, &row_taps, row, y);
        for (unsigned long long x = column_taps.first; (row_weight != 0LL) && (x <= column_taps.last); x += 1ULL)
        {
            const int low = (y == row_taps.first) && (x == column_taps.first);
            const long long weight = row_weight * (long long)tower_level_weight(columns, &column_taps, column, x);
            sum += low ? 0LL : (weight * (long long)plane[(y * columns->source) + x]);
        }
    }
    return sum;
}

// each high of one plane less (`sign` -1) or plus (`sign` 1) the low of the pixel that owns it
static void tower_level_highs(const TowerLevelAxis *rows, const TowerLevelAxis *columns, int *plane, int sign)
{
    for (unsigned long long y = 0ULL; y < rows->source; y += 1ULL)
    {
        const unsigned long long row = tower_level_owner(rows, y);
        TowerLevelTaps row_taps;
        tower_level_taps(rows, row, &row_taps);
        for (unsigned long long x = 0ULL; x < columns->source; x += 1ULL)
        {
            const unsigned long long column = tower_level_owner(columns, x);
            TowerLevelTaps column_taps;
            tower_level_taps(columns, column, &column_taps);
            if ((y != row_taps.first) || (x != column_taps.first))
            {
                const int low = plane[(row_taps.first * columns->source) + column_taps.first];
                plane[(y * columns->source) + x] += (sign < 0) ? -low : low;
            }
        }
    }
}

// each low of one plane plus (`sign` 1) or less (`sign` -1) the rule's rounded sum of its differences
static void tower_level_lows(const TowerLevelAxis *rows, const TowerLevelAxis *columns, int *plane, int sign)
{
    const long long whole = (long long)(rows->whole * columns->whole);
    for (unsigned long long row = 0ULL; row < rows->target; row += 1ULL)
    {
        TowerLevelTaps row_taps;
        tower_level_taps(rows, row, &row_taps);
        for (unsigned long long column = 0ULL; column < columns->target; column += 1ULL)
        {
            TowerLevelTaps column_taps;
            tower_level_taps(columns, column, &column_taps);
            const long long step =
                tower_level_floor_div(tower_level_sum(rows, columns, plane, row, column) + (whole / 2LL), whole);
            int *const low = &plane[(row_taps.first * columns->source) + column_taps.first];
            *low = (int)((long long)*low + ((sign < 0) ? -step : step));
        }
    }
}

int tower_level_lift(const TowerLevelFloor *floor)
{
    TowerLevelAxis rows;
    TowerLevelAxis columns;
    if (!tower_level_floor_taken(floor, &rows, &columns))
    {
        return 0;
    }
    const unsigned long long plane_values = floor->above_rows * floor->above_columns;
    const unsigned long long values = floor->planes * plane_values;
    for (unsigned long long at = 0ULL; at < values; at += 1ULL)
    {
        const long long value = (long long)floor->values[at];
        if ((value >= ENGINE_COEFFICIENT_LIMIT) || (value <= -ENGINE_COEFFICIENT_LIMIT))
        {
            return 0;
        }
    }
    for (unsigned long long plane = 0ULL; plane < floor->planes; plane += 1ULL)
    {
        int *const values_of = floor->values + (plane * plane_values);
        // the highs read the lows as they were, and then the lows read the highs alone
        tower_level_highs(&rows, &columns, values_of, -1);
        tower_level_lows(&rows, &columns, values_of, 1);
    }
    return 1;
}

int tower_level_lower(const TowerLevelFloor *floor)
{
    TowerLevelAxis rows;
    TowerLevelAxis columns;
    if (!tower_level_floor_taken(floor, &rows, &columns))
    {
        return 0;
    }
    const unsigned long long plane_values = floor->above_rows * floor->above_columns;
    for (unsigned long long plane = 0ULL; plane < floor->planes; plane += 1ULL)
    {
        int *const values_of = floor->values + (plane * plane_values);
        tower_level_lows(&rows, &columns, values_of, -1);
        tower_level_highs(&rows, &columns, values_of, 1);
    }
    return 1;
}
