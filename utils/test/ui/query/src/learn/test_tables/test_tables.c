// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tables.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/tables.c
//
// The suite reads the compiler's version off the output of nvcc. A V inside a word is not the version, and an output
// with no version gives none. The suite reads the architectures off the list of nvcc.
//
// The vendor's archive takes its name from the version. A path goes into the container as the container sees it. The
// suite keeps the architectures that the words name, and it refuses one past its room
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/query/src/learn/tables_internal.h"
#include "ui/query/src/query_loops.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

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

void test_the_version_is_read_off_nvcc(void)
{
    static const char s_version[] =
        "Cuda compilation tools, release 13.3, V13.3.73\nBuild cuda_13.3.r13.3/compiler.38244171_0";
    char version[64];
    TEST_ASSERT_TRUE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                .output = (const unsigned char *)s_version, .size = sizeof(s_version) - 1u,
                                .version = version, .capacity = sizeof(version)));
    TEST_ASSERT_EQUAL_STRING("13.3.73", version);
}

void test_a_v_inside_a_word_is_not_the_version(void)
{
    static const char s_version[] = "NVIDIA (R) Cuda compiler driver\nVolta V12.8.93\n";
    char version[64];
    TEST_ASSERT_TRUE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                .output = (const unsigned char *)s_version, .size = sizeof(s_version) - 1u,
                                .version = version, .capacity = sizeof(version)));
    TEST_ASSERT_EQUAL_STRING("12.8.93", version);
}

void test_no_version_is_read_off_nothing(void)
{
    char version[64];
    TEST_ASSERT_FALSE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                 .output = (const unsigned char *)"nothing", .size = 7ULL, .version = version,
                                 .capacity = sizeof(version)));
}

void test_the_architectures_are_read_off_nvcc(void)
{
    static const char s_arches[] = "compute_75 compute_80 compute_120\n";
    char arches[8][16];
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(query_tables_internal.architectures_get, QueryTablesCtx,
                                          .output = (const unsigned char *)s_arches, .size = sizeof(s_arches) - 1u,
                                          .arches = arches));
    TEST_ASSERT_EQUAL_STRING("sm_75", arches[0]);
    TEST_ASSERT_EQUAL_STRING("sm_80", arches[1]);
    TEST_ASSERT_EQUAL_STRING("sm_120", arches[2]);
}

void test_the_vendors_archive_is_named_by_version(void)
{
    char archive[128];
    EMBED_CALL(query_tables_capacity_internal.archive_by_name, QueryTablesCapacityCtx, .version_read = "13.3.73",
               .archive = archive, .capacity = sizeof(archive));
    TEST_ASSERT_EQUAL_STRING("cuda_nvdisasm-linux-x86_64-13.3.73-archive", archive);
}

void test_a_path_is_written_as_the_container_sees_it(void)
{
    char inside[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = "D:\\tree",
               .path_read = "D:\\tree\\build\\vendor\\nvidia\\cubins\\sm_86.cubin", .inside = inside);
    TEST_ASSERT_EQUAL_STRING("/tree/build/vendor/nvidia/cubins/sm_86.cubin", inside);
}

void test_architectures_named_by_the_words_are_kept_and_one_past_its_room_is_refused(void)
{
    static char s_arches[QUERY_ARCHITECTURES_MAX][16];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    static const char *const s_named[2] = {"sm_86", "sm_90abcdefghij"};
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx,
                                          .err_msg = &err_msg, .context = NULL, .run = NULL, .words = s_named,
                                          .count = 2u, .arches = s_arches));
    TEST_ASSERT_EQUAL_STRING("sm_90abcdefghij", s_arches[1]);
    static const char *const s_long[2] = {"sm_86", "sm_90abcdefghijk"};
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx,
                                          .err_msg = &err_msg, .context = NULL, .run = NULL, .words = s_long,
                                          .count = 2u, .arches = s_arches));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING("sm_90abcdefghijk is no architecture: an architecture's name holds 15 bytes at most", why);
}
