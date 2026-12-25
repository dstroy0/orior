// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_line.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/graphics/font/font_line.c
#include "includes/graphics/font/font_line.h"
#include "includes/graphics/font/font_program.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static FontLine s_line;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the span of `cells` cells at `cell`, whose character steps to `direction`, added to the line
static int span_added(unsigned long long cell, unsigned long long cells, unsigned int direction)
{
    return EMBED_CALL(font_line.add, FontLineCfg, .line_out = &s_line, .cell = cell, .cells = cells,
                      .direction = direction);
}

// the shown cell of the left of the span of `cells` cells at `cell`
static long long span_shown(unsigned long long cell, unsigned long long cells)
{
    return EMBED_CALL(font_line.span, FontLineCfg, .line = &s_line, .cell = cell, .cells = cells);
}

static long long edge_shown(unsigned long long cell)
{
    return EMBED_CALL(font_line.edge, FontLineCfg, .line = &s_line, .cell = cell);
}

static unsigned long long cell_hit(long long shown, int right)
{
    return EMBED_CALL(font_line.hit, FontLineCfg, .line = &s_line, .shown = shown, .right = right);
}

void test_a_line_that_goes_east_whole_lays_each_cell_where_it_is(void)
{
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = &s_line, .direction = FONT_DIRECTION_E);
    TEST_ASSERT_EQUAL_INT(1, span_added(0ULL, 2ULL, FONT_DIRECTION_E));
    TEST_ASSERT_EQUAL_INT(1, span_added(2ULL, 1ULL, FONT_DIRECTION_E));
    TEST_ASSERT_EQUAL_INT(0, s_line.west);
    TEST_ASSERT_EQUAL_UINT(0u, s_line.runs);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_line.total);
    TEST_ASSERT_EQUAL_INT64(2LL, span_shown(2ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(1LL, edge_shown(1ULL));
    TEST_ASSERT_EQUAL_INT64(5LL, edge_shown(5ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, cell_hit(1LL, 0));
    TEST_ASSERT_EQUAL_UINT64(2ULL, cell_hit(1LL, 1));
    TEST_ASSERT_EQUAL_UINT64(7ULL, cell_hit(6LL, 1));
}

void test_a_line_that_goes_west_lays_its_first_cell_at_its_right(void)
{
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = &s_line, .direction = FONT_DIRECTION_W);
    for (unsigned long long cell = 0ULL; cell < 3ULL; cell += 1ULL)
    {
        TEST_ASSERT_EQUAL_INT(1, span_added(cell, 1ULL, FONT_DIRECTION_W));
    }
    TEST_ASSERT_EQUAL_INT(1, s_line.west);
    TEST_ASSERT_EQUAL_UINT(0u, s_line.runs);
    TEST_ASSERT_EQUAL_INT64(2LL, span_shown(0ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(0LL, span_shown(2ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(font_line.screen_west, FontLineCfg, .line = &s_line, .cell = 0ULL));
    // the caret before the first cell stands at the line's right, and the caret past its end at its left
    TEST_ASSERT_EQUAL_INT64(3LL, edge_shown(0ULL));
    TEST_ASSERT_EQUAL_INT64(0LL, edge_shown(3ULL));
    TEST_ASSERT_EQUAL_INT64(-2LL, edge_shown(5ULL));
    // the right half of the shown cell 2 is before the first cell, and its left half is after it
    TEST_ASSERT_EQUAL_UINT64(0ULL, cell_hit(2LL, 1));
    TEST_ASSERT_EQUAL_UINT64(1ULL, cell_hit(2LL, 0));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cell_hit(4LL, 0));
    TEST_ASSERT_EQUAL_UINT64(3ULL, cell_hit(-1LL, 1));
    TEST_ASSERT_EQUAL_UINT64(4ULL, cell_hit(-1LL, 0));
}

void test_a_run_of_digits_that_steps_east_reads_east_inside_a_line_that_goes_west(void)
{
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = &s_line, .direction = FONT_DIRECTION_W);
    for (unsigned long long cell = 0ULL; cell < 4ULL; cell += 1ULL)
    {
        (void)span_added(cell, 1ULL, FONT_DIRECTION_W);
    }
    for (unsigned long long cell = 4ULL; cell < 7ULL; cell += 1ULL)
    {
        (void)span_added(cell, 1ULL, FONT_DIRECTION_E);
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_line.runs);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_line.first[0]);
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_line.end[0]);
    // the digits take the left three cells in their order, and the letters the right four, the first at the right
    TEST_ASSERT_EQUAL_INT64(0LL, span_shown(4ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(1LL, span_shown(5ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(2LL, span_shown(6ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(3LL, span_shown(3ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(6LL, span_shown(0ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(0LL, span_shown(4ULL, 3ULL));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_line.screen_west, FontLineCfg, .line = &s_line, .cell = 5ULL));
    TEST_ASSERT_EQUAL_INT64(1LL, edge_shown(5ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, cell_hit(0LL, 0));
    TEST_ASSERT_EQUAL_UINT64(5ULL, cell_hit(0LL, 1));
    TEST_ASSERT_EQUAL_UINT64(3ULL, cell_hit(3LL, 1));
    unsigned long long first = 0ULL;
    unsigned long long end = 0ULL;
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(font_line.segments, FontLineCfg, .line = &s_line));
    EMBED_CALL(font_line.segment, FontLineCfg, .line = &s_line, .at = 0u, .first_out = &first, .end_out = &end);
    TEST_ASSERT_EQUAL_UINT64(0ULL, first);
    TEST_ASSERT_EQUAL_UINT64(4ULL, end);
    EMBED_CALL(font_line.segment, FontLineCfg, .line = &s_line, .at = 1u, .first_out = &first, .end_out = &end);
    TEST_ASSERT_EQUAL_UINT64(4ULL, first);
    TEST_ASSERT_EQUAL_UINT64(7ULL, end);
    EMBED_CALL(font_line.segment, FontLineCfg, .line = &s_line, .at = 2u, .first_out = &first, .end_out = &end);
    TEST_ASSERT_EQUAL_UINT64(7ULL, first);
    TEST_ASSERT_EQUAL_UINT64(7ULL, end);
}

void test_a_step_down_goes_the_way_of_the_character_before_it(void)
{
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = &s_line, .direction = FONT_DIRECTION_S);
    TEST_ASSERT_EQUAL_INT(0, s_line.west);
    (void)span_added(0ULL, 1ULL, FONT_DIRECTION_E);
    (void)span_added(1ULL, 1ULL, FONT_DIRECTION_SW);
    (void)span_added(2ULL, 1ULL, FONT_DIRECTION_S);
    (void)span_added(3ULL, 1ULL, FONT_DIRECTION_N);
    TEST_ASSERT_EQUAL_UINT(1u, s_line.runs);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_line.first[0]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_line.end[0]);
}

void test_a_span_past_the_bound_of_runs_goes_the_way_of_the_line(void)
{
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = &s_line, .direction = FONT_DIRECTION_E);
    int added = 1;
    for (unsigned long long cell = 0ULL; cell < (2ULL * FONT_LINE_RUNS) + 2ULL; cell += 1ULL)
    {
        added = span_added(cell, 1ULL, ((cell % 2ULL) == 1ULL) ? FONT_DIRECTION_W : FONT_DIRECTION_E);
    }
    TEST_ASSERT_EQUAL_INT(0, added);
    TEST_ASSERT_EQUAL_UINT(FONT_LINE_RUNS, s_line.runs);
    TEST_ASSERT_EQUAL_INT64((long long)(2ULL * FONT_LINE_RUNS) + 1LL, span_shown((2ULL * FONT_LINE_RUNS) + 1ULL, 1ULL));
}

void test_a_step_has_a_part_west_where_it_points_west(void)
{
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(font_line.west, FontLineCfg, .direction = FONT_DIRECTION_NW));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(font_line.west, FontLineCfg, .direction = FONT_DIRECTION_W));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_line.west, FontLineCfg, .direction = FONT_DIRECTION_NE));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_line.west, FontLineCfg, .direction = FONT_DIRECTION_N));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_line.west, FontLineCfg, .direction = FONT_DIRECTION_NONE));
}
