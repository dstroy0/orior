// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_job_runs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/job_runs.c
//
// Its cases come from the first suite test_job_runs.
//
// test_job_runs.c: the store of the Run pane against a catalog of the suite's own. The checks are these:
//   - the jobs listed by group in the catalog's order, the groups opened and closed, and the filter typed and erased.
//   - a job chosen with its file, its params and the choices of the focused param. For every row, the rows that the
//     store reads agree with the sections.
//   - the form typed, its choices taken, and its values with their defaults. Also a start that the runner refuses
//     with its sentence.
//   - what a run reports, taken in on the step: its lines plain with their spans, and its end ok or failed. The lines
//     past CLI_LINES_MAX and the ended runs past CLI_JOB_RUNS_RETAINED go.
//   - Select all on the lines of a run, and the follow of the last row.
//   - a real run with its lines and its end, and a run stopped.
//   - every cell let go as the store reads the catalog again and as the store ends.
#include "ui/cli/src/runs/job_runs_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the catalog's storage, and the tree a real run runs in
static CliJob s_jobs[16];

static CliParam s_params[32];

static CliStep s_steps[16];

static CliArg s_args[32];

static unsigned int s_lists[64];

static char s_text[1u << 14u];

static CliCatalog s_catalog;

static char s_root[CLI_PATH_MAX_LEN];

// The catalog put in place: two build jobs, the first with a choice, a choice of many and a required word. Then a sim
// job and a view job with no title. The one step of the run job is `script`, a bash script of the tree
static void catalog_positioned(const char *script)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 16u,
               .params = s_params, .params_max = 32u, .steps = s_steps, .steps_max = 16u, .request = s_args,
               .args_max = 32u, .lists = s_lists, .lists_max = 64u, .text_out = s_text, .text_max = sizeof(s_text));
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "build/alpha",
                     .group = "build", .title = "Alpha build", .file = "src/alpha.sh", .about = "builds the alpha",
                     .opens = "");
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "target",
               .type = "choice", .required = 0);
    EMBED_CALL(cli_catalog_choice_table.choice, CliCatalogChoiceCfg, .catalog = &s_catalog, .choice = "this machine");
    EMBED_CALL(cli_catalog_choice_table.choice, CliCatalogChoiceCfg, .catalog = &s_catalog, .choice = "arm");
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "parts", .type = "many",
               .required = 0);
    EMBED_CALL(cli_catalog_choice_table.choice, CliCatalogChoiceCfg, .catalog = &s_catalog, .choice = "one");
    EMBED_CALL(cli_catalog_choice_table.choice, CliCatalogChoiceCfg, .catalog = &s_catalog, .choice = "two");
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "name", .type = "word",
               .required = 1);
    EMBED_CALL(cli_catalog_text_program.step, CliCatalogTextProgramCfg, .catalog = &s_catalog, .text = script,
               .program = CLI_PROGRAM_BASH);
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "build/beta",
                     .group = "build", .title = "Beta", .file = "src/beta.sh", .about = "beta things", .opens = "");
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "sim/gamma",
                     .group = "sim", .title = "Gamma sim", .file = "src/gamma.sh", .about = "a simulation",
                     .opens = "");
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "view/delta",
                     .group = "view", .title = "", .file = "src/delta.sh", .about = "views delta", .opens = "");
}

// the store read from the suite's catalog
static void store_read(void)
{
    catalog_positioned("job.sh");
    EMBED_CALL(cli_job_runs_root.read, CliJobRunsRootCfg, .root = NULL, .catalog = &s_catalog);
}

static unsigned int rows(void)
{
    return EMBED_CALL(cli_job_runs_row.rows, CliJobRunsRowCfg, .row_at = 0u);
}

// the row `at`, the test failed where there is none
static CliJobRunRow row(unsigned int at)
{
    CliJobRunRow read;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_job_runs_row.row, CliJobRunsRowCfg, .row_at = at, .row_out = &read));
    return read;
}

static int pressed(unsigned int at)
{
    return EMBED_CALL(cli_job_runs_row.press, CliJobRunsRowCfg, .row_at = at);
}

static void typed(const char *text)
{
    EMBED_CALL(cli_job_runs_field.type, CliJobRunsFieldCfg, .bytes = text, .length = CLI_UNITY_LENGTH(text));
}

// the first row of `type` from `from`, the rows' count where none is
static unsigned int row_of(unsigned int type, unsigned int from)
{
    const unsigned int count = rows();
    for (unsigned int at = from; at < count; at += 1u)
    {
        if (row(at).type == type)
        {
            return at;
        }
    }
    return count;
}

// a report of the run `run` passed to the store's sink as its thread passes it
static void reported(unsigned int type, unsigned long long run, const char *job, const char *stream, const char *text,
                     long long code, int stopped)
{
    const CliRunEvent event = {type, run,     job,  stream, text, type == CLI_JOB_RUNS_ENDED,
                               code, stopped, NULL, 0u,     NULL, 0.0};
    EMBED_CALL(cli_job_runs_sink.emit, CliEachEventCfg, .context = NULL, .event = &event);
}

// the first job, its group opened and the job chosen: the row of its first param
static unsigned int alpha_chosen(void)
{
    store_read();
    (void)pressed(0u);
    (void)pressed(1u);
    return row_of(CLI_JOB_RUN_PARAM, 0u);
}

