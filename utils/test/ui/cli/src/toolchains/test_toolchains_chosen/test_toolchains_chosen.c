// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_chosen.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains_chosen.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static int s_home_set;

// a chosen folder counted
static void chosen_counted(const CliEachIdFolderCfg *args)
{
    void *context = args->context;
    *(unsigned int *)context += 1u;
}

void setUp(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("toolchains_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

void tearDown(void)
{
}

void test_a_chosen_folder_past_the_room_of_a_path_names_none(void)
{
    static char s_json[3u * CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_json, sizeof(s_json), 0ULL};
    mmgr_line_put(&line, "{\"fits\":\"/");
    for (unsigned int at = 1u; (at + 1u) < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\",\"long\":\"/");
    for (unsigned int at = 1u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'l');
    }
    mmgr_line_put(&line, "\"}");
    const unsigned long long size = mmgr_line_finish(&line);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, size);
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_toolchains_internal.file, CliToolchainsCtx, .name = "toolchains.json", .path = path));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_json, .size = size));
    char folder[CLI_PATH_MAX_LEN + 1u];
    folder[CLI_PATH_MAX_LEN] = 'z';
    const int fits =
        EMBED_CALL(cli_toolchains_id_folder.choose, CliToolchainsIdFolderCfg, .id = "fits", .folder = folder);
    const unsigned long long fit_length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = CLI_PATH_MAX_LEN});
    const int long_one =
        EMBED_CALL(cli_toolchains_id_folder.choose, CliToolchainsIdFolderCfg, .id = "long", .folder = folder);
    unsigned int listed = 0u;
    EMBED_CALL(cli_toolchains_context.chosen_each, CliToolchainsContextCfg, .each_callback = chosen_counted,
               .context = &listed);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    TEST_ASSERT_TRUE(fits);
    TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u, fit_length);
    TEST_ASSERT_FALSE(long_one);
    TEST_ASSERT_EQUAL_CHAR('z', folder[CLI_PATH_MAX_LEN]);
    TEST_ASSERT_EQUAL_UINT(1u, listed);
}

void test_a_read_the_cells_refuse_reports_no_chosen_folder(void)
{
    enum
    {
        FILLS_MAX = 4096
    };
    static void *s_fills[FILLS_MAX];
    static const unsigned long long s_fill_sizes[] = {1ULL << 20u, 4096ULL, 8ULL};
    unsigned int reported = 0u;
    unsigned int fills = 0u;
    // the pool filled to the word, in cells of a mebibyte, then of a page, then of a word: every take after refuses
    for (unsigned int size = 0u; size < 3u; size += 1u)
    {
        void *cell = g_platform_guard->persistent_buf_alloc((size_t)s_fill_sizes[size], g_checks_owner);
        while ((cell != NULL) && (fills < FILLS_MAX))
        {
            s_fills[fills] = cell;
            fills += 1u;
            cell = g_platform_guard->persistent_buf_alloc((size_t)s_fill_sizes[size], g_checks_owner);
        }
    }
    EMBED_CALL(cli_toolchains_context.chosen_each, CliToolchainsContextCfg, .each_callback = chosen_counted,
               .context = &reported);
    for (unsigned int at = 0u; at < fills; at += 1u)
    {
        g_platform_guard->buf_release(s_fills[at], g_checks_owner);
    }
    TEST_ASSERT_EQUAL_UINT(0u, reported);
}
