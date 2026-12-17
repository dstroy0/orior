// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_catalog_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/catalog_read.c
//
// A build script traces by default, and is quiet where the caller asks. A script of another group has no trace. A short
// name stores the folder and the name. A skeleton of reddo2d is a Build job, and the bake of impero is its step. A game
// of reddo2d is a Run job, and the game compositor is its step. The
// extent of a job counts what a copy of it takes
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

static char s_script[CLI_PATH_MAX_LEN];

// the catalog emptied
static CliCatalog *catalog_emptied(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs,
               .jobs_max = 2048u, .params = s_params, .params_max = 8192u, .steps = s_steps, .steps_max = 4096u,
               .request = s_args, .args_max = 16384u, .lists = s_lists, .lists_max = 32768u, .text_out = s_text,
               .text_max = sizeof(s_text));
    return &s_catalog;
}

// the param `key` of the job `job`, NULL where it has none
static const CliParam *param_of(unsigned int job, const char *key)
{
    const CliJob *const one = &s_catalog.job[job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        const CliParam *const param = &s_catalog.param[one->param_first + at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = &s_catalog, .text_u32 = param->key),
                                         .other = key,
                                         .cap = CLI_POOL_BYTES}))
        {
            return param;
        }
    }
    return NULL;
}

// a build script in a tree, read as the catalog's one job of the group `group`
static void script_read(const char *group)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder("catalog_trace", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/build_it.sh", "#!/usr/bin/env bash\necho built\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src/build_it.sh", .joined = s_script);
    EMBED_CALL(cli_catalog_path_internal.bash_alone, CliCatalogPathCtx, .catalog = catalog_emptied(), .root = s_root,
               .group = group, .path = s_script);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_builds_trace_is_verbose_by_default_or_quiet(void)
{
    script_read("build");
    const CliParam *const trace = param_of(0u, CLI_TRACE);
    TEST_ASSERT_NOT_NULL(trace);
    TEST_ASSERT_EQUAL_STRING(CLI_TRACE_VERBOSE, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = &s_catalog, .text_u32 = trace->fallback));
    TEST_ASSERT_EQUAL_UINT(2u, trace->choices);
    TEST_ASSERT_EQUAL_STRING(CLI_TRACE_VERBOSE,
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.list[trace->first]));
    TEST_ASSERT_EQUAL_STRING(CLI_TRACE_QUIET,
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.list[trace->first + 1u]));
}

void test_a_script_that_is_not_a_build_is_not_traced(void)
{
    script_read("run");
    TEST_ASSERT_NULL(param_of(0u, CLI_TRACE));
}

void test_a_short_name_stores_the_folder_and_the_name(void)
{
    char shortened[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_out_internal.catalog_short, CliCatalogOutCtx,
               .file = "examples/cell_tracking/build_driver.sh", .out = shortened);
    TEST_ASSERT_EQUAL_STRING("cell_tracking/build_driver.sh", shortened);
}

void test_a_short_name_past_its_room_shows_cut_to_it(void)
{
    static char s_file[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea line = {s_file, sizeof(s_file), 0ULL};
    mmgr_line_put(&line, "top/folder/");
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    (void)mmgr_line_finish(&line);
    char shortened[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_out_internal.catalog_short, CliCatalogOutCtx, .file = s_file, .out = shortened);
    TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = shortened, .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = shortened, .other = "folder/nnn", .bytes = 10u}));
}

void test_a_short_name_of_a_path_one_folder_deep_is_unchanged(void)
{
    char shortened[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_out_internal.catalog_short, CliCatalogOutCtx, .file = "src/build_engine.sh",
               .out = shortened);
    TEST_ASSERT_EQUAL_STRING("src/build_engine.sh", shortened);
}

void test_a_short_name_at_the_top_is_the_name_alone(void)
{
    char shortened[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_out_internal.catalog_short, CliCatalogOutCtx, .file = "run.sh", .out = shortened);
    TEST_ASSERT_EQUAL_STRING("run.sh", shortened);
}

// the text of the argument `at` of the step of the job `job`, its first text
static const char *arg_text(unsigned int job, unsigned int at)
{
    const CliStep *const step = &s_catalog.step[s_catalog.job[job].step_first];
    return EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                      .text_u32 = s_catalog.arg[step->first + at].text[0]);
}

