// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cargo_binary.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/cargo_binary.c
//
// test_cargo_binary.c: a line of Cargo's words names a test's program where its path fits a path's room. It marks one
// past the room. A test whose name passes the room of a path builds nothing
#include "includes/text/messages/messages.h"
#include "ui/cli/src/tests/cargo_tests.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the one test that the search finds, its name as the harness gives it in s_full
static char s_full[PATH_MAX_LEN + 1u];

static void find_given(const CliCargoTestsCfg *args)
{
    CliCargoFound *const found = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliCargoFound), g_cargo_owner);
    *args->tests = (CliCargoTests){found, (found != EMBED_NULL) ? 1u : 0u, 1u, EMBED_NULL, 0ULL, 0};
    if (found != EMBED_NULL)
    {
        *found = (CliCargoFound){0};
        found->test.id = "long";
        found->manifest = "Cargo.toml";
        found->target.type = CLI_CARGO_TEST;
        found->target.name = "t";
        found->full = s_full;
    }
}

static const CliCargoTestsNs s_test_tests = {find_given};

#define cli_cargo_tests_table s_test_tests
#include "ui/cli/src/tests/cargo_binary.c"
#undef cli_cargo_tests_table

// the test `t` that the lines name, a test target of its own
static CliCargoFound s_one;

// a line of Cargo's words, and the program path that it names
static char s_line[2u * PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN + 1u];

// the room that the line's program goes into, and a byte past it
static char s_program[PATH_MAX_LEN + 1u];

// the artifact of the test `t` built, its program at a path of `length` bytes: the line's size
static unsigned long long artifact_line(unsigned int length)
{
    s_path[0] = '/';
    for (unsigned int at = 1u; at < length; at += 1u)
    {
        s_path[at] = 'p';
    }
    s_path[length] = '\0';
    VerbaLinea line = {s_line, EMBED_SIZEOF(s_line), 0ULL};
    mmgr_line_put(&line, "{\"reason\":\"compiler-artifact\",\"profile\":{\"test\":true},"
                         "\"target\":{\"name\":\"t\",\"type\":[\"test\"]},\"executable\":\"");
    mmgr_line_put(&line, s_path);
    mmgr_line_put(&line, "\"}");
    return mmgr_line_finish(&line);
}

// what binary_line answers for the line
static int line_read(unsigned long long size)
{
    return EMBED_CALL(binary_line, CargoBinaryCtx, .one = &s_one, .line = s_line, .size = size, .program = s_program);
}

void setUp(void)
{
    cli_unity_begun();
    s_one = (CliCargoFound){0};
    s_one.target.type = CLI_CARGO_TEST;
    s_one.target.name = "t";
    s_program[0] = '\0';
    s_program[PATH_MAX_LEN] = 'z';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- binary_line ----

void test_a_program_whose_path_fills_its_room_less_the_nul_is_named(void)
{
    TEST_ASSERT_EQUAL_INT(1, line_read(artifact_line(PATH_MAX_LEN - 1u)));
    TEST_ASSERT_EQUAL_STRING(s_path, s_program);
}

void test_a_program_whose_path_passes_its_room_is_marked_and_not_written(void)
{
    TEST_ASSERT_EQUAL_INT(-1, line_read(artifact_line(PATH_MAX_LEN)));
    TEST_ASSERT_EQUAL_CHAR('\0', s_program[0]);
    TEST_ASSERT_EQUAL_CHAR('z', s_program[PATH_MAX_LEN]);
}

void test_a_line_of_another_target_names_no_program(void)
{
    s_one.target.name = "other";
    TEST_ASSERT_EQUAL_INT(0, line_read(artifact_line(8u)));
    TEST_ASSERT_EQUAL_CHAR('\0', s_program[0]);
}

// ---- cli_cargo_binary ----

void test_a_test_whose_name_passes_the_room_of_a_path_builds_nothing(void)
{
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        s_full[at] = 'f';
    }
    s_full[PATH_MAX_LEN] = '\0';
    char full[PATH_MAX_LEN + 1u];
    char package[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    full[PATH_MAX_LEN] = 'z';
    TEST_ASSERT_FALSE(EMBED_CALL(cli_cargo_tests_id.cargo_binary, CliCargoTestsIdCfg, .id = "long", .root = ".",
                                 .program = s_program, .full = full, .package = package, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_CHAR('z', full[PATH_MAX_LEN]);
    char expected[512];
    VerbaLinea named = {expected, EMBED_SIZEOF(expected), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "cargo-binary.test-name-too-long",
                                           .out = &named,
                                           .names = (const char *const[]){"id"},
                                           .values = (const char *const[]){"long"},
                                           .count = 1u});
    (void)mmgr_line_finish(&named);
    TEST_ASSERT_EQUAL_STRING(expected, why);
}
