// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_catalog_test.c: the theorems of the Lean catalog, checked on the C table, and the strip of each shape. With the
// word `rows` the program prints the table in the Lean's own words instead. noise_catalog_check.py then compares that
// text with Catalog.lean, row for row. The cases of the readers close it: the page, the depths, the step, the ranks,
// the clips and the impulses
#include "../../../../../../includes/compute/instrument/noise_catalog/noise_catalog.h"
#include "../../../../../../includes/platform/platform.h"

#define TEST_FRAMES 3u
#define TEST_ROWS 4u
#define TEST_COLUMNS 5u
#define TEST_SAMPLES (TEST_FRAMES * TEST_ROWS * TEST_COLUMNS)
// the drawn fields of the parts: 4 frames of 12 samples
#define TEST_DRAWN_PLANE 12u
#define TEST_DRAWN_SAMPLES (4u * TEST_DRAWN_PLANE)

typedef struct
{
    unsigned int failed;
    unsigned int seed;
    unsigned short field[TEST_SAMPLES];
    unsigned short kept[TEST_SAMPLES];
    unsigned short values[NOISE_MOSAIC_SITES_MOST * NOISE_SITE_VALUES];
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
        const NoiseCategory *const one = &noise_catalog_rows()[at];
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
            seen += (noise_catalog_rows()[at].row == row) ? 1u : 0u;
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
        const NoiseCategory *const one = &noise_catalog_rows()[at];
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
    const NoiseCategory *const last = &noise_catalog_rows()[NOISE_CATALOG_COUNT - 1u];
    test_check(open_drawn && (last->row == 0u) && (last->law == NOISE_LAW_OPEN) && (last->strip == NOISE_STRIP_DRAWN),
               "omega_last: the catalog ends with the open term, and each open law is drawn");
    test_check(shape_iff_drawn, "shape_iff_drawn: a category has a term exactly where it strips");
    const NoiseCategory *const first = &noise_catalog_rows()[0];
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

// The field at each place from `base`, plus `per_frame`, `per_row` and `per_column` times the place's own index
static void test_field_made(unsigned int base, unsigned int per_frame, unsigned int per_row, unsigned int per_column)
{
    for (unsigned int t = 0u; t < TEST_FRAMES; t += 1u)
    {
        for (unsigned int y = 0u; y < TEST_ROWS; y += 1u)
        {
            for (unsigned int x = 0u; x < TEST_COLUMNS; x += 1u)
            {
                s_test.field[(t * TEST_ROWS * TEST_COLUMNS) + (y * TEST_COLUMNS) + x] =
                    (unsigned short)(base + (per_frame * t) + (per_row * y) + (per_column * x));
            }
        }
    }
}

static int test_field_all(unsigned short value)
{
    for (unsigned int at = 0u; at < TEST_SAMPLES; at += 1u)
    {
        if (s_test.field[at] != value)
        {
            return 0;
        }
    }
    return 1;
}

// A field that is the level plus one term of a shape: the reader finds the term, and its strip leaves the level alone
static void test_readers(void)
{
    const unsigned int place = platform_place_g_program_owner;
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    unsigned short page[TEST_ROWS * TEST_COLUMNS];
    unsigned short values[TEST_FRAMES * TEST_COLUMNS];

    // 200 + 7 y + x sums to 12,750 over the 60 samples, and (12,750 + 30) / 60 is 213
    test_field_made(200u, 0u, 7u, 1u);
    const unsigned short level = noise_field_level(&field);
    test_check(level == 213u, "the level of 200 + 7 y + x is 213");
    const int paged = noise_page_read(&field, level, page, place);
    test_check(paged && (page[0] == 65523u) && (page[(3u * TEST_COLUMNS) + 4u] == 12u),
               "the page of 200 + 7 y + x: 200 less 213 is 65,523, and 225 less 213 is 12");
    (void)noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_PAGE, .values = page});
    test_check(test_field_all(213u), "the page out of 200 + 7 y + x leaves 213 at each sample");

    test_field_made(50u, 10u, 3u, 0u);
    const unsigned short row_level = noise_field_level(&field);
    const int rowed = noise_depth_read(&field, NOISE_AXIS_ROW, row_level, values, place);
    (void)noise_term_stripped(&field,
                              &(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .values = values});
    test_check(rowed && test_field_all(row_level), "the row depth out of 50 + 10 t + 3 y leaves the level");

    test_field_made(50u, 10u, 0u, 3u);
    const unsigned short column_level = noise_field_level(&field);
    const int columned = noise_depth_read(&field, NOISE_AXIS_COLUMN, column_level, values, place);
    (void)noise_term_stripped(&field,
                              &(NoiseTerm){.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_COLUMN, .values = values});
    test_check(columned && test_field_all(column_level), "the column depth out of 50 + 10 t + 3 x leaves the level");

    test_field_made(50u, 10u, 0u, 0u);
    const unsigned short frame_level = noise_field_level(&field);
    const int framed = noise_depth_read(&field, NOISE_AXIS_FRAME, frame_level, values, place);
    (void)noise_term_stripped(&field, &(NoiseTerm){.shape = NOISE_SHAPE_SCALAR, .values = values});
    test_check(framed && test_field_all(frame_level),
               "the frame depth, as a scalar, out of 50 + 10 t leaves the level");

    // the samples 1 and 2 have the sum 3, and (3 + 1) / 2 rounds the half up to 2
    unsigned short two[2] = {1u, 2u};
    unsigned short pixel[1] = {9u};
    NoiseField pair = {.samples = two, .frames = 2u, .rows = 1u, .columns = 1u};
    test_check((noise_field_level(&pair) == 2u) && noise_page_read(&pair, 2u, pixel, place) && (pixel[0] == 0u),
               "the rounded mean of 1 and 2 is 2");

    NoiseField empty = {.samples = s_test.field, .frames = 0u, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    test_check(!noise_page_read(&empty, 0u, page, place) && (noise_field_level(&empty) == 0u),
               "an empty field has no page, and its level is 0");
    test_check(!noise_depth_read(&field, NOISE_AXES, 0u, values, place), "a depth of no axis is no read");
    test_check(!noise_page_read(&field, 0u, (unsigned short *)0, place), "a page with no room is no read");

    // The samples 5 and 1 of one pixel have the mean 3, and 1 less 3 is -2. The term lowered by 2 leaves the rest 4
    // and 0, with no wrap
    unsigned short ramp[2] = {5u, 1u};
    unsigned short mean[1] = {0u};
    NoiseField pixel_pair = {.samples = ramp, .frames = 2u, .rows = 1u, .columns = 1u};
    long long lowest = 0LL;
    const NoiseTerm by_mean = {.shape = NOISE_SHAPE_PAGE, .values = mean};
    const int lowered =
        noise_page_read(&pixel_pair, 0u, mean, place) && noise_term_lowest(&pixel_pair, &by_mean, &lowest);
    test_check(lowered && (mean[0] == 3u) && (lowest == -2LL), "the lowest of 5 and 1 less their mean 3 is -2");
    mean[0] = (unsigned short)(mean[0] + (unsigned short)lowest);
    (void)noise_term_stripped(&pixel_pair, &by_mean);
    test_check((ramp[0] == 4u) && (ramp[1] == 0u), "the term lowered by 2 leaves the rest 4 and 0");
    const NoisePoint one = {.frame = 0u, .row = 0u, .column = 0u, .value = 1u};
    test_check(!noise_term_lowest(&pixel_pair,
                                  &(NoiseTerm){.shape = NOISE_SHAPE_COORDINATE, .points = &one, .point_count = 1u},
                                  &lowest),
               "a coordinate has no lowest");
}

