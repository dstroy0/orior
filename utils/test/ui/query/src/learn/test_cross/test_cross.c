// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cross.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/cross.c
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

void test_the_cross_has_no_base_where_none_is_named(void)
{
    const char *base = "x";
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = NULL,
                                .count = 0u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_NULL(base);
}

void test_the_cross_reads_its_base(void)
{
    static const char *const s_base[2] = {"--base", "a.cu"};
    const char *base = "x";
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_base,
                                .count = 2u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("a.cu", base);
}

void test_a_base_not_written_as_the_cross_reads_it_is_refused(void)
{
    static const char *const s_base[2] = {"--base", "a.cu"};
    static const char *const s_word[1] = {"a.cu"};
    const char *base = "x";
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_word,
                                 .count = 1u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_base,
                                 .count = 1u, .base_pointer = &base, .err_msg = &err_msg));
}
