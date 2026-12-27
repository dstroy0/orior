// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runner_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/runner_run.c
//
// Each case starts a job of its own catalog in a tree of the case. It waits for the end and reads what the run
// reported. The steps are bash scripts of the tree. A job that builds a program writes it where npm's build puts it.
//
// The source compiles here too, under a stand-in of the pool's guard that refuses the temporary cell a case names
#include "includes/base/pool/pool.h"
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary cell at count `s_refused` that the pool refuses, none where 0, counted from the run's start
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/runs/runner_run.c"
#undef g_platform_guard

// the catalog's storage, its values, and the tree
static CatalogJob s_jobs[8];
static Param s_params[8];
static CatalogStep s_steps[8];
static Arg s_args[8];
static unsigned int s_lists[16];
static char s_text[1u << 18u];
static Catalog s_catalog;
static Values s_values;
static char s_root[PATH_MAX_LEN];

// what the run reported: its lines, each after a newline, and its end
static char s_lines[1u << 14u];
static unsigned long long s_lines_at;
static int s_ended;
static int s_has_code;
static long long s_code;
static int s_stopped;
static unsigned int s_views;
static char s_made[PATH_MAX_LEN];

static void reported(const EachEventCfg *args)
{
    const RunEvent *const event = args->event;
    if (event->type == RUN_EVENT_LINE)
    {
        VerbaLinea line = {s_lines, EMBED_SIZEOF(s_lines), s_lines_at};
        mmgr_line_ch(&line, '\n');
        mmgr_line_put(&line, event->text);
        if (mmgr_line_finish(&line) != 0ULL)
        {
            s_lines_at = line.at;
        }
    }
    else if (event->type == RUN_EVENT_END)
    {
        s_ended = 1;
        s_has_code = event->has_code;
        s_code = event->code;
        s_stopped = event->stopped;
        s_views = event->view_count;
        s_made[0] = '\0';
        if (event->made != EMBED_NULL)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_made, .src = event->made, .cap = EMBED_SIZEOF(s_made)});
        }
    }
}

// a job `id` that opens `opens`, begun in an empty catalog
static void job_begun(const char *id, const char *opens)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 8u,
               .params = s_params, .params_max = 8u, .steps = s_steps, .steps_max = 8u, .request = s_args,
               .args_max = 8u, .lists = s_lists, .lists_max = 16u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    (void)EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_catalog, .id = id, .group = "check",
                     .title = id, .file = "", .about = "", .opens = opens);
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
}

// a step of the job: the bash script `script` of the tree, or the program the build made where `script` is EMBED_NULL
static void step_put(const char *script)
{
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = &s_catalog,
               .text = (script != EMBED_NULL) ? script : "",
               .program = (script != EMBED_NULL) ? PROGRAM_BASH : PROGRAM_CREATED, .tool_program = EMBED_NULL,
               .system = 0);
}

// the job started in the tree and waited for: 1 where it started
static unsigned long long s_run;

static int started(void)
{
    s_lines[0] = '\0';
    s_lines_at = 0ULL;
    s_ended = 0;
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(runner_err_msg.runs_start, RunnerErrMsgCfg, .err_msg = &err_msg, .root = s_root,
                    .catalog = &s_catalog, .job = 0u, .values = &s_values, .sink = (RunSink){reported, EMBED_NULL},
                    .run_number_pointer = &s_run))
    {
        return 0;
    }
    EMBED_CALL(runner_err_msg_run_number.runs_wait, RunnerErrMsgRunNumberCfg, .run_number = s_run);
    return 1;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    cli_unity_folder("runner_run_tree", s_root);
}

void tearDown(void)
{
}

void test_a_step_that_fails_ends_the_run_with_its_code_and_the_steps_after_it_do_not_run(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    cli_unity_file(s_root, "one.sh", "echo first\nexit 3\n");
    cli_unity_file(s_root, "two.sh", "echo second\n");
    job_begun("check/fails", "");
    step_put("one.sh");
    step_put("two.sh");
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_TRUE(s_ended);
    TEST_ASSERT_TRUE(s_has_code);
    TEST_ASSERT_EQUAL_INT64(3LL, s_code);
    CLI_TEST_ASSERT_CONTAINS("first", s_lines);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_lines, .cap = EMBED_SIZEOF(s_lines), .other = "second", .other_cap = POOL_BYTES}));
}

void test_a_job_that_opens_views_ends_with_the_pages_its_steps_wrote(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    cli_unity_file(s_root, "pages.sh", "echo '<p>a</p>' > \"$VIEW_OUT/a.html\"\necho done\n");
    job_begun("check/pages", "views");
    step_put("pages.sh");
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_INT64(0LL, s_code);
    TEST_ASSERT_EQUAL_UINT(1u, s_views);
}