static int test_samples_are(const unsigned short *samples, const unsigned short *want, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (samples[at] != want[at])
        {
            return 0;
        }
    }
    return 1;
}

// The step and the ranks: each strip maps the samples onto a smaller alphabet, and its restore gives them back
static void test_scales(void)
{
    const unsigned int place = platform_place_g_program_owner;
    unsigned short samples[4] = {10u, 14u, 18u, 30u};
    const unsigned short kept[4] = {10u, 14u, 18u, 30u};
    NoiseField field = {.samples = samples, .frames = 1u, .rows = 2u, .columns = 2u};
    unsigned short least = 0u;
    unsigned short step = 0u;
    const int read = noise_step_read(&field, 1u, &least, &step);
    test_check(read && (least == 10u) && (step == 4u), "the step of 10, 14, 18 and 30: least 10, step 4");
    const unsigned short quotients[4] = {0u, 1u, 2u, 5u};
    const int stripped = noise_step_stripped(&field, least, step);
    test_check(stripped && test_samples_are(samples, quotients, 4u), "the step strips them to 0, 1, 2 and 5");
    test_check(noise_step_restored(&field, least, step) && test_samples_are(samples, kept, 4u),
               "the step's restore gives 10, 14, 18 and 30 back");
    test_check(!noise_step_stripped(&field, 10u, 3u) && test_samples_are(samples, kept, 4u),
               "a step of 3 leaves 14 off its grid, and the field keeps its samples");
    unsigned short flat[2] = {7u, 7u};
    NoiseField one_value = {.samples = flat, .frames = 2u, .rows = 1u, .columns = 1u};
    test_check(noise_step_read(&one_value, 1u, &least, &step) && (least == 7u) && (step == 1u),
               "a field of one value has the step 1");
    test_check(!noise_step_read(&field, 0u, &least, &step) && !noise_step_read(&field, 3u, &least, &step),
               "the step refuses a side of 0 and a side past the most");

    unsigned short labels[4] = {500u, 7u, 500u, 9000u};
    const unsigned short labels_kept[4] = {500u, 7u, 500u, 9000u};
    unsigned short *const values = s_test.values;
    unsigned int count = 0u;
    NoiseField labelled = {.samples = labels, .frames = 1u, .rows = 1u, .columns = 4u};
    const int ranked = noise_ranks_read(&labelled, 1u, values, &count, place);
    test_check(ranked && (count == 3u) && (values[0] == 7u) && (values[1] == 500u) && (values[2] == 9000u),
               "the values present in 500, 7, 500 and 9000 are 7, 500 and 9000");
    const unsigned short ranks[4] = {1u, 0u, 1u, 2u};
    test_check(noise_ranks_stripped(&labelled, 1u, values, &count, place) && test_samples_are(labels, ranks, 4u),
               "the ranks strip them to 1, 0, 1 and 2");
    test_check(noise_ranks_restored(&labelled, 1u, values, &count) && test_samples_are(labels, labels_kept, 4u),
               "the ranks' restore gives them back");
    const unsigned int short_count = 2u;
    test_check(!noise_ranks_stripped(&labelled, 1u, values, &short_count, place) &&
                   test_samples_are(labels, labels_kept, 4u),
               "a table without 9000 is refused, and the field keeps its samples");
}

