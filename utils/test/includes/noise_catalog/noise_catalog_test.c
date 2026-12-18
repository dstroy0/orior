// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_catalog_test.c: the theorems of the Lean catalog, checked on the C table, and the strip of each shape. With the
// word `rows` the program prints the table in the Lean's own words instead. noise_catalog_check.py then compares that
// text with Catalog.lean, row for row
#include "../../../../includes/noise_catalog/noise_catalog.h"
#include "../../../../includes/platform/platform.h"

#define TEST_FRAMES 3u
#define TEST_ROWS 4u
#define TEST_COLUMNS 5u
#define TEST_SAMPLES (TEST_FRAMES * TEST_ROWS * TEST_COLUMNS)

typedef struct
{
    unsigned int failed;
    unsigned int seed;
    unsigned short field[TEST_SAMPLES];
    unsigned short kept[TEST_SAMPLES];
} NoiseCatalogTestCtx;

static NoiseCatalogTestCtx s_test;

static void test_check(int holds, const char *what)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, what);
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    s_test.failed += holds ? 0u : 1u;
}

// a fixed draw of words, the same on each run, from the constants of Numerical Recipes
static unsigned short test_word(void)
{
    s_test.seed = (s_test.seed * 1664525u) + 1013904223u;
    return (unsigned short)(s_test.seed >> 16u);
}

static void test_print_rows(void)
{
    for (unsigned int at = 0u; at < NOISE_CATALOG_COUNT; at += 1u)
    {
        const NoiseCategory *const one = &noise_catalog[at];
        const unsigned int values[6] = {one->law, one->support, one->memory, one->reading, one->strip, one->shape};
        VerbaLinea *const line = platform_line_out();
        mmgr_line_decimal(line, one->row, 1u);
        for (unsigned int column = 0u; column < 6u; column += 1u)
        {
            const char *const name = noise_catalog_value_name(column, values[column]);
            mmgr_line_put(line, " ");
            mmgr_line_put(line, (name != (const char *)0) ? name : "?");
        }
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, one->name);
        mmgr_line_ch(line, '\n');
        platform_line_out_ended();
    }
}

// Catalog.lean's theorems, each over the C table
static void test_catalog(void)
{
    int rows_once = 1;
    for (unsigned int row = 1u; row <= 30u; row += 1u)
    {
        unsigned int seen = 0u;
        for (unsigned int at = 0u; at < NOISE_CATALOG_COUNT; at += 1u)
        {
            seen += (noise_catalog[at].row == row) ? 1u : 0u;
        }
        rows_once = rows_once && (seen == 1u);
    }
    test_check(rows_once, "rows_once: each row from 1 to 30 belongs to one category");
    int drawn_has_reading = 1;
    int fixed_strips = 1;
    int open_drawn = 1;
    int shape_iff_drawn = 1;
    int named = 1;
    for (unsigned int at = 0u; at < NOISE_CATALOG_COUNT; at += 1u)
    {
        const NoiseCategory *const one = &noise_catalog[at];
        const int drawn = one->strip == NOISE_STRIP_DRAWN;
        drawn_has_reading =
            drawn_has_reading && (!drawn || (one->law == NOISE_LAW_OPEN) || (one->reading != NOISE_READING_NONE));
        fixed_strips = fixed_strips && ((one->memory != NOISE_MEMORY_FIXED) || !drawn);
        open_drawn = open_drawn && ((one->law != NOISE_LAW_OPEN) || drawn);
        shape_iff_drawn = shape_iff_drawn && ((one->shape == NOISE_SHAPE_NONE) == drawn);
        named = named && (one->name != (const char *)0) && (one->name[0] != '\0');
    }
    test_check(drawn_has_reading, "drawn_has_reading: each drawn category but the open ones names a reading");
    test_check(fixed_strips, "fixed_strips: each category of fixed memory strips");
    const NoiseCategory *const last = &noise_catalog[NOISE_CATALOG_COUNT - 1u];
    test_check(open_drawn && (last->row == 0u) && (last->law == NOISE_LAW_OPEN) && (last->strip == NOISE_STRIP_DRAWN),
               "omega_last: the catalog ends with the open term, and each open law is drawn");
    test_check(shape_iff_drawn, "shape_iff_drawn: a category has a term exactly where it strips");
    const NoiseCategory *const first = &noise_catalog[0];
    test_check((first->row == 1u) && (first->law == NOISE_LAW_COUNT) && (first->strip == NOISE_STRIP_DRAWN) &&
                   (first->reading == NOISE_READING_TRANSFER_SLOPE),
               "shot_drawn: photon shot heads the catalog, drawn, and the transfer slope reads it");
    test_check(named, "names_length: each category has a name");
    test_check(noise_catalog_value_name(6u, 0u) == (const char *)0, "a column past the shape has no name");
    test_check(noise_catalog_value_name(5u, NOISE_SHAPES) == (const char *)0, "a value past its column has no name");
}

