// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_jobs.c
//
// Its cases come from the first suite test_command_line.
//
// test_command_line.c: the help's lines wrapped preserving every word and the width, the help staying within its width
// and naming every command, a run exiting as its program does, a job named by its id, the tail of its id or its title,
// and the values a run's words set on a job
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/interface.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the max lines and messages a case records
#define RECORDED_LINES 64u

// The lines a wrapping wrote
typedef struct
{
    char line[RECORDED_LINES][256];
    unsigned int count;
} WrappedLines;

static WrappedLines s_lines;

static int s_run_result;

static int s_run_python;

static int s_run_code;

// a job run, what it answered recorded, once for the process
static void run_result(void)
{
    static CliJob s_run_jobs[4];
    static CliParam s_run_params[4];
    static CliStep s_run_steps[4];
    static CliArg s_run_args[4];
    static unsigned int s_run_lists[16];
    static char s_run_text[4096];
    static CliCatalog s_run_catalog;
    char python[CLI_PATH_MAX_LEN];
    char root[CLI_PATH_MAX_LEN];
    char script[CLI_PATH_MAX_LEN];
    if (s_run_result)
    {
        return;
    }
    s_run_result = 1;
    s_run_python = EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python);
    if (!s_run_python)
    {
        return;
    }
    cli_unity_folder("channel", root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "print.py", .joined = script);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = script,
                     .bytes = "print('done')\n", .size = 14ULL);
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_run_catalog, .jobs = s_run_jobs,
               .jobs_max = 4u, .params = s_run_params, .params_max = 4u, .steps = s_run_steps, .steps_max = 4u,
               .request = s_run_args, .args_max = 4u, .lists = s_run_lists, .lists_max = 16u, .text_out = s_run_text,
               .text_max = 4096u);
    const unsigned int job =
        EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_run_catalog, .id = "test/print",
                   .group = "test", .title = "print", .file = "print.py", .about = "", .opens = "");
    EMBED_CALL(cli_catalog_text_program.step, CliCatalogTextProgramCfg, .catalog = &s_run_catalog,
               .program = CLI_PROGRAM_PYTHON, .text = "print.py", .tool_program = NULL, .system = 0);
    s_run_code = EMBED_CALL(cli_command_line_root_internal.job_run, CliCommandLineRootCtx, .root = root,
                            .catalog = &s_run_catalog, .job = job, .words = NULL, .count = 0u);
}

void setUp(void)
{
    cli_unity_begun();
    s_lines.count = 0u;
}

void tearDown(void)
{
}

void test_a_run_at_the_terminal_exits_0(void)
{
    run_result();
    if (!s_run_python)
    {
        TEST_IGNORE_MESSAGE("no Python on this machine");
    }
    TEST_ASSERT_EQUAL_INT(0, s_run_code);
}