// A Bayer mosaic of two frames of 3 rows and 3 columns, the odd side that leaves a site short. Each site holds values
// of its own, and one site leaves the step of 4 the others keep
static void test_sites(void)
{
    const unsigned int place = platform_place_g_program_owner;
    // the sites, row by row: 0 1 0 / 2 3 2 / 0 1 0. Sites 0, 1 and 2 keep a step of 4 over the least 100, and site 3
    // holds 113 and 117, off that grid
    unsigned short samples[18] = {100u, 204u, 108u, 300u, 113u, 304u, 104u, 208u, 112u,
                                  108u, 204u, 100u, 308u, 117u, 300u, 112u, 212u, 104u};
    unsigned short kept[18];
    for (unsigned int at = 0u; at < 18u; at += 1u)
    {
        kept[at] = samples[at];
    }
    NoiseField field = {.samples = samples, .frames = 2u, .rows = 3u, .columns = 3u};
    unsigned short least = 0u;
    unsigned short steps[NOISE_MOSAIC_SITES_MOST] = {0u, 0u, 0u, 0u};
    test_check(noise_step_read(&field, 2u, &least, steps) && (least == 100u) && (steps[0] == 4u) && (steps[1] == 4u) &&
                   (steps[2] == 4u) && (steps[3] == 1u),
               "the steps at the four sites over the least 100: 4, 4, 4 and 1");
    unsigned short whole = 0u;
    test_check(noise_step_read(&field, 1u, &least, &whole) && (whole == 1u), "the step of the whole field is 1");

    unsigned short remainders[18];
    test_check(noise_remainders_stripped(&field, least, 4u, remainders) && (samples[4] == 3u) &&
                   (remainders[4] == 1u) && (samples[0] == 0u) && (remainders[0] == 0u) && (samples[3] == 50u),
               "the step of 4 with its remainders: 113 to 3 and 1, 100 to 0 and 0, 300 to 50 and 0");
    test_check(noise_remainders_restored(&field, least, 4u, remainders) && test_samples_are(samples, kept, 18u),
               "the quotients and the remainders give every sample back");
    remainders[2] = 4u;
    test_check(!noise_remainders_restored(&field, least, 4u, remainders) && test_samples_are(samples, kept, 18u),
               "a remainder of 4 under a step of 4 is refused, and the field keeps its samples");
    test_check(!noise_remainders_stripped(&field, 101u, 4u, remainders) && test_samples_are(samples, kept, 18u),
               "a least above a sample is refused, and the field keeps its samples");

    unsigned short *const values = s_test.values;
    unsigned int counts[NOISE_MOSAIC_SITES_MOST] = {0u, 0u, 0u, 0u};
    test_check(noise_ranks_read(&field, 2u, values, counts, place) && (counts[0] == 4u) && (counts[1] == 3u) &&
                   (counts[2] == 3u) && (counts[3] == 2u),
               "the sites hold 4, 3, 3 and 2 values");
    test_check((values[0] == 100u) && (values[3] == 112u) && (values[NOISE_SITE_VALUES] == 204u) &&
                   (values[3u * NOISE_SITE_VALUES] == 113u) && (values[(3u * NOISE_SITE_VALUES) + 1u] == 117u),
               "each site's table holds its own values in their order");
    const unsigned short site_ranks[18] = {0u, 0u, 2u, 0u, 0u, 1u, 1u, 1u, 3u, 2u, 0u, 0u, 2u, 1u, 0u, 3u, 2u, 1u};
    test_check(noise_ranks_stripped(&field, 2u, values, counts, place) && test_samples_are(samples, site_ranks, 18u),
               "each sample strips to its rank at its own site");
    test_check(noise_ranks_restored(&field, 2u, values, counts) && test_samples_are(samples, kept, 18u),
               "the ranks at the sites give every sample back");
    counts[3] = 1u;
    test_check(!noise_ranks_stripped(&field, 2u, values, counts, place) && test_samples_are(samples, kept, 18u),
               "a site's table without 117 is refused, and the field keeps its samples");
}