static void test_fill(void)
{
    s_test.seed = 7u;
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        s_test.field[at] = test_word();
        s_test.kept[at] = s_test.field[at];
    }
}

static int test_field_kept(void)
{
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        if (s_test.field[at] != s_test.kept[at])
        {
            return 0;
        }
    }
    return 1;
}

static int test_field_zero(void)
{
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        if (s_test.field[at] != 0u)
        {
            return 0;
        }
    }
    return 1;
}

// Shapes.lean's `rebuild` for one term: the restore of the strip gives each sample back, and the strip moved some
static void test_rebuild(const NoiseTerm *term, const char *what)
{
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    test_fill();
    const int stripped = noise_term_stripped(&field, term);
    const int moved = !test_field_kept();
    const int restored = noise_term_restored(&field, term);
    test_check(stripped && moved && restored && test_field_kept(), what);
}

static void test_shapes(void)
{
    unsigned short page[TEST_ROWS * TEST_COLUMNS];
    unsigned short rows[TEST_FRAMES * TEST_ROWS];
    unsigned short columns[TEST_FRAMES * TEST_COLUMNS];
    unsigned short frames[TEST_FRAMES];
    s_test.seed = 99u;
    for (unsigned int at = 0u; at < TEST_ROWS * TEST_COLUMNS; at += 1u)
    {
        page[at] = test_word();
    }
    for (unsigned int at = 0u; at < TEST_FRAMES * TEST_ROWS; at += 1u)
    {
        rows[at] = test_word();
    }
    for (unsigned int at = 0u; at < TEST_FRAMES * TEST_COLUMNS; at += 1u)
    {
        columns[at] = test_word();
    }
    for (unsigned int at = 0u; at < TEST_FRAMES; at += 1u)
    {
        frames[at] = test_word();
    }
    const NoisePoint points[] = {{.frame = 2u, .row = 3u, .column = 4u, .value = 40000u},
                                 {.frame = 0u, .row = 0u, .column = 0u, .value = 1u}};
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_PAGE, .values = page}, "rebuild: a page");
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .values = rows},
                 "rebuild: a depth along the rows");
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_COLUMN, .values = columns},
                 "rebuild: a depth along the columns");
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_FRAME, .values = frames},
                 "rebuild: a depth along the frames");
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_SCALAR, .values = frames}, "rebuild: a scalar");
    test_rebuild(&(NoiseTerm){.shape = NOISE_SHAPE_COORDINATE, .points = points, .point_count = 2u},
                 "rebuild: a coordinate");

    // a depth along the frames and a scalar of the same values render one field, as the Lean's `along` says
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    test_fill();
    (void)noise_term_stripped(&field,
                              &(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_FRAME, .values = frames});
    (void)noise_term_restored(&field, &(NoiseTerm){.shape = NOISE_SHAPE_SCALAR, .values = frames});
    test_check(test_field_kept(), "a depth along the frames equals a scalar");
}

