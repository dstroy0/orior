// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_test_lines.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/test_runs.c
//
// Its cases come from the first suite test_test_runs.
//
// test_test_runs.c: the checks of the test runs. A run spreads by whole files, the largest first. The run reads verbose
// reports. A report records the message and line of each failure. A run reports each result, its failures and its
// coverage. The run reads the failures of unittest
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/job_ring/job_ring.h"
#include "ui/cli/src/tests/test_runs.c"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether a pytest verbose line reads as `id` with `outcome`, or, where `id` is EMBED_NULL, as none
static int pytest_line_is(const char *line, const char *id, const char *outcome)
{
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    const char *read = EMBED_NULL;
    if (!EMBED_CALL(cli_test_runs_size_internal.test_pytest_line, CliTestRunsSizeCtx, .line = line,
                    .size = CLI_UNITY_LENGTH(line), .id_u64s = &at, .id_size = &size, .outcome_pointer = &read))
    {
        return id == EMBED_NULL;
    }
    return (id != EMBED_NULL) && (size == CLI_UNITY_LENGTH(id)) &&
           (memor.cmp(&(MemoriaCfg){.src = line + at, .other = id, .bytes = size}) == 0) &&
           cellul.eq(&(CatenaFinitaCfg){.src = read, .other = outcome, .cap = POOL_BYTES});
}

// whether a unittest verbose line reads as `id` with `outcome`
static int unittest_line_is(const char *line, const char *id, const char *outcome)
{
    char read_id[PATH_MAX_LEN];
    const char *read = EMBED_NULL;
    return EMBED_CALL(cli_test_runs_size_line_internal.test_unittest_line, CliTestRunsSizeLineCtx, .line = line,
                      .size = CLI_UNITY_LENGTH(line), .id_out = read_id, .capacity = EMBED_SIZEOF(read_id),
                      .outcome_pointer = &read) &&
           cellul.eq(&(CatenaFinitaCfg){.src = read_id, .other = id, .cap = POOL_BYTES}) &&
           cellul.eq(&(CatenaFinitaCfg){.src = read, .other = outcome, .cap = POOL_BYTES});
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_pytests_verbose_line_is_read(void)
{
    TEST_ASSERT_TRUE(pytest_line_is("tests/test_a.py::TestX::test_two PASSED                [ 50%]",
                                    "tests/test_a.py::TestX::test_two", "passed"));
}

void test_pytests_verbose_line_is_read_with_a_tests_parameters(void)
{
    TEST_ASSERT_TRUE(
        pytest_line_is("tests/test_a.py::test_one[1-2] FAILED", "tests/test_a.py::test_one[1-2]", "failed"));
}

void test_pytests_summary_is_not_a_result(void)
{
    TEST_ASSERT_TRUE(pytest_line_is("FAILED tests/test_a.py::test_one - assert 1 == 2", EMBED_NULL, EMBED_NULL));
}

void test_unittests_verbose_line_is_read(void)
{
    TEST_ASSERT_TRUE(unittest_line_is("test_two (tests.test_a.Checks.test_two) ... ok",
                                      "tests/test_a.py::Checks::test_two", "passed"));
}

void test_unittests_verbose_line_reads_a_skipped_test(void)
{
    TEST_ASSERT_TRUE(unittest_line_is("test_three (pkg.test_b.Checks.test_three) ... skipped 'later'",
                                      "pkg/test_b.py::Checks::test_three", "skipped"));
}

void test_a_test_is_named_as_unittest_accepts_it(void)
{
    static Words s_words;
    EMBED_CALL(cli_test_runs_internal.test_dot, CliTestRunsCtx, .words = &s_words,
               .id = "pkg/test_b.py::Checks::test_three");
    TEST_ASSERT_EQUAL_UINT(1u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("pkg.test_b.Checks.test_three", s_words.word_text[0]);
}
