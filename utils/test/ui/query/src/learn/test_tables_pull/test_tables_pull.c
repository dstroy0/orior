// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tables_pull.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/tables_pull.c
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

// the reading `text`'s words request: 1 with its mode into `mode`, 0 for a pull, -1 refused
static int read_state_of(const char *text, const char **mode)
{
    static char s_text[256];
    static const char *s_words[16];
    char why[512];
    memor.cpy(&(MemoriaCfg){.dst = s_text, .src = text, .bytes = CLI_UNITY_LENGTH(text) + 1u});
    unsigned int count = 0u;
    for (char *at = s_text; (at[0] != '\0') && (count < 16u);)
    {
        while (at[0] == ' ')
        {
            at[0] = '\0';
            at += 1;
        }
        if (at[0] == '\0')
        {
            break;
        }
        s_words[count] = at;
        count += 1u;
        while ((at[0] != ' ') && (at[0] != '\0'))
        {
            at += 1;
        }
    }
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    *mode = NULL;
    return EMBED_CALL(query_loops_err_msg_words_count_mode.read_state, QueryLoopsErrMsgWordsCountModeCfg,
                      .words = s_words, .count = count, .mode = mode, .err_msg = &err_msg);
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

void test_architectures_alone_or_nothing_request_a_pull(void)
{
    const char *mode = NULL;
    TEST_ASSERT_EQUAL_INT(0, read_state_of("sm_86 sm_90", &mode));
    TEST_ASSERT_EQUAL_INT(0, read_state_of("", &mode));
}

void test_the_fields_of_a_table_are_a_read_state_of_one_architecture(void)
{
    const char *mode = NULL;
    TEST_ASSERT_EQUAL_INT(1, read_state_of("fields sm_86", &mode));
    TEST_ASSERT_EQUAL_STRING("spans", mode);
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("fields sm_86 extra", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("fields", &mode));
}

void test_a_read_state_of_encodings_is_of_two_words_and_a_banks_size(void)
{
    const char *mode = NULL;
    TEST_ASSERT_EQUAL_INT(1, read_state_of("read sm_86 --bank 0x174 0000460000047ab9 000fc80000000a00", &mode));
    TEST_ASSERT_EQUAL_STRING("class", mode);
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 0000460000047ab9", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 --bank", &mode));
}
