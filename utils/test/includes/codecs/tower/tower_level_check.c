// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_level_check.c: the rules of tower_level.c against levels that the check works out by hand. It also holds
// them to a reference that cuts each pixel of both levels into units. Area there counts the units that two pixels
// share. Linear finds each center by the units, and mean adds the 2 x 2 pixels. Sizes that a rule refuses give 0.
//
// The floors: the reference's weights say which sizes assemble, and the call must agree on each pair. On each pair
// that assembles, the lift's low band must equal the rule's level, and the lower must give the values back.
//
//     utils/test/includes/codecs/tower/tower_level_check.sh
#include "../../../../../includes/file_defs/kcr/tower_format.h"
#include "../../../../../includes/file_defs/kcr/tower_level.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_SIDE 64u

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static unsigned short s_above[2u * CHECK_SIDE * CHECK_SIDE];
static unsigned short s_out[2u * CHECK_SIDE * CHECK_SIDE];
static unsigned short s_reference[2u * CHECK_SIDE * CHECK_SIDE];

// the values of the level above: a fixed walk over all 16 bits, the same on every run
static void check_fill(unsigned long long count)
{
    unsigned long long state = 0x2545F4914F6CDD1DULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        state = (state * 6364136223846793005ULL) + 1442695040888963407ULL;
        s_above[at] = (unsigned short)(state >> 48u);
    }
}

// The weight of source pixel `pixel` in target pixel `at` on one axis, by units: the source pixel is `target` units
// long, and the target pixel `source` units. Linear puts the target's center at unit (2 at + 1) source / 2 and each
// source center at unit (2 pixel + 1) target / 2. Its weight is the part of a source pixel's length that the center
// lies from the other tap. It counts in halves of a unit, and keeps the edges
static unsigned long long check_weight(unsigned int rule, unsigned long long source, unsigned long long target,
                                       unsigned long long at, unsigned long long pixel)
{
    if (rule == TOWER_LEVEL_MEAN)
    {
        return ((pixel == (2ULL * at)) || (pixel == ((2ULL * at) + 1ULL))) ? 1ULL : 0ULL;
    }
    if (rule == TOWER_LEVEL_AREA)
    {
        unsigned long long shared = 0ULL;
        for (unsigned long long unit = at * source; unit < ((at + 1ULL) * source); unit += 1ULL)
        {
            shared += ((unit / target) == pixel) ? 1ULL : 0ULL;
        }
        return shared;
    }
    // in halves of a unit: the target's center, and each source pixel's center
    const long long center = (long long)(((2ULL * at) + 1ULL) * source);
    const long long here = (long long)(((2ULL * pixel) + 1ULL) * target);
    const long long step = (long long)(2ULL * target);
    const long long first_center = (long long)target;
    const long long last_center = (long long)(((2ULL * (source - 1ULL)) + 1ULL) * target);
    if (center <= first_center)
    {
        return (pixel == 0ULL) ? (unsigned long long)step : 0ULL;
    }
    if (center >= last_center)
    {
        return (pixel == (source - 1ULL)) ? (unsigned long long)step : 0ULL;
    }
    const long long distance = (center > here) ? (center - here) : (here - center);
    return (distance < step) ? (unsigned long long)(step - distance) : 0ULL;
}

static unsigned long long check_whole(unsigned int rule, unsigned long long source, unsigned long long target)
{
    unsigned long long whole = 0ULL;
    for (unsigned long long pixel = 0ULL; pixel < source; pixel += 1ULL)
    {
        whole += check_weight(rule, source, target, 0ULL, pixel);
    }
    return whole;
}

static void check_reference(unsigned int rule, unsigned long long planes, unsigned long long above_rows,
                            unsigned long long above_columns, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long whole = check_whole(rule, above_rows, rows) * check_whole(rule, above_columns, columns);
    for (unsigned long long plane = 0ULL; plane < planes; plane += 1ULL)
    {
        for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
        {
            for (unsigned long long column = 0ULL; column < columns; column += 1ULL)
            {
                unsigned long long total = 0ULL;
                for (unsigned long long y = 0ULL; y < above_rows; y += 1ULL)
                {
                    for (unsigned long long x = 0ULL; x < above_columns; x += 1ULL)
                    {
                        total += check_weight(rule, above_rows, rows, row, y) *
                                 check_weight(rule, above_columns, columns, column, x) *
                                 s_above[(plane * above_rows * above_columns) + (y * above_columns) + x];
                    }
                }
                s_reference[(plane * rows * columns) + (row * columns) + column] =
                    (unsigned short)((total + (whole / 2ULL)) / whole);
            }
        }
    }
}

