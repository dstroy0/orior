// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/query_commands.c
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

static char s_printed[QUERY_LINE_MAX_LEN];

static unsigned long long s_printed_size;

static int s_ready;

static char s_error[1024];

// a line printed, recorded
static void line_recorded(const CliEachLineSizeCfg *args)
{
    VerbaLinea line = {s_printed, sizeof(s_printed), 0ULL};
    mmgr_line_put_n(&line, args->line, args->size);
    s_printed_size = mmgr_line_finish(&line);
}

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

void test_leave_is_read_off_the_words(void)
{
    const char *words[5] = {"turns", "--leave", "none", "--base", "a.cu"};
    unsigned int left = 5u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                .words_read = words, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(sent);
    TEST_ASSERT_EQUAL_INT(QUERY_LEAVE_NONE, leave);
    TEST_ASSERT_EQUAL_UINT(3u, left);
    TEST_ASSERT_EQUAL_STRING("turns", words[0]);
    TEST_ASSERT_EQUAL_STRING("--base", words[1]);
    TEST_ASSERT_EQUAL_STRING("a.cu", words[2]);
}

void test_an_unknown_leave_is_refused(void)
{
    const char *bad[2] = {"--leave", "maybe"};
    unsigned int left = 2u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                 .words_read = bad, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                 .err_msg = &err_msg));
}

void test_no_leave_sent_is_none(void)
{
    const char *none[1] = {"turns"};
    unsigned int left = 1u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                .words_read = none, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                .err_msg = &err_msg));
    TEST_ASSERT_FALSE(sent);
}

void test_an_unknown_command_is_refused_with_the_list(void)
{
    static const char *const s_dance[1] = {"dance"};
    const QueryPrograms on_path = query_on_path();
    const QuerySink sink = {line_recorded, NULL};
    s_printed_size = 0ULL;
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = ".", .programs = &on_path,
                                            .words = s_dance, .count = 1u, .sink = sink));
    CLI_TEST_ASSERT_CONTAINS("learn", s_printed);
    CLI_TEST_ASSERT_CONTAINS("sweep", s_printed);
}

void test_no_command_is_refused_with_the_list(void)
{
    const QueryPrograms on_path = query_on_path();
    const QuerySink sink = {line_recorded, NULL};
    s_printed_size = 0ULL;
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = ".", .programs = &on_path, .words = NULL,
                                            .count = 0u, .sink = sink));
    CLI_TEST_ASSERT_CONTAINS("learn", s_printed);
}