// Shapes.lean's `deterministic_leaves_zero` and `coordinate_off`, and the Lean's example of three terms
static void test_terms_together(void)
{
    unsigned short page[TEST_ROWS * TEST_COLUMNS];
    unsigned short rows[TEST_FRAMES * TEST_ROWS];
    for (unsigned int y = 0u; y < TEST_ROWS; y += 1u)
    {
        for (unsigned int x = 0u; x < TEST_COLUMNS; x += 1u)
        {
            page[(y * TEST_COLUMNS) + x] = (unsigned short)(y * x);
        }
        for (unsigned int t = 0u; t < TEST_FRAMES; t += 1u)
        {
            rows[(t * TEST_ROWS) + y] = (unsigned short)y;
        }
    }
    const NoisePoint hot = {.frame = 1u, .row = 1u, .column = 1u, .value = 9u};
    const NoiseTerm terms[3] = {{.shape = NOISE_SHAPE_PAGE, .values = page},
                                {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .values = rows},
                                {.shape = NOISE_SHAPE_COORDINATE, .points = &hot, .point_count = 1u}};
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        s_test.field[at] = 0u;
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)noise_term_restored(&field, &terms[at]);
    }
    test_check(s_test.field[(1u * TEST_ROWS * TEST_COLUMNS) + (1u * TEST_COLUMNS) + 1u] == 11u,
               "the three terms at frame 1, row 1, column 1: 1 + 1 + 9");
    test_check(s_test.field[(1u * TEST_ROWS * TEST_COLUMNS) + (2u * TEST_COLUMNS) + 2u] == 6u,
               "coordinate_off: off the point the sum is the page and the depth, 4 + 2");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)noise_term_stripped(&field, &terms[at]);
    }
    test_check(test_field_zero(), "deterministic_leaves_zero: the terms out of their own sum leave 0");

    // the Lean's set t + 3 y + 5 x with the same three terms, stripped and restored at every place
    for (unsigned int t = 0u; t < TEST_FRAMES; t += 1u)
    {
        for (unsigned int y = 0u; y < TEST_ROWS; y += 1u)
        {
            for (unsigned int x = 0u; x < TEST_COLUMNS; x += 1u)
            {
                const unsigned int at = (t * TEST_ROWS * TEST_COLUMNS) + (y * TEST_COLUMNS) + x;
                s_test.field[at] = (unsigned short)(t + (3u * y) + (5u * x));
                s_test.kept[at] = s_test.field[at];
            }
        }
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)noise_term_stripped(&field, &terms[at]);
    }
    for (unsigned int at = 3u; at > 0u; at -= 1u)
    {
        (void)noise_term_restored(&field, &terms[at - 1u]);
    }
    test_check(test_field_kept(), "the Lean's example: t + 3 y + 5 x, three terms out and back");
}

// Strip.lean's `lane_restore_strip` at the wrap, and the refusals that leave the field whole
static void test_lane_and_refusals(void)
{
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        s_test.field[at] = 2u;
    }
    const unsigned short five[TEST_FRAMES] = {5u, 5u, 5u};
    const NoiseTerm scalar = {.shape = NOISE_SHAPE_SCALAR, .values = five};
    (void)noise_term_stripped(&field, &scalar);
    const int wrapped = s_test.field[0] == 65533u;
    (void)noise_term_restored(&field, &scalar);
    test_check(wrapped && (s_test.field[TEST_SAMPLES - 1u] == 2u), "lane_restore_strip: 2 less 5 is 65,533, and back");

    test_fill();
    const NoisePoint off[] = {{.frame = 0u, .row = 0u, .column = 0u, .value = 3u},
                              {.frame = TEST_FRAMES, .row = 0u, .column = 0u, .value = 3u}};
    test_check(
        !noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_COORDINATE, .points = off, .point_count = 2u}) &&
            test_field_kept(),
        "a point off the field refuses the term, and its first point stays out of the field");
    test_check(!noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_NONE, .values = five}) &&
                   test_field_kept(),
               "a term of no shape is refused");
    test_check(
        !noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXES, .values = five}),
        "a depth of no axis is refused");
    test_check(
        !noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_PAGE, .values = (const unsigned short *)0}),
        "a page with no values is refused");
    test_check(!noise_term_stripped((NoiseField *)0, &scalar), "a field at NULL is refused");
}

// Strip.lean's example: a baseline of 100 and the offers 120, 90, 95 and 80 end at 80 and keep the second and fourth
static void test_sieve(void)
{
    static const unsigned long long offers[4] = {120ULL, 90ULL, 95ULL, 80ULL};
    unsigned int kept[4] = {0u, 0u, 0u, 0u};
    NoiseSieve sieve = {.held = 100ULL, .kept = kept, .kept_count = 0u, .offered = 0u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        (void)noise_sieve_offered(&sieve, offers[at]);
    }
    test_check((sieve.held == 80ULL) && (sieve.kept_count == 2u) && (kept[0] == 1u) && (kept[1] == 3u),
               "sieve 100 [120, 90, 95, 80] = 80, and it keeps [1, 3]");
    NoiseSieve tie = {.held = 50ULL, .kept = kept, .kept_count = 0u, .offered = 0u};
    test_check(!noise_sieve_offered(&tie, 50ULL) && (tie.held == 50ULL), "an offer equal to the held count is no gain");
}

int program_main(int argc, char **argv)
{
    if (!platform_open(PLATFORM_POOL_BYTES_LEAST))
    {
        return 2;
    }
    if ((argc == 2) && (argv[1][0] == 'r') && (argv[1][1] == 'o') && (argv[1][2] == 'w') && (argv[1][3] == 's') &&
        (argv[1][4] == '\0'))
    {
        test_print_rows();
        return 0;
    }
    test_catalog();
    test_shapes();
    test_terms_together();
    test_lane_and_refusals();
    test_sieve();
    return (s_test.failed == 0u) ? 0 : 1;
}