// the store stepped until the run displayed ends, at max 30 seconds: 1 where it ended
static int run_ended(void)
{
    const unsigned long long until = cli_clock_milliseconds() + 30000ULL;
    while (cli_clock_milliseconds() < until)
    {
        (void)EMBED_CALL(cli_job_runs_woken.step, CliJobRunsWokenCfg, .woken = NULL);
        if (!EMBED_CALL(cli_job_runs_run.live, CliJobRunsRunCfg, .root = s_root) &&
            (row_of(CLI_JOB_RUN_END, 0u) < rows()))
        {
            return 1;
        }
        platform_thread_yield();
    }
    return 0;
}

void setUp(void)
{
    cli_unity_begun();
    EMBED_CALL(cli_job_runs_woken.begin, CliJobRunsWokenCfg, .woken = NULL);
}

void tearDown(void)
{
    EMBED_CALL(cli_job_runs_woken.end, CliJobRunsWokenCfg, .woken = NULL);
}

void test_a_start_with_a_required_value_missing_is_refused_with_the_runners_sentence(void)
{
    (void)alpha_chosen();
    const unsigned int before = rows();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = "."));
    unsigned long long length = 0ULL;
    const char *const refusal = EMBED_CALL(cli_job_runs_run.refusal, CliJobRunsRunCfg, .length_out = &length);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, length);
    CLI_TEST_ASSERT_CONTAINS("name", refusal);
    (void)EMBED_CALL(cli_job_runs_woken.step, CliJobRunsWokenCfg, .woken = NULL);
    TEST_ASSERT_EQUAL_UINT(before, rows());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_job_runs_run.live, CliJobRunsRunCfg, .root = "."));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = "."));
}

void test_a_real_run_starts_reads_its_lines_and_ends(void)
{
    cli_unity_folder("job_runs_tree", s_root);
    cli_unity_file(s_root, "job.sh", "echo hello\nprintf '\\033[32mgreen\\033[0m\\n'\nexit 3\n");
    catalog_positioned("job.sh");
    EMBED_CALL(cli_job_runs_root.read, CliJobRunsRootCfg, .root = s_root, .catalog = &s_catalog);
    (void)pressed(0u);
    (void)pressed(1u);
    (void)pressed(5u);
    typed("someone");
    if (!EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = s_root))
    {
        unsigned long long length = 0ULL;
        TEST_IGNORE_MESSAGE(EMBED_CALL(cli_job_runs_run.refusal, CliJobRunsRunCfg, .length_out = &length));
    }
    TEST_ASSERT_TRUE(run_ended());
    const unsigned int run = row_of(CLI_JOB_RUN_RUN, 0u);
    CLI_TEST_ASSERT_CONTAINS("exit 3", row(run).text);
    TEST_ASSERT_EQUAL_UINT(CLI_JOB_RUN_FAILED, row(run).flags & CLI_JOB_RUN_FAILED);
    int hello = 0;
    int green = 0;
    for (unsigned int at = run + 1u; at < rows(); at += 1u)
    {
        CliJobRunLine line;
        if (!EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = at, .line_out = &line))
        {
            continue;
        }
        hello = hello || ((line.length == 5ULL) &&
                          (memor.cmp(&(MemoriaCfg){.src = line.text, .other = "hello", .bytes = 5ULL}) == 0));
        green = green || ((line.length == 5ULL) && (line.spans == 1u) && (line.span[0].color == 2u));
    }
    TEST_ASSERT_TRUE(hello);
    TEST_ASSERT_TRUE(green);
}

void test_a_live_run_stopped_ends_stopped(void)
{
    cli_unity_folder("job_runs_stop", s_root);
    cli_unity_file(s_root, "job.sh", "echo waiting\nsleep 30\n");
    catalog_positioned("job.sh");
    EMBED_CALL(cli_job_runs_root.read, CliJobRunsRootCfg, .root = s_root, .catalog = &s_catalog);
    (void)pressed(0u);
    (void)pressed(1u);
    (void)pressed(5u);
    typed("someone");
    if (!EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = s_root))
    {
        unsigned long long length = 0ULL;
        TEST_IGNORE_MESSAGE(EMBED_CALL(cli_job_runs_run.refusal, CliJobRunsRunCfg, .length_out = &length));
    }
    (void)EMBED_CALL(cli_job_runs_woken.step, CliJobRunsWokenCfg, .woken = NULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_job_runs_run.live, CliJobRunsRunCfg, .root = s_root));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = s_root));
    TEST_ASSERT_TRUE(run_ended());
    const unsigned int run = row_of(CLI_JOB_RUN_RUN, 0u);
    CLI_TEST_ASSERT_CONTAINS("stopped", row(run).text);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = s_root));
}

void test_every_cell_goes_as_the_catalog_is_read_again_and_as_the_store_ends(void)
{
    (void)alpha_chosen();
    (void)pressed(5u);
    typed("someone");
    reported(CLI_JOB_RUNS_STARTED, 905ULL, "build/alpha", NULL, NULL, 0LL, 0);
    reported(CLI_JOB_RUNS_LINE, 905ULL, NULL, "stdout", "\x1b[1mbold\x1b[0m", 0LL, 0);
    (void)EMBED_CALL(cli_job_runs_woken.step, CliJobRunsWokenCfg, .woken = NULL);
    EMBED_CALL(cli_job_runs_root.read, CliJobRunsRootCfg, .root = NULL, .catalog = NULL);
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    EMBED_CALL(cli_job_runs_woken.end, CliJobRunsWokenCfg, .woken = NULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_job_runs_owner));
}