// A tree of npm's build script, whose build step writes its program `hello` where npm's build puts it, at build/exe.
// The program is a shell script that prints `line`. A build that `fails` writes nothing and exits with 1
static void hello_tree(const char *line, int fails)
{
    cli_unity_file(s_root, "package.json", "{}\n");
    char script[512];
    VerbaLinea text = {script, EMBED_SIZEOF(script), 0ULL};
    if (fails)
    {
        mmgr_line_put(&text, "echo no build\nexit 1\n");
    }
    else
    {
        mmgr_line_put(&text, "mkdir -p build/exe\nprintf '#!/bin/sh\\necho ");
        mmgr_line_put(&text, line);
        mmgr_line_put(&text, "\\n' > build/exe/hello\nchmod +x build/exe/hello\n");
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&text));
    cli_unity_file(s_root, "make.sh", script);
}

void test_a_job_that_builds_a_program_runs_it_and_ends_with_its_path(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    hello_tree("hi there", 0);
    job_begun("executable/package.json:hello", "program");
    step_put("make.sh");
    step_put(EMBED_NULL);
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_INT64_MESSAGE(0LL, s_code, s_lines);
    CLI_TEST_ASSERT_CONTAINS("hi there", s_lines);
    TEST_ASSERT_EQUAL_STRING("build/exe/hello", s_made);
}

void test_a_build_that_fails_makes_no_program_and_says_what_to_look_at(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    hello_tree("", 1);
    job_begun("executable/package.json:hello", "program");
    step_put("make.sh");
    step_put(EMBED_NULL);
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_NOT_EQUAL_INT64(0LL, s_code);
    TEST_ASSERT_EQUAL_STRING("", s_made);
}

void test_a_program_the_build_did_not_make_is_not_run(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    hello_tree("hi", 0);
    job_begun("executable/package.json:missing", "program");
    step_put("make.sh");
    step_put(EMBED_NULL);
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_FALSE(s_has_code);
    // a job whose id names no build script finds no program either
    job_begun("check/plain", "program");
    step_put(EMBED_NULL);
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_FALSE(s_has_code);
}

void test_a_run_stopped_ends_stopped(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    cli_unity_file(s_root, "long.sh", "echo waiting\nsleep 30\n");
    job_begun("check/long", "");
    step_put("long.sh");
    s_ended = 0;
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(runner_err_msg.runs_start, RunnerErrMsgCfg, .err_msg = &err_msg, .root = s_root,
                                .catalog = &s_catalog, .job = 0u, .values = &s_values,
                                .sink = (RunSink){reported, EMBED_NULL}, .run_number_pointer = &s_run));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    TEST_ASSERT_TRUE(EMBED_CALL(runner_err_msg_run_number.runs_stop, RunnerErrMsgRunNumberCfg, .run_number = s_run,
                                .err_msg = &err_msg));
    EMBED_CALL(runner_err_msg_run_number.runs_wait, RunnerErrMsgRunNumberCfg, .run_number = s_run);
    TEST_ASSERT_TRUE(s_ended);
    TEST_ASSERT_TRUE(s_stopped);
}

// the run started with the temporary cell at count `count` refused, counted from the start
static int started_refusing(unsigned int count)
{
    s_taken = 0u;
    s_refused = count;
    const int ran = started();
    s_refused = 0u;
    return ran;
}

void test_a_run_with_no_cell_for_its_record_does_not_start_and_with_none_past_it_still_ends(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    cli_unity_file(s_root, "pages.sh", "echo '<p>a</p>' > \"$VIEW_OUT/a.html\"\n");
    job_begun("check/pages", "views");
    step_put("pages.sh");
    // The start takes the first two cells, for the check of the steps and for the job. With one of them refused, no
    // run starts and none ends
    for (unsigned int at = 1u; at <= 2u; at += 1u)
    {
        TEST_ASSERT_FALSE(started_refusing(at));
        TEST_ASSERT_FALSE(s_ended);
    }
    // the run takes each cell after those, for its steps, their path, their lines and its pages. It ends each time
    for (unsigned int at = 3u; at <= 16u; at += 1u)
    {
        TEST_ASSERT_TRUE(started_refusing(at));
        TEST_ASSERT_TRUE(s_ended);
    }
}

void test_a_job_whose_step_passes_its_room_does_not_start(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the steps here are bash scripts and make");
#endif
    job_begun("check/too-long", "");
    step_put("x.sh");
    // one literal word past the room of the words' text
    static char s_long[WORDS_TEXT + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'w', .bytes = EMBED_SIZEOF(s_long) - 1u});
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_LIT, .a = s_long,
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    // the runner checks each step's command before the run starts
    TEST_ASSERT_FALSE(started());
}
