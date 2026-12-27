// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_leaves.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/leaves.c
//
// Its cases come from the first suite test_query_leaves.
//
// test_query_leaves.c: what a run leaves, shown before the writer writes it. A diff names what changed and folds the
// rest. A record file shows as its sizes. test_settle.c holds the run's cases
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_displayed[1u << 16u];

// `tree` against `stored` displayed as the run's file `path`, into s_displayed
static const char *displayed(const char *path, const char *tree, const char *stored)
{
    VerbaLinea line = {s_displayed, EMBED_SIZEOF(s_displayed), 0ULL};
    EMBED_CALL(query_path_tree_internal.leaf_show, QueryPathTreeCtx, .path = path, .tree = (const unsigned char *)tree,
               .tree_size = CLI_UNITY_LENGTH(tree), .stored = (const unsigned char *)stored,
               .stored_size = CLI_UNITY_LENGTH(stored), .displayed = &line);
    (void)mmgr_line_finish(&line);
    return s_displayed;
}

// the lines of s_displayed that start with `lead`, and every line in `all`
static unsigned int lines_led_by(char lead, unsigned int *all)
{
    unsigned int count = 0u;
    *all = 0u;
    for (const char *line = s_displayed; line[0] != '\0';)
    {
        count += (line[0] == lead) ? 1u : 0u;
        *all += 1u;
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .byte = '\n'});
        line = (end != EMBED_NULL) ? (end + 1) : (line + CLI_UNITY_LENGTH(line));
    }
    return count;
}

// twenty lines against twenty with the eleventh changed, displayed
static void one_line_changed_displayed(void)
{
    char before[256];
    char after[256];
    VerbaLinea one = {before, EMBED_SIZEOF(before), 0ULL};
    VerbaLinea two = {after, EMBED_SIZEOF(after), 0ULL};
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        mmgr_line_put(&one, "same\n");
        mmgr_line_put(&two, (at == 10u) ? "changed\n" : "same\n");
    }
    (void)mmgr_line_finish(&one);
    (void)mmgr_line_finish(&two);
    (void)displayed("a.txt", before, after);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_diff_names_one_removed_and_one_added_line(void)
{
    unsigned int all = 0u;
    one_line_changed_displayed();
    TEST_ASSERT_EQUAL_UINT(1u, lines_led_by('-', &all));
    TEST_ASSERT_EQUAL_UINT(1u, lines_led_by('+', &all));
}

void test_a_diff_shows_the_removed_and_added_text(void)
{
    one_line_changed_displayed();
    CLI_TEST_ASSERT_CONTAINS("-same", s_displayed);
    CLI_TEST_ASSERT_CONTAINS("+changed", s_displayed);
}

void test_an_unchanged_run_folds_to_three_lines_a_count_and_three_lines(void)
{
    unsigned int all = 0u;
    one_line_changed_displayed();
    (void)lines_led_by('-', &all);
    CLI_TEST_ASSERT_CONTAINS("... 4 lines the same ...", s_displayed);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(17u, all);
}

void test_a_diff_of_the_same_lines_marks_nothing(void)
{
    unsigned int all = 0u;
    (void)displayed("a.txt", "a\nb\nc\n", "a\nb\nc\n");
    TEST_ASSERT_EQUAL_UINT(0u, lines_led_by('-', &all));
    TEST_ASSERT_EQUAL_UINT(0u, lines_led_by('+', &all));
}

void test_a_line_added_to_an_empty_file(void)
{
    CLI_TEST_ASSERT_CONTAINS("+a", displayed("a.txt", "", "a\n"));
}

void test_a_line_removed_to_an_empty_file(void)
{
    CLI_TEST_ASSERT_CONTAINS("-a", displayed("a.txt", "a\n", ""));
}

void test_a_record_file_that_grew_is_displayed_by_its_growth(void)
{
    TEST_ASSERT_EQUAL_STRING("sm_86.kqr grew by 2 bytes", displayed("a/sm_86.kqr", "12345", "1234567"));
}

void test_a_record_file_that_did_not_grow_is_displayed_by_its_sizes(void)
{
    TEST_ASSERT_EQUAL_STRING("sm_86.kqr: 7 bytes in the tree, 5 as the run leaves it",
                             displayed("a/sm_86.kqr", "1234567", "12345"));
}
