// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_structure_marks.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/structure_marks.c
//
// The tree's own lexer reads each case's two sides, and the tree's own naming numbers their tokens. A case then names
// the pairs, changes, moved lines and marks of its compare by hand
#include "ui/cli/src/code/structure.h"
#include "ui/cli/src/code/structure_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the state and the counts of the compare that each case runs
static CliStructureState s_state;
static CliCompare s_compare;

// `old` and `now` read as the compare's two sides, each token named
static void sides_read(const char *old, const char *now)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = old,
                                .size = CLI_UNITY_LENGTH(old), .side = &s_state.old));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = now,
                                .size = CLI_UNITY_LENGTH(now), .side = &s_state.new));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_old_internal.by_name, CliStructureOldCtx, .state = &s_state,
                                .old = &s_state.old, .now = &s_state.new));
}

// a pair of the compare: the old side's token `x` across from the new side's token `y`
static void pair_add(unsigned int x, unsigned int y)
{
    s_state.pair_x[s_compare.pairs] = x;
    s_state.pair_y[s_compare.pairs] = y;
    s_compare.pairs += 1u;
}

static unsigned int renames_found(void)
{
    return EMBED_CALL(cli_structure_compare_renames_internal.renames_find, CliStructureCompareRenamesCtx,
                      .state = &s_state, .compare_read = &s_compare);
}

// whether the mark at `at` holds the line, the span and the type given
static void mark_is(const unsigned int (*marks)[4], unsigned int at, unsigned int line, unsigned int from,
                    unsigned int to, unsigned int type)
{
    TEST_ASSERT_EQUAL_UINT(line, marks[at][0]);
    TEST_ASSERT_EQUAL_UINT(from, marks[at][1]);
    TEST_ASSERT_EQUAL_UINT(to, marks[at][2]);
    TEST_ASSERT_EQUAL_UINT(type, marks[at][3]);
}

static int mark_order(const unsigned int *one, const unsigned int *other)
{
    return EMBED_CALL(cli_structure_one_internal.mark_order, CliStructureOneCtx, .state = &s_state, .one = one,
                      .other = other);
}

void setUp(void)
{
    cli_unity_begun();
    s_compare = (CliCompare){0};
}

void tearDown(void)
{
}

// ---- cli_structure_renames_find ----

void test_a_name_that_became_one_other_name_everywhere_is_renamed_once(void)
{
    sides_read("foo + foo;\n", "bar + bar;\n");
    pair_add(0u, 0u);
    pair_add(2u, 2u);
    TEST_ASSERT_EQUAL_UINT(1u, renames_found());
    const unsigned int foo = s_state.old.token_name[0];
    TEST_ASSERT_EQUAL_UINT(foo, s_state.renames[0]);
    TEST_ASSERT_EQUAL_UINT(s_state.new.token_name[0], s_state.became[foo]);
    TEST_ASSERT_EQUAL_UINT(0x80000002u, s_state.became_count[foo]);
}

void test_a_name_that_became_two_names_is_renamed_nowhere(void)
{
    sides_read("foo foo foo;\n", "bar baz bar;\n");
    pair_add(0u, 0u);
    pair_add(1u, 1u);
    pair_add(2u, 2u);
    TEST_ASSERT_EQUAL_UINT(0u, renames_found());
}

void test_the_renames_go_in_the_order_of_their_old_texts(void)
{
    sides_read("beta alpha;\n", "y x;\n");
    pair_add(0u, 0u);
    pair_add(1u, 1u);
    TEST_ASSERT_EQUAL_UINT(2u, renames_found());
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[1], s_state.renames[0]);
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[0], s_state.renames[1]);
}

void test_renames_found_in_order_stay_in_it(void)
{
    sides_read("alpha beta;\n", "y x;\n");
    pair_add(0u, 0u);
    pair_add(1u, 1u);
    TEST_ASSERT_EQUAL_UINT(2u, renames_found());
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[0], s_state.renames[0]);
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[1], s_state.renames[1]);
}

void test_a_text_that_starts_another_goes_before_it(void)
{
    sides_read("ab a;\n", "y x;\n");
    pair_add(0u, 0u);
    pair_add(1u, 1u);
    TEST_ASSERT_EQUAL_UINT(2u, renames_found());
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[1], s_state.renames[0]);
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[0], s_state.renames[1]);
    sides_read("a ab;\n", "y x;\n");
    TEST_ASSERT_EQUAL_UINT(2u, renames_found());
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[0], s_state.renames[0]);
    TEST_ASSERT_EQUAL_UINT(s_state.old.token_name[1], s_state.renames[1]);
}

// ---- cli_structure_moved_mark ----

void test_each_token_of_a_moved_line_is_marked_moved(void)
{
    sides_read("a b;\n\nc;\n", "c;\na b;\n");
    s_state.left[0] = CLI_MOVED;
    s_state.left[1] = CLI_MOVED;
    s_state.left[2] = CLI_SAME;
    s_state.right[0] = CLI_SAME;
    s_state.right[1] = CLI_MOVED;
    EMBED_CALL(cli_structure_internal.moved_mark, CliStructureCtx, .state = &s_state, .compare = &s_compare);
    TEST_ASSERT_EQUAL_UINT(3u, s_compare.left_marks);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 0u, 0u, 0u, 1u, CLI_MOVED);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 1u, 0u, 2u, 3u, CLI_MOVED);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 2u, 0u, 3u, 4u, CLI_MOVED);
    TEST_ASSERT_EQUAL_UINT(3u, s_compare.right_marks);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 0u, 1u, 0u, 1u, CLI_MOVED);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 2u, 1u, 3u, 4u, CLI_MOVED);
}