// The clips at the lane's ends, and one impulse on a row whose departures are 1 everywhere else
static void test_points(void)
{
    const unsigned int place = platform_place_g_program_owner;
    unsigned short clipped[5] = {0u, 5u, 7u, 65535u, 9u};
    const unsigned short clipped_kept[5] = {0u, 5u, 7u, 65535u, 9u};
    NoiseField clip_field = {.samples = clipped, .frames = 1u, .rows = 1u, .columns = 5u};
    NoisePoint points[4];
    unsigned long long count = 0ULL;
    const int clips = noise_clips_read(&clip_field, 65535u, points, 4ULL, &count);
    test_check(clips && (count == 2ULL) && (points[0].column == 0u) && (points[0].value == 65531u) &&
                   (points[1].column == 3u) && (points[1].value == 65526u),
               "the clips 0 and 65,535: 0 less its neighbor 5, and 65,535 less its nearer neighbor 9");
    NoiseTerm term = {.shape = NOISE_SHAPE_COORDINATE, .points = points, .point_count = 2ULL};
    (void)noise_term_stripped(&clip_field, &term);
    const int left_neighbors = (clipped[0] == 5u) && (clipped[3] == 9u);
    (void)noise_term_restored(&clip_field, &term);
    test_check(left_neighbors && test_samples_are(clipped, clipped_kept, 5u),
               "the strip leaves the neighbors' values there, and the restore gives the clips back");
    test_check(noise_clips_read(&clip_field, 65535u, points, 1ULL, &count) && (count == 2ULL),
               "a room of one point still counts both clips");

    // 100 + x mod 5 departs by 1 from its nearer neighbor everywhere. The quartiles are 1, the fence is 1, and the
    // impulse of 5,000 at column 20 alone passes it. Its neighbors' nearer neighbors lie on their quiet sides
    unsigned short line[40];
    for (unsigned int x = 0u; x < 40u; x += 1u)
    {
        line[x] = (unsigned short)(100u + (x % 5u));
    }
    line[20] = 5000u;
    NoiseField impulse_field = {.samples = line, .frames = 1u, .rows = 1u, .columns = 40u};
    const int impulses = noise_impulses_read(&impulse_field, points, 4ULL, &count, place);
    test_check(impulses && (count == 1ULL) && (points[0].column == 20u) && (points[0].value == 4896u),
               "one impulse at column 20, 5,000 less its nearer neighbor 104");
}