static int check_made(unsigned int rule, unsigned long long planes, unsigned long long above_rows,
                      unsigned long long above_columns, unsigned long long rows, unsigned long long columns)
{
    const TowerLevel level = {s_above, planes, above_rows, above_columns, rows, columns, rule, s_out};
    return tower_level_made(&level);
}

// 1 where the rule's level equals the reference's on each pixel
static int check_against(unsigned int rule, unsigned long long above_rows, unsigned long long above_columns,
                         unsigned long long rows, unsigned long long columns)
{
    check_fill(2ULL * above_rows * above_columns);
    check_reference(rule, 2ULL, above_rows, above_columns, rows, columns);
    return check_made(rule, 2ULL, above_rows, above_columns, rows, columns) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_reference,
                       .bytes = (embed_word)(2ULL * rows * columns * EMBED_SIZEOF(unsigned short))) == 0);
}

// the first sample of weight of pixel `at` by the rule's taps: linear's low tap, area's first unit, mean's 2 at
static unsigned long long check_first(unsigned int rule, unsigned long long source, unsigned long long target,
                                      unsigned long long at)
{
    for (unsigned long long pixel = 0ULL; pixel < source; pixel += 1ULL)
    {
        if (check_weight(rule, source, target, at, pixel) != 0ULL)
        {
            return pixel;
        }
    }
    return source;
}

// 1 where the reference's weights say a floor assembles on one axis. No sample has weight in two pixels, and each
// pixel weighs its first sample of weight
static int check_coherent(unsigned int rule, unsigned long long source, unsigned long long target)
{
    if ((rule == TOWER_LEVEL_MEAN) && ((2ULL * target) > source))
    {
        return 0;
    }
    unsigned long long weighed_to = 0ULL;
    for (unsigned long long at = 0ULL; at < target; at += 1ULL)
    {
        unsigned long long first = source;
        for (unsigned long long pixel = 0ULL; pixel < source; pixel += 1ULL)
        {
            if (check_weight(rule, source, target, at, pixel) != 0ULL)
            {
                if ((pixel < weighed_to) || ((first == source) && (pixel != check_first(rule, source, target, at))))
                {
                    return 0;
                }
                first = (first == source) ? pixel : first;
                weighed_to = pixel + 1ULL;
            }
        }
    }
    return 1;
}

static int s_values[2u * CHECK_SIDE * CHECK_SIDE];

// 1 where a floor of the rule over 2 planes of `above_rows` x `above_columns` lifts to the rule's level as its low
// band. The floor must also lower to the values that it lifted
static int check_floor(unsigned int rule, unsigned long long above_rows, unsigned long long above_columns,
                       unsigned long long rows, unsigned long long columns)
{
    const unsigned long long count = 2ULL * above_rows * above_columns;
    check_fill(count);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_values[at] = (int)s_above[at];
    }
    const TowerLevelFloor floor = {s_values, 2ULL, above_rows, above_columns, rows, columns, rule};
    if (!check_made(rule, 2ULL, above_rows, above_columns, rows, columns) || !tower_level_lift(&floor))
    {
        return 0;
    }
    TowerLevelAxis row_axis = {rule, above_rows, rows, tower_level_whole(rule, above_rows, rows)};
    TowerLevelAxis column_axis = {rule, above_columns, columns, tower_level_whole(rule, above_columns, columns)};
    int same = 1;
    for (unsigned long long plane = 0ULL; plane < 2ULL; plane += 1ULL)
    {
        for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
        {
            TowerLevelTaps row_taps;
            tower_level_taps(&row_axis, row, &row_taps);
            for (unsigned long long column = 0ULL; column < columns; column += 1ULL)
            {
                TowerLevelTaps column_taps;
                tower_level_taps(&column_axis, column, &column_taps);
                const int low = s_values[(plane * above_rows * above_columns) + (row_taps.first * above_columns) +
                                         column_taps.first];
                same = same && (low == (int)s_out[(plane * rows * columns) + (row * columns) + column]);
            }
        }
    }
    int back = tower_level_lower(&floor);
    for (unsigned long long at = 0ULL; back && (at < count); at += 1ULL)
    {
        back = (s_values[at] == (int)s_above[at]);
    }
    return same && back;
}

