// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runner_start.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/runner_run.c
//
// Its cases come from the first suite test_runner.
//
// test_runner.c: stop ends a build and every process it started at once, a setting is set in the step's environment and
// leads its line, a variable set when a param has a value is set only then, and words split as a shell splits them
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CatalogJob s_jobs[256];

static Param s_params[1024];

static CatalogStep s_steps[256];

static Arg s_args[2048];

static unsigned int s_lists[4096];

static char s_text[1u << 18u];

static Catalog s_catalog;

static Values s_values;

// the catalog emptied
static Catalog *catalog_emptied(void)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 256u,
               .params = s_params, .params_max = 1024u, .steps = s_steps, .steps_max = 256u, .request = s_args,
               .args_max = 2048u, .lists = s_lists, .lists_max = 4096u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    return &s_catalog;
}

// a run's end ignored
static void run_ended(const EachEventCfg *args)
{
    (void)args;
}

// the test ignored where the machine has no bash
static void bash_required(void)
{
    char bash[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(runner_name.bash, RunnerNameCfg, .path = bash, .err_msg = &err_msg))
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
    char root[PATH_MAX_LEN];
    char src[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)container_init();
    cli_unity_folder("runner_stop", root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(root, "src/build_slow.sh", "#!/usr/bin/env bash\nsleep 30\necho late\n");
    EMBED_CALL(catalog_root.read, CatalogRootCfg, .root = root, .catalog = catalog_emptied());
    const unsigned int job =
        EMBED_CALL(catalog_id.find, CatalogIdCfg, .catalog_read = &s_catalog, .id = "build/src/build_slow.sh");
    TEST_ASSERT_NOT_EQUAL(CATALOG_NONE, job);
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "arguments",
               .value = "");
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "trace",
               .value = "quiet");
    unsigned long long run = 0ULL;
    const RunSink sink = {run_ended, EMBED_NULL};
    TEST_ASSERT_TRUE(EMBED_CALL(runner_err_msg.runs_start, RunnerErrMsgCfg, .sink = sink, .root = root,
                                .catalog = &s_catalog, .job = job, .values = &s_values, .run_number_pointer = &run,
                                .err_msg = &err_msg));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1500u);
    const unsigned long long stop_ms = clock_milliseconds();
    (void)EMBED_CALL(runner_err_msg_run_number.runs_stop, RunnerErrMsgRunNumberCfg, .run_number = run,
                     .err_msg = &err_msg);
    EMBED_CALL(runner_err_msg_run_number.runs_wait, RunnerErrMsgRunNumberCfg, .run_number = run);
    TEST_ASSERT_LESS_THAN_UINT64(5000ULL, clock_milliseconds() - stop_ms);
}