// ---- cli_structure_touched_mark ----

void test_a_change_marks_its_renamed_tokens_renamed_and_the_rest_changed(void)
{
    sides_read("foo + 1;\nq;\n", "bar + 2;\nr s;\n");
    pair_add(0u, 0u);
    (void)renames_found();
    // the old side's foo, 1 and q, and the new side's bar, 2, r and s
    s_state.run_out[0] = 0u;
    s_state.run_out[1] = 2u;
    s_state.run_out[2] = 4u;
    s_state.run_in[0] = 0u;
    s_state.run_in[1] = 2u;
    s_state.run_in[2] = 4u;
    s_state.run_in[3] = 5u;
    s_state.touched[0] = (CliHunk){0u, 2u, 0u, 2u};
    s_state.touched[1] = (CliHunk){2u, 1u, 2u, 2u};
    s_compare.touched = 2u;
    EMBED_CALL(cli_structure_internal.touched_mark, CliStructureCtx, .state = &s_state, .compare = &s_compare);
    TEST_ASSERT_EQUAL_UINT(3u, s_compare.left_marks);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 0u, 0u, 0u, 3u, CLI_RENAMED);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 1u, 0u, 6u, 7u, CLI_CHANGED);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 2u, 1u, 0u, 1u, CLI_CHANGED);
    TEST_ASSERT_EQUAL_UINT(4u, s_compare.right_marks);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 0u, 0u, 0u, 3u, CLI_RENAMED);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 1u, 0u, 6u, 7u, CLI_CHANGED);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 2u, 1u, 0u, 1u, CLI_CHANGED);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 3u, 1u, 2u, 3u, CLI_CHANGED);
}

void test_a_name_that_became_two_names_is_marked_changed(void)
{
    sides_read("foo foo;\n", "bar baz;\n");
    pair_add(0u, 0u);
    pair_add(1u, 1u);
    (void)renames_found();
    s_state.run_out[0] = 0u;
    s_state.run_out[1] = 1u;
    s_state.run_in[0] = 0u;
    s_state.run_in[1] = 1u;
    s_state.touched[0] = (CliHunk){0u, 2u, 0u, 2u};
    s_compare.touched = 1u;
    EMBED_CALL(cli_structure_internal.touched_mark, CliStructureCtx, .state = &s_state, .compare = &s_compare);
    TEST_ASSERT_EQUAL_UINT(2u, s_compare.left_marks);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 0u, 0u, 0u, 3u, CLI_CHANGED);
    mark_is((const unsigned int (*)[4])s_state.left_marks, 1u, 0u, 4u, 7u, CLI_CHANGED);
    TEST_ASSERT_EQUAL_UINT(2u, s_compare.right_marks);
    mark_is((const unsigned int (*)[4])s_state.right_marks, 1u, 0u, 4u, 7u, CLI_CHANGED);
}

// ---- cli_structure_lines_type ----

void test_a_changed_line_takes_its_worst_mark_and_an_unmarked_one_reads_reshaped(void)
{
    sides_read("a b\nc d\ne\n", "f\ng\n");
    static const unsigned int s_left[5][4] = {
        {0u, 0u, 1u, CLI_RENAMED}, {0u, 2u, 3u, CLI_CHANGED}, {1u, 0u, 1u, CLI_RENAMED},
        {1u, 2u, 3u, CLI_MOVED},   {1u, 2u, 3u, CLI_RENAMED},
    };
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            s_state.left_marks[at][part] = s_left[at][part];
        }
    }
    s_compare.left_marks = 5u;
    s_state.right_marks[0][0] = 0u;
    s_state.right_marks[0][1] = 0u;
    s_state.right_marks[0][2] = 1u;
    s_state.right_marks[0][3] = CLI_CHANGED;
    s_compare.right_marks = 1u;
    s_state.outs[0] = 0u;
    s_state.outs[1] = 1u;
    s_state.outs[2] = 2u;
    s_state.ins[0] = 0u;
    s_state.ins[1] = 1u;
    s_state.hunks[0] = (CliHunk){0u, 3u, 0u, 2u};
    s_compare.hunks = 1u;
    EMBED_CALL(cli_structure_internal.lines_type, CliStructureCtx, .state = &s_state, .compare = &s_compare);
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGED, s_state.left[0]);
    TEST_ASSERT_EQUAL_UINT(CLI_RENAMED, s_state.left[1]);
    TEST_ASSERT_EQUAL_UINT(CLI_RESHAPED, s_state.left[2]);
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGED, s_state.right[0]);
    TEST_ASSERT_EQUAL_UINT(CLI_RESHAPED, s_state.right[1]);
    TEST_ASSERT_EQUAL_UINT(1u, s_compare.reshaped);
}

// ---- cli_structure_mark_order ----

void test_marks_order_by_their_line_then_their_span_then_their_type(void)
{
    static const unsigned int s_one[4] = {1u, 2u, 3u, 4u};
    static const unsigned int s_same[4] = {1u, 2u, 3u, 4u};
    static const unsigned int s_later[4] = {1u, 2u, 4u, 0u};
    TEST_ASSERT_EQUAL_INT(0, mark_order(s_one, s_same));
    TEST_ASSERT_EQUAL_INT(-1, mark_order(s_one, s_later));
    TEST_ASSERT_EQUAL_INT(1, mark_order(s_later, s_one));
}
