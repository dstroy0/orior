// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runner_start.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/runner_start.c
//
// Its cases come from the first suite test_runner.
//
// test_runner.c: stop ends a build and every process it started at once, a setting is set in the step's environment and
// leads its line, a variable set when a param has a value is set only then, and words split as a shell splits them
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/runs/runner.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliJob s_jobs[256];

static CliParam s_params[1024];

static CliStep s_steps[256];

static CliArg s_args[2048];

static unsigned int s_lists[4096];

static char s_text[1u << 18u];

static CliCatalog s_catalog;

static CliValues s_values;

// the catalog emptied
static CliCatalog *catalog_emptied(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs,
               .jobs_max = 256u, .params = s_params, .params_max = 1024u, .steps = s_steps, .steps_max = 256u,
               .request = s_args, .args_max = 2048u, .lists = s_lists, .lists_max = 4096u, .text_out = s_text,
               .text_max = sizeof(s_text));
    return &s_catalog;
}

// a run's end ignored
static void run_ended(const CliEachEventCfg *args)
{
    (void)args;
}

// the test ignored where the machine has no bash
static void bash_required(void)
{
    char bash[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_runner_name.bash, CliRunnerNameCfg, .path = bash, .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("the machine has no bash");
    }
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_stop_ends_a_build_at_once(void)
{
    bash_required();
    char root[CLI_PATH_MAX_LEN];
    char src[CLI_PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)cli_container_init();
    cli_unity_folder("runner_stop", root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(root, "src/build_slow.sh", "#!/usr/bin/env bash\nsleep 30\necho late\n");
    EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = root, .catalog = catalog_emptied());
    const unsigned int job =
        EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = &s_catalog, .id = "build/src/build_slow.sh");
    TEST_ASSERT_NOT_EQUAL(CLI_CATALOG_NONE, job);
    EMBED_CALL(cli_catalog_key_values.values_begin, CliCatalogKeyValuesCfg, .values_out = &s_values);
    EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = &s_values,
               .key = "arguments", .value = "");
    EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = &s_values, .key = "trace",
               .value = "quiet");
    unsigned long long run = 0ULL;
    const CliRunSink sink = {run_ended, NULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_runner_err_msg.runs_start, CliRunnerErrMsgCfg, .sink = sink, .root = root,
                                .catalog = &s_catalog, .job = job, .values = &s_values, .run_number_pointer = &run,
                                .err_msg = &err_msg));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1500u);
    const unsigned long long stop_ms = cli_clock_milliseconds();
    (void)EMBED_CALL(cli_runner_err_msg_run_number.runs_stop, CliRunnerErrMsgRunNumberCfg, .run_number = run,
                     .err_msg = &err_msg);
    EMBED_CALL(cli_runner_err_msg_run_number.runs_wait, CliRunnerErrMsgRunNumberCfg, .run_number = run);
    TEST_ASSERT_LESS_THAN_UINT64(5000ULL, cli_clock_milliseconds() - stop_ms);
}
