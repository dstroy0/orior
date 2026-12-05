// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_course.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/course.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`: the list names every loop once; leave is read off the words; a loop
// missing a program reports it and starts no run; an unknown command is refused with the list; the table's whole names
// are those with every type; the steps run the protocol in order; the base is the one word the cross accepts; the
// readings of a table are distinguished from a pull; the version and the architectures are read off nvcc; the query's
// words are read and a file not there is reported; and the writers read their words
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/query/src/learn/tables_internal.h"
#include "ui/query/src/query_loops.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static char s_error[1024];

void setUp(void)
{
    char found[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_ready = 1;
}

void tearDown(void)
{
}

void test_the_steps_run_the_protocol_in_order(void)
{
    char names[512];
    VerbaLinea line = {names, sizeof(names), 0ULL};
    EMBED_CALL(cli_loops.names_join, QueryLoopsCfg, .line = &line);
    CLI_TEST_ASSERT_TEXT(
        "vendor tables, discover, turns, registers, write krs, stick engine, pairs stick, pairs past, costs, "
        "write krs",
        names, line.at);
}

void test_the_course_starts_at_the_first_step_where_none_is_named(void)
{
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = NULL, .count = 0u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(0u, first);
}

void test_the_course_starts_at_a_step_by_its_name(void)
{
    static const char *const s_costs[2] = {"--from", "costs"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = s_costs, .count = 2u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(8u, first);
}

void test_a_name_two_steps_share_names_the_first(void)
{
    static const char *const s_krs[2] = {"--from", "write krs"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = s_krs, .count = 2u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(4u, first);
}

void test_a_from_flag_with_no_name_is_refused(void)
{
    static const char *const s_bare[1] = {"--from"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                 .words = s_bare, .count = 1u, .first = &first, .err_msg = &err_msg));
}

void test_a_from_name_no_step_has_is_refused(void)
{
    static const char *const s_fly[2] = {"--from", "fly"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                 .words = s_fly, .count = 2u, .first = &first, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("no step of the course is fly", s_error);
}
