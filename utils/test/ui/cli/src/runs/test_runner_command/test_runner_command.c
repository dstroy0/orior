// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runner_command.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/runner_command.c
//
// test_runner_command.c: a bash step takes a value that fills its room less the NUL. It refuses a longer value, as a
// word or as a setting. It refuses a format past the room of its fill
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/catalog.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the bash of the case, the same on every machine. The case needs no other program
static int bash_given(const RunnerNameCfg *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "/bin/bash");
    return mmgr_line_finish(&line) != 0ULL;
}

static void python_given(const RunnerNameCfg *args)
{
    (void)args;
}

static int build_given(const RunnerNameCfg *args)
{
    (void)args;
    return 0;
}

static const RunnerNameNs s_test_name = {bash_given, python_given, build_given};

#define runner_name s_test_name
#include "ui/cli/src/runs/runner_command.c"
#undef runner_name

// the room of a value that a bash step passes on, its NUL among it
#define TEST_BASHED (PATH_MAX_LEN * 4u)

static CatalogJob s_jobs[4];

static Param s_params[4];

static CatalogStep s_steps[4];

static Arg s_args[4];

static unsigned int s_lists[4];

static char s_text[2u * TEST_BASHED];

static Catalog s_catalog;

static Values s_values;

static Command s_command;

static char s_displayed[2u * TEST_BASHED];

static char s_why[512];

// a value of `length` bytes, each `v`
static char s_long[TEST_BASHED + 1u];

// the catalog of one bash step emptied, and the values with it
static void step_created(void)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 4u,
               .params = s_params, .params_max = 4u, .steps = s_steps, .steps_max = 4u, .request = s_args,
               .args_max = 4u, .lists = s_lists, .lists_max = 4u, .text_out = s_text, .text_max = EMBED_SIZEOF(s_text));
    (void)EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_catalog, .id = "run", .group = "build",
                     .title = "run", .file = "run.sh", .about = "", .opens = "");
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = &s_catalog, .program = PROGRAM_BASH,
               .text = "run.sh", .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
}

// s_long made `length` bytes long
static const char *long_made(unsigned int length)
{
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        s_long[at] = 'v';
    }
    s_long[length] = '\0';
    return s_long;
}

// the command of the step with the values: 1, or 0 with why in s_why
static int command_made(void)
{
    VerbaLinea line = {s_displayed, EMBED_SIZEOF(s_displayed), 0ULL};
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int made = EMBED_CALL(runner_command_table.command, RunnerCommandCfg, .root = ".", .catalog = &s_catalog,
                                .step = &s_catalog.step[0], .values = &s_values, .command = &s_command,
                                .displayed = &line, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return made;
}

void setUp(void)
{
    cli_unity_begun();
    s_why[0] = '\0';
    step_created();
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- cli_for_bash ----

void test_a_bash_word_that_fills_its_room_less_the_nul_is_passed_on(void)
{
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_VALUE,
               .a = "input", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "input",
               .value = long_made(TEST_BASHED - 1u));
    TEST_ASSERT_TRUE(command_made());
    const char *const last = s_command.words.word_text[s_command.words.count - 1u];
    TEST_ASSERT_EQUAL_UINT64(TEST_BASHED - 1u, cellul.len(&(CatenaFinitaCfg){.src = last, .cap = 2u * TEST_BASHED}));
}

void test_a_bash_word_past_its_room_refuses_the_step(void)
{
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_VALUE,
               .a = "input", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "input",
               .value = long_made(TEST_BASHED));
    TEST_ASSERT_FALSE(command_made());
    TEST_ASSERT_EQUAL_STRING(command_line_message("runner-command.step-s-command-longer"), s_why);
}

void test_a_bash_setting_past_its_room_refuses_the_step(void)
{
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_ENV, .a = "INPUT",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "INPUT",
               .value = long_made(TEST_BASHED));
    TEST_ASSERT_FALSE(command_made());
    TEST_ASSERT_EQUAL_STRING(command_line_message("runner-command.step-s-command-longer"), s_why);
}

// ---- cli_arg_format_with ----

void test_a_format_past_the_room_of_its_fill_refuses_the_step(void)
{
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_FORMAT,
               .a = long_made(TEST_BASHED), .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    TEST_ASSERT_FALSE(command_made());
    TEST_ASSERT_EQUAL_STRING(command_line_message("runner-command.step-s-command-longer"), s_why);
}

void test_a_format_that_fills_its_room_less_the_nul_is_a_word(void)
{
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = &s_catalog, .type_u32 = ARG_FORMAT,
               .a = long_made(TEST_BASHED - 1u), .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    TEST_ASSERT_TRUE(command_made());
    const char *const last = s_command.words.word_text[s_command.words.count - 1u];
    TEST_ASSERT_EQUAL_UINT64(TEST_BASHED - 1u, cellul.len(&(CatenaFinitaCfg){.src = last, .cap = 2u * TEST_BASHED}));
}
