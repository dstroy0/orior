// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_job_runs_form.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/job_runs_form.c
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

// the first job, its group opened and the job chosen: the row of its first param
static unsigned int alpha_chosen(void)
{
    store_read();
    (void)pressed(0u);
    (void)pressed(1u);
    return row_of(CLI_JOB_RUN_PARAM, 0u);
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

void test_the_form_takes_typed_values_and_choices_and_fills_the_defaults(void)
{
    (void)alpha_chosen();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_job_runs_field.focused, CliJobRunsFieldCfg, .length_out = NULL));
    TEST_ASSERT_EQUAL_INT(1, pressed(5u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_job_runs_field.focused, CliJobRunsFieldCfg, .length_out = NULL));
    typed("w");
    typed("\xc3\xa9x");
    CLI_TEST_ASSERT_TEXT("w\xc3\xa9x", row(5u).second, row(5u).second_length);
    (void)EMBED_CALL(cli_job_runs_field.key, CliJobRunsFieldCfg, .key_name = "Backspace");
    (void)EMBED_CALL(cli_job_runs_field.key, CliJobRunsFieldCfg, .key_name = "Backspace");
    CLI_TEST_ASSERT_TEXT("w", row(5u).second, row(5u).second_length);
    TEST_ASSERT_EQUAL_INT(0, pressed(4u));
    TEST_ASSERT_EQUAL_UINT(5u, row_of(CLI_JOB_RUN_CHOICE, 0u));
    (void)pressed(6u);
    (void)pressed(5u);
    CLI_TEST_ASSERT_TEXT("two one", row(4u).second, row(4u).second_length);
    TEST_ASSERT_EQUAL_UINT(CLI_JOB_RUN_CHOSEN, row(5u).flags & CLI_JOB_RUN_CHOSEN);
    (void)pressed(6u);
    CLI_TEST_ASSERT_TEXT("one", row(4u).second, row(4u).second_length);
    TEST_ASSERT_EQUAL_UINT(0u, row(6u).flags & CLI_JOB_RUN_CHOSEN);
    (void)pressed(3u);
    (void)pressed(5u);
    CLI_TEST_ASSERT_TEXT("arm", row(3u).second, row(3u).second_length);
    TEST_ASSERT_EQUAL_UINT(0u, row(3u).flags & CLI_JOB_RUN_DEFAULTED);
    // a choice of one value with a space in it is lit where it is the value, and the param shows its label
    (void)pressed(4u);
    TEST_ASSERT_EQUAL_UINT(CLI_JOB_RUN_CHOSEN, row(4u).flags & CLI_JOB_RUN_CHOSEN);
    TEST_ASSERT_EQUAL_UINT(0u, row(5u).flags & CLI_JOB_RUN_CHOSEN);
    CLI_TEST_ASSERT_TEXT("Host", row(3u).second, row(3u).second_length);
    EMBED_CALL(cli_job_runs_field.filter_focus, CliJobRunsFieldCfg, .length_out = NULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_job_runs_field.focused, CliJobRunsFieldCfg, .length_out = NULL));
    TEST_ASSERT_EQUAL_UINT(0u, row(3u).flags & CLI_JOB_RUN_FOCUSED);
    TEST_ASSERT_EQUAL_UINT(rows(), row_of(CLI_JOB_RUN_CHOICE, 0u));
}