// The rows of Formulas/Term.lean and Formulas/Points.lean, on the C. Each lattice here is one of the Lean's, and each
// value here equals the value that the Lean's `decide` reaches on it. The model of each formula and the C thus agree
// on each row
static void test_formula_rows(void)
{
    const unsigned int place = platform_place_g_program_owner;
    unsigned short two[4] = {10u, 20u, 12u, 22u};
    NoiseField two_field = {.samples = two, .frames = 2u, .rows = 1u, .columns = 2u};
    unsigned short page[2] = {0u, 0u};
    NoiseTerm page_term = {.shape = NOISE_SHAPE_PAGE, .values = page};
    long long lowest = 0LL;
    const int page_read =
        noise_page_read(&two_field, 0u, page, place) && noise_term_lowest(&two_field, &page_term, &lowest);
    test_check(page_read && (page[0] == 11u) && (page[1] == 21u) && (lowest == -1LL),
               "Term.lean's twoFrames: the mean image 11 and 21, and a least rest of -1");
    page[0] = (unsigned short)(page[0] + (unsigned short)lowest);
    page[1] = (unsigned short)(page[1] + (unsigned short)lowest);
    const unsigned short two_rest[4] = {0u, 0u, 2u, 2u};
    test_check(noise_term_stripped(&two_field, &page_term) && test_samples_are(two, two_rest, 4u),
               "Term.lean's twoFrames: the term 10 and 20 leaves 0, 0, 2 and 2");

    unsigned short bands[4] = {3u, 5u, 9u, 11u};
    NoiseField bands_field = {.samples = bands, .frames = 1u, .rows = 2u, .columns = 2u};
    unsigned short row_values[2] = {0u, 0u};
    unsigned short column_values[2] = {0u, 0u};
    NoiseTerm row_term = {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .values = row_values};
    NoiseTerm column_term = {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_COLUMN, .values = column_values};
    long long row_lowest = 0LL;
    long long column_lowest = 0LL;
    const int depths = noise_depth_read(&bands_field, NOISE_AXIS_ROW, 0u, row_values, place) &&
                       noise_depth_read(&bands_field, NOISE_AXIS_COLUMN, 0u, column_values, place) &&
                       noise_term_lowest(&bands_field, &row_term, &row_lowest) &&
                       noise_term_lowest(&bands_field, &column_term, &column_lowest);
    test_check(depths && (row_values[0] == 4u) && (row_values[1] == 10u) && (row_lowest == -1LL) &&
                   (column_values[0] == 6u) && (column_values[1] == 8u) && (column_lowest == -3LL),
               "Term.lean's bands: rows 4 and 10 with a least rest of -1, columns 6 and 8 with -3");

    unsigned short one[1] = {2u};
    NoiseField one_field = {.samples = one, .frames = 1u, .rows = 1u, .columns = 1u};
    unsigned short five[1] = {5u};
    NoiseTerm scalar_term = {.shape = NOISE_SHAPE_SCALAR, .values = five};
    const int wrapped = noise_term_stripped(&one_field, &scalar_term) && (one[0] == 65533u);
    test_check(wrapped && noise_term_restored(&one_field, &scalar_term) && (one[0] == 2u),
               "Term.lean's wrap: 2 less 5 is 65,533, and the restore gives 2 back");

    unsigned short clipped[3] = {0u, 7u, 9u};
    NoiseField clip_field = {.samples = clipped, .frames = 1u, .rows = 1u, .columns = 3u};
    NoisePoint points[4];
    unsigned long long count = 0ULL;
    const int clips = noise_clips_read(&clip_field, 65535u, points, 4ULL, &count);
    test_check(clips && (count == 1ULL) && (points[0].frame == 0u) && (points[0].row == 0u) &&
                   (points[0].column == 0u) && (points[0].value == 65529u),
               "Points.lean's clippedRow: one point at column 0 of value 65,529");
    NoiseTerm clip_term = {.shape = NOISE_SHAPE_COORDINATE, .points = points, .point_count = 1ULL};
    const unsigned short clip_rest[3] = {7u, 7u, 9u};
    test_check(noise_term_stripped(&clip_field, &clip_term) && test_samples_are(clipped, clip_rest, 3u),
               "Points.lean's clippedRow: the strip leaves the prediction 7 at the clip");

    unsigned short spike[5] = {10u, 10u, 10u, 10u, 90u};
    NoiseField spike_field = {.samples = spike, .frames = 1u, .rows = 1u, .columns = 5u};
    const int impulses = noise_impulses_read(&spike_field, points, 4ULL, &count, place);
    test_check(impulses && (count == 1ULL) && (points[0].column == 4u) && (points[0].value == 80u),
               "Points.lean's spike: a fence of 0, and one point of 80 at column 4");
}

