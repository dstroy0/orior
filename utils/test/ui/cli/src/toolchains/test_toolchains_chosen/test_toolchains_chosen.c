// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
