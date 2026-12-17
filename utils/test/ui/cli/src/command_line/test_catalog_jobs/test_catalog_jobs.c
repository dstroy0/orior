// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_catalog_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/catalog_jobs.c
//
// Its cases come from the first suite test_catalog.
//
// test_catalog.c: the jobs catalog: case names reads the line after the case, a build script is traced by default and
// quiet where requested, a short name stores the folder and the name, a driver's parts join its literals, and the tree
// has a job of every group
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog_internal.h"
#include "ui/cli/src/runs/runner.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliJob s_jobs[2048];

static CliParam s_params[8192];

static CliStep s_steps[4096];

static CliArg s_args[16384];

static unsigned int s_lists[32768];

static char s_text[1u << 21u];

static CliCatalog s_catalog;

static char s_root[CLI_PATH_MAX_LEN];

// the catalog emptied
static CliCatalog *catalog_emptied(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs,
               .jobs_max = 2048u, .params = s_params, .params_max = 8192u, .steps = s_steps, .steps_max = 4096u,
               .request = s_args, .args_max = 16384u, .lists = s_lists, .lists_max = 32768u, .text_out = s_text,
               .text_max = sizeof(s_text));
    return &s_catalog;
}

// the catalog read from the tree. The call ignores the test where it finds no tree
static void tree_read(void)
{
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = s_root))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = s_root, .catalog = catalog_emptied());
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_tree_has_a_job_of_every_group(void)
{
    static const char *const s_groups[10] = {"build", "protocol", "ingest", "run",      "render",
                                             "sim",   "view",     "stage",  "pipeline", "test"};
    tree_read();
    for (unsigned int group = 0u; group < 10u; group += 1u)
    {
        int found = 0;
        for (unsigned int at = 0u; !found && (at < s_catalog.jobs); at += 1u)
        {
            found = cellul.eq(
                &(CatenaFinitaCfg){.src = s_catalog.job[at].group, .other = s_groups[group], .cap = CLI_POOL_BYTES});
        }
        TEST_ASSERT_TRUE_MESSAGE(found, s_groups[group]);
    }
}

void test_the_catalogs_memory_is_released_as_the_tree_is_read(void)
{
    tree_read();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_catalog_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_catalog_owner));
}