void test_a_skeleton_is_a_build_job_that_impero_bakes_into_the_build_folder(void)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder("catalog_skeleton", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/hero.skeleton", "; The hero walks.\nskeleton hero\n");
    cli_unity_file(s_root, "src/.skeleton", "skeleton none\n");
    EMBED_CALL(cli_catalog_path_internal.builds, CliCatalogPathCtx, .catalog = catalog_emptied(), .root = s_root);
    TEST_ASSERT_EQUAL_UINT(1u, s_catalog.jobs);
    TEST_ASSERT_EQUAL_STRING("build/src/hero.skeleton",
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[0].id));
    TEST_ASSERT_EQUAL_STRING("The hero walks.",
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[0].about));
    TEST_ASSERT_EQUAL_UINT(1u, s_catalog.job[0].steps);
    const CliStep *const step = &s_catalog.step[s_catalog.job[0].step_first];
    TEST_ASSERT_EQUAL_UINT(CLI_PROGRAM_ORIOR, step->program);
    TEST_ASSERT_EQUAL_UINT(3u, step->args);
    TEST_ASSERT_EQUAL_STRING("bake", arg_text(0u, 0u));
    TEST_ASSERT_EQUAL_STRING("src/hero.skeleton", arg_text(0u, 1u));
    TEST_ASSERT_EQUAL_STRING("build/reddo2d", arg_text(0u, 2u));
}

void test_a_game_is_a_run_job_that_the_game_compositor_runs(void)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder("catalog_game", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/fight.game", "; Two fighters meet.\ngame fight\n");
    cli_unity_file(s_root, "src/.game", "game none\n");
    EMBED_CALL(cli_catalog_path_internal.builds, CliCatalogPathCtx, .catalog = catalog_emptied(), .root = s_root);
    TEST_ASSERT_EQUAL_UINT(1u, s_catalog.jobs);
    TEST_ASSERT_EQUAL_STRING("run/src/fight.game",
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[0].id));
    TEST_ASSERT_EQUAL_STRING("Two fighters meet.",
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[0].about));
    TEST_ASSERT_NOT_NULL(param_of(0u, "record"));
    TEST_ASSERT_NOT_NULL(param_of(0u, "replay"));
    TEST_ASSERT_NOT_NULL(param_of(0u, "speed"));
    TEST_ASSERT_EQUAL_UINT(1u, s_catalog.job[0].steps);
    const CliStep *const step = &s_catalog.step[s_catalog.job[0].step_first];
    TEST_ASSERT_EQUAL_UINT(CLI_PROGRAM_BUILT, step->program);
    TEST_ASSERT_EQUAL_STRING("reddo2d", EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                   .catalog_read = &s_catalog, .text_u32 = step->text));
    TEST_ASSERT_EQUAL_UINT(4u, step->args);
    TEST_ASSERT_EQUAL_STRING("src/fight.game", arg_text(0u, 0u));
    TEST_ASSERT_EQUAL_STRING("--record", arg_text(0u, 1u));
    TEST_ASSERT_EQUAL_STRING("--replay", arg_text(0u, 2u));
    TEST_ASSERT_EQUAL_STRING("--speed", arg_text(0u, 3u));
}

void test_a_jobs_extent_counts_what_a_copy_takes_and_the_deploy_jobs_come_after_the_catalogs(void)
{
    script_read("build");
    TEST_ASSERT_EQUAL_UINT(1u, s_catalog.jobs);
    CliCatalogExtent extent;
    EMBED_CALL(cli_catalog_from_index.job_extent, CliCatalogFromIndexCfg, .from = &s_catalog, .index = 0u,
               .extent = &extent);
    TEST_ASSERT_EQUAL_UINT(s_catalog.job[0].params, extent.params);
    TEST_ASSERT_EQUAL_UINT(s_catalog.job[0].steps, extent.steps);
    TEST_ASSERT_GREATER_THAN_UINT64(16ULL, extent.text);
    const unsigned int before = s_catalog.jobs;
    EMBED_CALL(cli_catalog_root.deploy_jobs, CliCatalogRootCfg, .catalog = &s_catalog, .root = s_root);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(before, s_catalog.jobs);
    TEST_ASSERT_FALSE(s_catalog.full);
}