// The parts of Formulas/Parts.lean and the bands of Formulas/Ranks.lean, on the C, with the Lean's own values
static void test_parts_rows(void)
{
    const unsigned int place = platform_place_g_program_owner;
    unsigned short outputs[8] = {3u, 3u, 9u, 9u, 5u, 5u, 1u, 1u};
    const NoiseField output_field = {.samples = outputs, .frames = 1u, .rows = 2u, .columns = 4u};
    unsigned short values[4] = {0u, 0u, 0u, 0u};
    const unsigned short output_want[4] = {3u, 9u, 5u, 1u};
    test_check(noise_row_medians_read(&output_field, 2u, values) && test_samples_are(values, output_want, 4u),
               "Parts.lean's twoOutputs: the medians 3, 9, 5 and 1");
    unsigned short resets[8] = {10u, 20u, 10u, 20u, 14u, 17u, 14u, 17u};
    const NoiseField reset_field = {.samples = resets, .frames = 4u, .rows = 1u, .columns = 2u};
    const unsigned short reset_want[4] = {10u, 20u, 14u, 17u};
    test_check(noise_pages_read(&reset_field, 2u, values, place) && test_samples_are(values, reset_want, 4u),
               "Parts.lean's twoResets: the images 10, 20 and 14, 17");
    unsigned short row[4] = {4u, 4u, 4u, 88u};
    const NoiseField row_field = {.samples = row, .frames = 1u, .rows = 1u, .columns = 4u};
    test_check(noise_row_medians_read(&row_field, 1u, values) && (values[0] == 4u),
               "Groups.lean's far sample: the median of 4, 4, 4 and 88 is 4");
    unsigned short levels[6] = {7u, 9u, 7u, 40u, 30u, 40u};
    NoiseField level_field = {.samples = levels, .frames = 1u, .rows = 2u, .columns = 3u};
    unsigned int counts[2] = {0u, 0u};
    const unsigned short level_ranks[6] = {0u, 1u, 0u, 1u, 0u, 1u};
    const unsigned short *const second = &s_test.values[NOISE_SITE_VALUES];
    const int read = noise_band_ranks_read(&level_field, 2u, s_test.values, counts, place);
    test_check(read && (counts[0] == 2u) && (counts[1] == 2u) && (s_test.values[0] == 7u) && (s_test.values[1] == 9u) &&
                   (second[0] == 30u) && (second[1] == 40u),
               "Ranks.lean's twoLevels: the tables 7, 9 and 30, 40");
    test_check(noise_band_ranks_stripped(&level_field, 2u, s_test.values, counts, place) &&
                   test_samples_are(levels, level_ranks, 6u),
               "Ranks.lean's twoLevels: the ranks 0, 1, 0 and 1, 0, 1");
}

// the lower median from its definition alone: the least sample of the run that half of the run lies at or below
static unsigned short test_median(const unsigned short *run, unsigned int count)
{
    unsigned int least = 65535u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int below = 0u;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            below += (run[other] <= run[at]) ? 1u : 0u;
        }
        least = (((2u * below) >= count) && (run[at] < least)) ? run[at] : least;
    }
    return (unsigned short)least;
}

