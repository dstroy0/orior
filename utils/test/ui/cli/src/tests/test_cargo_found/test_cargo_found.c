// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cargo_found.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/cargo_found.c
//
// Its cases come from the first suite test_cargo_tests.
//
// test_cargo_tests.c: a tree's Rust tests: tests are found past strings, comments and lifetimes, a package's targets
// and modules name each test, and the harness's report places each result and failure
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/tests/cargo_report.h"
#include "ui/cli/src/tests/cargo_tests_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_rust_test_is_rust(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = "crate/src/lib.rs::at_top"));
}

void test_a_rust_file_is_rust(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = "crate/src/lib.rs"));
}

void test_a_python_test_is_not_rust(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = "tests/test_a.py::test_one"));
}
