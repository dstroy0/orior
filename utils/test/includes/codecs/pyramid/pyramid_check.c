// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pyramid_check.c: the rules of pyramid.c against levels that the check works out by hand. It also holds them to a
// reference that cuts each pixel of both levels into units. Area there counts the units that two pixels share. Linear
// finds each center by the units, and mean adds the 2 x 2 pixels. Sizes that a rule refuses give 0.
//
//     utils/test/includes/codecs/pyramid/pyramid_check.sh
#include "../../../../../includes/codecs/pyramid/pyramid.h"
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
    if (rule == PYRAMID_RULE_MEAN)
    {
        return ((pixel == (2ULL * at)) || (pixel == ((2ULL * at) + 1ULL))) ? 1ULL : 0ULL;
    }
    if (rule == PYRAMID_RULE_AREA)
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
    const PyramidLevel level = {s_above, planes, above_rows, above_columns, rows, columns, rule, s_out};
    return pyramid_level_made(&level);
}

// 1 where the rule's level equals the reference's on each pixel
static int check_against(unsigned int rule, unsigned long long above_rows, unsigned long long above_columns,
                         unsigned long long rows, unsigned long long columns)
{
    check_fill(2ULL * above_rows * above_columns);
    check_reference(rule, 2ULL, above_rows, above_columns, rows, columns);
    return check_made(rule, 2ULL, above_rows, above_columns, rows, columns) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_reference,
                       .bytes = (size_t)(2ULL * rows * columns * sizeof(unsigned short))) == 0);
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = small, .bytes = sizeof(small));
    // mean: (0 + 1 + 10 + 13 + 2) / 4 = 6 and (2 + 3 + 20 + 21 + 2) / 4 = 12
    check_line("mean", "a 2 x 4 plane halves to 6 and 12",
               check_made(PYRAMID_RULE_MEAN, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // area at an exact half is the mean
    check_line("area", "an exact half is the mean",
               check_made(PYRAMID_RULE_AREA, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // linear at an exact half sits between the four pixels, each a quarter: the mean
    check_line("linear", "an exact half is the mean",
               check_made(PYRAMID_RULE_LINEAR, 1ULL, 2ULL, 4ULL, 1ULL, 2ULL) && (s_out[0] == 6u) && (s_out[1] == 12u));
    // 3 to 2 on x: the centers sit at 0.25 and 1.75 source pixels. Row 0 gives (0 x 3 + 1) / 4 and (1 + 2 x 3) / 4
    static const unsigned short three[3] = {0, 4, 8};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = three, .bytes = sizeof(three));
    check_line("linear", "3 pixels to 2 give 1 and 7",
               check_made(PYRAMID_RULE_LINEAR, 1ULL, 1ULL, 3ULL, 1ULL, 2ULL) && (s_out[0] == 1u) && (s_out[1] == 7u));
    // area 3 to 2: (0 x 2 + 4 x 1) / 3 = 1.33 and (4 x 1 + 8 x 2) / 3 = 6.67
    check_line("area", "3 pixels to 2 give 1 and 7",
               check_made(PYRAMID_RULE_AREA, 1ULL, 1ULL, 3ULL, 1ULL, 2ULL) && (s_out[0] == 1u) && (s_out[1] == 7u));
    // rounding: 1, 2 to 1 pixel is 1.5, and half goes up
    static const unsigned short half[2] = {1, 2};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_above, .src = half, .bytes = sizeof(half));
    check_line("linear", "a sum at an exact half rounds up",
               check_made(PYRAMID_RULE_LINEAR, 1ULL, 1ULL, 2ULL, 1ULL, 1ULL) && (s_out[0] == 2u));

    check_fill(2ULL * 9ULL * 13ULL);
    const int same = check_made(PYRAMID_RULE_LINEAR, 2ULL, 9ULL, 13ULL, 9ULL, 13ULL) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_above,
                                 .bytes = (size_t)(2ULL * 9ULL * 13ULL * sizeof(unsigned short))) == 0);
    check_line("linear", "a level of the same size is the level above", same);
    check_line("area", "a level of the same size is the level above",
               check_made(PYRAMID_RULE_AREA, 2ULL, 9ULL, 13ULL, 9ULL, 13ULL) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_out, .other = s_above,
                               .bytes = (size_t)(2ULL * 9ULL * 13ULL * sizeof(unsigned short))) == 0));

    // the organoid store's steps, cut to fit, and steps of every remainder
    static const unsigned long long sizes[][4] = {{39, 61, 19, 30}, {19, 30, 9, 15}, {47, 64, 23, 32},
                                                  {64, 64, 32, 32}, {7, 5, 3, 2},    {7, 5, 1, 1},
                                                  {5, 7, 4, 6},     {1, 9, 1, 4},    {33, 2, 16, 1}};
    const unsigned int cases = (unsigned int)(sizeof(sizes) / sizeof(sizes[0]));
    int linear = 1;
    int area = 1;
    int mean = 1;
    for (unsigned int at = 0u; at < cases; at += 1u)
    {
        const unsigned long long *const size = sizes[at];
        linear = linear && check_against(PYRAMID_RULE_LINEAR, size[0], size[1], size[2], size[3]);
        area = area && check_against(PYRAMID_RULE_AREA, size[0], size[1], size[2], size[3]);
        const int halves = ((2ULL * size[2]) <= size[0]) && ((2ULL * size[3]) <= size[1]);
        mean = mean && (!halves || check_against(PYRAMID_RULE_MEAN, size[0], size[1], size[2], size[3]));
    }
    check_line("linear", "each of 9 steps equals the reference on 2 planes", linear);
    check_line("area", "each of 9 steps equals the reference on 2 planes", area);
    check_line("mean", "each step that halves equals the reference on 2 planes", mean);

    check_line("refused", "a level larger than the level above",
               check_made(PYRAMID_RULE_LINEAR, 1ULL, 4ULL, 4ULL, 5ULL, 4ULL) == 0);
    check_line("refused", "a size of 0", check_made(PYRAMID_RULE_AREA, 1ULL, 4ULL, 4ULL, 0ULL, 4ULL) == 0);
    check_line("refused", "mean where the level is over half the level above",
               check_made(PYRAMID_RULE_MEAN, 1ULL, 5ULL, 4ULL, 3ULL, 2ULL) == 0);
    check_line("refused", "no rule, and a rule past the set",
               (check_made(PYRAMID_RULE_NONE, 1ULL, 4ULL, 4ULL, 2ULL, 2ULL) == 0) &&
                   (check_made(PYRAMID_RULE_LAST + 1u, 1ULL, 4ULL, 4ULL, 2ULL, 2ULL) == 0));
    check_line("refused", "weights of one pixel past 2^47",
               check_made(PYRAMID_RULE_AREA, 1ULL, 1ULL << 24u, 1ULL << 24u, 1ULL, 1ULL) == 0);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  pyramid_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