// Drawn fields against a plain count of each value. `mask` narrows the draw, and so runs with ties come up as well as
// runs without. Each term goes out and comes back, wraps and all
static void test_parts_drawn(void)
{
    const unsigned int place = platform_place_g_program_owner;
    static const unsigned short masks[4] = {0u, 3u, 255u, 65535u};
    int medians = 1;
    int pages = 1;
    int back = 1;
    int bands = 1;
    for (unsigned int draw = 0u; draw < 64u; draw += 1u)
    {
        // 4 frames of 3 rows and 4 columns, or of 2 rows and 6. Parts of 2 and 3 thus come up beside 1 part and
        // beside one part for each column. There a wrong split of the row can still look right
        const unsigned int rows = ((draw & 1u) != 0u) ? 3u : 2u;
        const unsigned int columns = TEST_DRAWN_PLANE / rows;
        NoiseField field = {.samples = s_test.field, .frames = 4u, .rows = rows, .columns = columns};
        for (unsigned int at = 0u; at < TEST_DRAWN_SAMPLES; at += 1u)
        {
            s_test.field[at] = (unsigned short)(test_word() & masks[(draw >> 1u) & 3u]);
            s_test.kept[at] = s_test.field[at];
        }
        unsigned short values[TEST_DRAWN_SAMPLES];
        for (unsigned int parts = 1u; parts <= columns; parts += 1u)
        {
            if ((columns % parts) != 0u)
            {
                continue;
            }
            medians = medians && noise_row_medians_read(&field, parts, values);
            const unsigned int span = columns / parts;
            for (unsigned int run = 0u; run < (4u * rows * parts); run += 1u)
            {
                medians = medians && (values[run] == test_median(&s_test.field[run * span], span));
            }
            const NoiseTerm term = {
                .shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .parts = parts, .values = values};
            back = back && noise_term_stripped(&field, &term);
            for (unsigned int at = 0u; at < TEST_DRAWN_SAMPLES; at += 1u)
            {
                back = back && (s_test.field[at] == (unsigned short)(s_test.kept[at] - values[at / span]));
            }
            back = back && noise_term_restored(&field, &term) &&
                   test_samples_are(s_test.field, s_test.kept, TEST_DRAWN_SAMPLES);
        }
        for (unsigned int parts = 1u; parts <= 4u; parts *= 2u)
        {
            pages = pages && noise_pages_read(&field, parts, values, place);
            const unsigned int reads = 4u / parts;
            for (unsigned int at = 0u; at < (parts * TEST_DRAWN_PLANE); at += 1u)
            {
                unsigned int sum = 0u;
                for (unsigned int frame = 0u; frame < reads; frame += 1u)
                {
                    sum += s_test.field[((((at / TEST_DRAWN_PLANE) * reads) + frame) * TEST_DRAWN_PLANE) +
                                        (at % TEST_DRAWN_PLANE)];
                }
                pages = pages && (values[at] == (unsigned short)((sum + (reads / 2u)) / reads));
            }
            const NoiseTerm term = {.shape = NOISE_SHAPE_PAGE, .parts = parts, .values = values};
            back = back && noise_term_stripped(&field, &term);
            for (unsigned int at = 0u; at < TEST_DRAWN_SAMPLES; at += 1u)
            {
                const unsigned int part = (at / TEST_DRAWN_PLANE) / reads;
                back =
                    back &&
                    (s_test.field[at] ==
                     (unsigned short)(s_test.kept[at] - values[(part * TEST_DRAWN_PLANE) + (at % TEST_DRAWN_PLANE)]));
            }
            back = back && noise_term_restored(&field, &term) &&
                   test_samples_are(s_test.field, s_test.kept, TEST_DRAWN_SAMPLES);
        }
        for (unsigned int count = 1u; count <= rows; count += 1u)
        {
            unsigned int counts[3];
            bands = bands && noise_band_ranks_read(&field, count, s_test.values, counts, place) &&
                    noise_band_ranks_stripped(&field, count, s_test.values, counts, place);
            for (unsigned int at = 0u; at < TEST_DRAWN_SAMPLES; at += 1u)
            {
                // the rank is the count of the distinct values of the band below the sample. A value counts at the
                // first of its samples in the band
                const unsigned int band = (((at / columns) % rows) * count) / rows;
                unsigned int below = 0u;
                for (unsigned int other = 0u; other < TEST_DRAWN_SAMPLES; other += 1u)
                {
                    int first = ((((other / columns) % rows) * count) / rows) == band;
                    for (unsigned int before = 0u; first && (before < other); before += 1u)
                    {
                        first = (s_test.kept[before] != s_test.kept[other]) ||
                                (((((before / columns) % rows) * count) / rows) != band);
                    }
                    below += (first && (s_test.kept[other] < s_test.kept[at])) ? 1u : 0u;
                }
                bands = bands && (s_test.field[at] == below);
            }
            bands = bands && noise_band_ranks_restored(&field, count, s_test.values, counts) &&
                    test_samples_are(s_test.field, s_test.kept, TEST_DRAWN_SAMPLES);
        }
    }
    test_check(medians, "64 drawn fields: each median is the least value that half of its run lies at or below");
    test_check(pages, "64 drawn fields: each image is the rounded mean of its own reads");
    test_check(back, "64 drawn fields: each sample loses the value of its own part, and the restore gives it back");
    test_check(bands, "64 drawn fields: each sample takes its rank in its own band, and the restore gives it back");
}

