// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_retention_part.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/runs/retention_part.c
//
// Its cases come from the first suite test_query_retention.
//
// test_query_retention.c: retention: a folder whose newest writer runs is left, the writer's account is read from its
// record, a process of the tree on the part is found however its path is written, the part's allowed use is read,
// folders with runs skip git's and the restored, and the median rate names the runs under half of it
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/query/src/runs/retention_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static char s_lines[8][1024];

static unsigned int s_line_count;

static QueryPrograms s_programs;

static QueryContext s_context;

static unsigned char s_blob[48];

// a line printed, recorded
static void line_printed(const CliEachLineSizeCfg *args)
{
    if (s_line_count < 8u)
    {
        VerbaLinea line = {s_lines[s_line_count], sizeof(s_lines[0]), 0ULL};
        mmgr_line_put_n(&line, args->line, args->size);
        (void)mmgr_line_finish(&line);
        s_line_count += 1u;
    }
}

// a writer's record of 3 records, 1234567 bytes and 2.25 ms, in s_blob
static void account_written(void)
{
    static const unsigned long long s_words[6] = {3ULL, 1234567ULL, 0ULL, 0ULL, 0ULL, 2250000ULL};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            // a byte of the word, the low byte first
            s_blob[(at * 8u) + byte] = (unsigned char)((s_words[at] >> (8u * byte)) & 0xffu);
        }
    }
}

void setUp(void)
{
    char found[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_programs = query_on_path();
    s_context =
        (QueryContext){s_root, &s_programs, {line_printed, NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
    s_line_count = 0u;
    account_written();
}

void tearDown(void)
{
}

void test_a_process_of_the_tree_is_found_with_backslashes(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                .apps = "C:\\Users\\x\\orior-engine\\build\\engine\\orior_cubin_run.exe\n",
                                .root = "C:/Users/x/orior-engine"));
}

void test_a_process_of_the_tree_is_found_in_either_case(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                .apps = "c:/users/x/orior-engine/build/engine/khw_write.exe\n",
                                .root = "C:/Users/x/orior-engine"));
}

void test_another_trees_process_is_not_this_trees(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                 .apps = "C:\\Users\\x\\other_tree\\build\\engine\\orior_cubin_run.exe\n",
                                 .root = "C:/Users/x/orior-engine"));
}

void test_no_process_is_not_this_trees(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx, .apps = "",
                                 .root = "C:/Users/x/orior-engine"));
}

void test_the_parts_allowed_use_defaults_to_ten(void)
{
    TEST_ASSERT_EQUAL_INT64(
        10LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = NULL));
}

void test_the_parts_allowed_use_is_read(void)
{
    TEST_ASSERT_EQUAL_INT64(
        25LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "25"));
}

void test_a_negative_bound_is_read_and_marks_the_part_used(void)
{
    TEST_ASSERT_EQUAL_INT64(
        -1LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "-1"));
}

void test_a_bound_that_is_not_a_number_uses_the_default(void)
{
    TEST_ASSERT_EQUAL_INT64(
        10LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "many"));
}