int program_main(int count, char **words)
{
    (void)words;
    if (count != 1)
    {
        return 2;
    }
    // a 2 x 4 plane, halved: each rule's sums by hand
    static const unsigned short small[8] = {0, 1, 2, 3, 10, 13, 20, 21};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = small, .bytes = EMBED_SIZEOF(small));
    // mean: (0 + 1 + 10 + 13 + 2) / 4 = 6 and (2 + 3 + 20 + 21 + 2) / 4 = 12
    check_line("mean", "a 2 x 4 plane halves to 6 and 12",
               check_made(TOWER_LEVEL_MEAN, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // area at an exact half is the mean
    check_line("area", "an exact half is the mean",
               check_made(TOWER_LEVEL_AREA, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // linear at an exact half sits between the four pixels, each a quarter: the mean
    check_line("linear", "an exact half is the mean",
               check_made(TOWER_LEVEL_LINEAR, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // 3 to 2 on x: the centers sit at 0.25 and 1.75 source pixels. Row 0 gives (0 x 3 + 1) / 4 and (1 + 2 x 3) / 4
    static const unsigned short three[3] = {0, 4, 8};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = three, .bytes = EMBED_SIZEOF(three));
    check_line("linear", "3 pixels to 2 give 1 and 7",
               check_made(TOWER_LEVEL_LINEAR, 1ULL, 1ULL, 3ULL, 1ULL, 2ULL) && (s_out[0] == 1u) && (s_out[1] == 7u));
    // area 3 to 2: (0 x 2 + 4 x 1) / 3 = 1.33 and (4 x 1 + 8 x 2) / 3 = 6.67
    check_line("area", "3 pixels to 2 give 1 and 7",
               check_made(TOWER_LEVEL_AREA, 1ULL, 1ULL, 3ULL, 1ULL, 2ULL) && (s_out[0] == 1u) && (s_out[1] == 7u));
    // rounding: 1, 2 to 1 pixel is 1.5, and half goes up
    static const unsigned short half[2] = {1, 2};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = half, .bytes = EMBED_SIZEOF(half));
    check_line("linear", "a sum at an exact half rounds up",
               check_made(TOWER_LEVEL_LINEAR, 1ULL, 1ULL, 2ULL, 1ULL, 1ULL) && (s_out[0] == 2u));

    check_fill(2ULL * 9ULL * 13ULL);
    const int same = check_made(TOWER_LEVEL_LINEAR, 2ULL, 9ULL, 13ULL, 9ULL, 13ULL) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_above,
                                 .bytes = (embed_word)(2ULL * 9ULL * 13ULL * EMBED_SIZEOF(unsigned short))) == 0);
    check_line("linear", "a level of the same size is the level above", same);
    check_line("area", "a level of the same size is the level above",
               check_made(TOWER_LEVEL_AREA, 2ULL, 9ULL, 13ULL, 9ULL, 13ULL) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_above,
                               .bytes = (embed_word)(2ULL * 9ULL * 13ULL * EMBED_SIZEOF(unsigned short))) == 0));

    // the organoid store's steps, cut to fit, and steps of every remainder
    static const unsigned long long sizes[][4] = {{39, 61, 19, 30}, {19, 30, 9, 15}, {47, 64, 23, 32},
                                                  {64, 64, 32, 32}, {7, 5, 3, 2},    {7, 5, 1, 1},
                                                  {5, 7, 4, 6},     {1, 9, 1, 4},    {33, 2, 16, 1}};
    const unsigned int cases = (unsigned int)(EMBED_SIZEOF(sizes) / EMBED_SIZEOF(sizes[0]));
    int linear = 1;
    int area = 1;
    int mean = 1;
    for (unsigned int at = 0u; at < cases; at += 1u)
    {
        const unsigned long long *const size = sizes[at];
        linear = linear && check_against(TOWER_LEVEL_LINEAR, size[0], size[1], size[2], size[3]);
        area = area && check_against(TOWER_LEVEL_AREA, size[0], size[1], size[2], size[3]);
        const int halves = ((2ULL * size[2]) <= size[0]) && ((2ULL * size[3]) <= size[1]);
        mean = mean && (!halves || check_against(TOWER_LEVEL_MEAN, size[0], size[1], size[2], size[3]));
    }
    check_line("linear", "each of 9 steps equals the reference on 2 planes", linear);
    check_line("area", "each of 9 steps equals the reference on 2 planes", area);
    check_line("mean", "each step that halves equals the reference on 2 planes", mean);

    check_line("refused", "a level larger than the level above",
               check_made(TOWER_LEVEL_LINEAR, 1ULL, 4ULL, 4ULL, 5ULL, 4ULL) == 0);
    check_line("refused", "a size of 0", check_made(TOWER_LEVEL_AREA, 1ULL, 4ULL, 4ULL, 0ULL, 4ULL) == 0);
    check_line("refused", "mean where the level is over half the level above",
               check_made(TOWER_LEVEL_MEAN, 1ULL, 5ULL, 4ULL, 3ULL, 2ULL) == 0);
    check_line("refused", "no rule, and a rule past the set",
               (check_made(TOWER_LEVEL_NONE, 1ULL, 4ULL, 4ULL, 2ULL, 2ULL) == 0) &&
                   (check_made(TOWER_LEVEL_LAST + 1u, 1ULL, 4ULL, 4ULL, 2ULL, 2ULL) == 0));
    check_line("refused", "weights of one pixel past 2^47",
               check_made(TOWER_LEVEL_AREA, 1ULL, 1ULL << 24u, 1ULL << 24u, 1ULL, 1ULL) == 0);

    // the floors: on every pair up to 48 samples, the call agrees with the reference on whether the floor assembles
    int agrees = 1;
    for (unsigned int rule = TOWER_LEVEL_LINEAR; rule <= TOWER_LEVEL_LAST; rule += 1u)
    {
        for (unsigned long long source = 2ULL; source <= 48ULL; source += 1ULL)
        {
            for (unsigned long long target = 1ULL; target <= source; target += 1ULL)
            {
                agrees = agrees && (tower_level_coherent(rule, source, target) == check_coherent(rule, source, target));
            }
        }
    }
    check_line("floor", "each rule assembles where the reference says, on every pair up to 48 samples", agrees);
    // the counts of floor_rules on the bench (ledger, 17 December): pairs up to 128 samples that assemble
    unsigned long long assembled[TOWER_LEVEL_LAST + 1u] = {0ULL, 0ULL, 0ULL, 0ULL};
    for (unsigned int rule = TOWER_LEVEL_LINEAR; rule <= TOWER_LEVEL_LAST; rule += 1u)
    {
        for (unsigned long long source = 2ULL; source <= 128ULL; source += 1ULL)
        {
            for (unsigned long long target = 1ULL; target <= source; target += 1ULL)
            {
                assembled[rule] += (unsigned long long)tower_level_coherent(rule, source, target);
            }
        }
    }
    check_line("floor", "pairs up to 128 samples: linear 4,328, area 644 and mean 4,096 assemble",
               (assembled[TOWER_LEVEL_LINEAR] == 4328ULL) && (assembled[TOWER_LEVEL_AREA] == 644ULL) &&
                   (assembled[TOWER_LEVEL_MEAN] == 4096ULL));
    // every pair that assembles up to 24 samples, square planes: the low band is the level, and the lower gives back
    int floors = 1;
    for (unsigned int rule = TOWER_LEVEL_LINEAR; rule <= TOWER_LEVEL_LAST; rule += 1u)
    {
        for (unsigned long long source = 2ULL; source <= 24ULL; source += 1ULL)
        {
            for (unsigned long long target = 1ULL; target <= source; target += 1ULL)
            {
                floors = floors && (!tower_level_coherent(rule, source, target) ||
                                    check_floor(rule, source, source, target, target));
            }
        }
    }
    check_line("floor", "each floor that assembles holds the level as its low band, and lowers to the values", floors);
    // the organoid store's steps: 389 to 194 and 610 to 305 on linear, cut to fit
    check_line("floor", "linear 39 x 61 to 19 x 30 and 47 x 64 to 23 x 32",
               check_floor(TOWER_LEVEL_LINEAR, 39ULL, 61ULL, 19ULL, 30ULL) &&
                   check_floor(TOWER_LEVEL_LINEAR, 47ULL, 64ULL, 23ULL, 32ULL));
    // 3 to 2: the middle sample has weight in both pixels, and so the floor does not assemble
    const TowerLevelFloor shared = {s_values, 1ULL, 3ULL, 3ULL, 2ULL, 2ULL, TOWER_LEVEL_LINEAR};
    check_line("refused", "a linear floor of 3 to 2, whose middle sample two pixels weigh",
               (tower_level_coherent(TOWER_LEVEL_LINEAR, 3ULL, 2ULL) == 0) && (tower_level_lift(&shared) == 0));
    // a value at the tower's limit: the lift refuses it and leaves the values as they were
    for (unsigned long long at = 0ULL; at < 16ULL; at += 1ULL)
    {
        s_values[at] = (int)at;
    }
    s_values[5] = (int)ENGINE_COEFFICIENT_LIMIT;
    const TowerLevelFloor wide = {s_values, 1ULL, 4ULL, 4ULL, 2ULL, 2ULL, TOWER_LEVEL_MEAN};
    int kept = (tower_level_lift(&wide) == 0);
    for (unsigned long long at = 0ULL; kept && (at < 16ULL); at += 1ULL)
    {
        kept = (s_values[at] == ((at == 5ULL) ? (int)ENGINE_COEFFICIENT_LIMIT : (int)at));
    }
    check_line("refused", "a value at the limit, and the values stay", kept);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  tower_level_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