static void test_parts_refused(void)
{
    const unsigned int place = platform_place_g_program_owner;
    test_fill();
    NoiseField field = {.samples = s_test.field, .frames = TEST_FRAMES, .rows = TEST_ROWS, .columns = TEST_COLUMNS};
    unsigned short values[TEST_SAMPLES] = {0u};
    test_check(!noise_row_medians_read(&field, 0u, values) && !noise_row_medians_read(&field, 2u, values) &&
                   !noise_row_medians_read(&field, 10u, values),
               "the medians refuse 0 parts, 2 parts of 5 columns and more parts than columns");
    test_check(!noise_pages_read(&field, 0u, values, place) && !noise_pages_read(&field, 2u, values, place) &&
                   !noise_pages_read(&field, 6u, values, place),
               "the images refuse 0 parts, 2 parts of 3 frames and more parts than frames");
    int refused = 1;
    const NoiseTerm terms[5] = {
        {.shape = NOISE_SHAPE_PAGE, .parts = 2u, .values = values},
        {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_ROW, .parts = 2u, .values = values},
        {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_COLUMN, .parts = 5u, .values = values},
        {.shape = NOISE_SHAPE_SCALAR, .parts = 3u, .values = values},
        {.shape = NOISE_SHAPE_PAGE, .parts = 6u, .values = values},
    };
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        long long lowest = 0LL;
        refused = refused && !noise_term_stripped(&field, &terms[at]) && !noise_term_restored(&field, &terms[at]) &&
                  !noise_term_lowest(&field, &terms[at], &lowest);
    }
    test_check(refused && test_field_kept(), "a term refuses parts that do not divide its axis, and keeps the field");
    unsigned int counts[TEST_ROWS] = {0u, 0u, 0u, 0u};
    test_check(!noise_band_ranks_read(&field, 0u, s_test.values, counts, place) &&
                   !noise_band_ranks_read(&field, TEST_ROWS + 1u, s_test.values, counts, place),
               "the ranks refuse 0 bands and more bands than rows");
    const int read = noise_band_ranks_read(&field, 2u, s_test.values, counts, place);
    s_test.field[TEST_SAMPLES - 1u] = (unsigned short)(s_test.field[TEST_SAMPLES - 1u] + 1u);
    s_test.kept[TEST_SAMPLES - 1u] = s_test.field[TEST_SAMPLES - 1u];
    counts[1] = 0u;
    test_check(read && !noise_band_ranks_stripped(&field, 2u, s_test.values, counts, place) && test_field_kept(),
               "the ranks refuse a sample off its band's table, and keep the field");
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
    test_readers();
    test_scales();
    test_sites();
    test_points();
    test_formula_rows();
    test_parts_rows();
    test_parts_drawn();
    test_parts_refused();
    return (s_test.failed == 0u) ? 0 : 1;
}
