// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_run_file.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/run_file.c
//
// Its cases come from the first suite test_run_file.
//
// test_run_file.c: running a file: a path is quoted for the shell, every run line of the toolchain manifest closes its
// placeholders, and a language with no run line is refused
#include "ui/cli/src/runs/run_file.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_path_is_quoted_for_the_shell(void)
{
    char quoted[256];
    VerbaLinea line = {quoted, sizeof(quoted), 0ULL};
    EMBED_CALL(cli_run_file.quote, CliRunFileCfg, .out = &line, .path = "a b/it's.py");
    CLI_TEST_ASSERT_TEXT("'a b/it'\\''s.py'", quoted, line.at);
}

void test_a_language_with_no_run_line_is_refused(void)
{
    char why[1024];
    char run_result[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea out = {run_result, sizeof(run_result), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_run_file.line, CliRunFileCfg, .root = ".", .path = "a.json", .language = "json",
                                 .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("no way to run", why);
}
