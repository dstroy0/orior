// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_breakpoints.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/breakpoints.c
//
// Its cases come from the first suite test_breakpoints.
//
// test_breakpoints.c: a breakpoint turns on and off at its file's line, and one set keeps its condition. The table
// writes its JSON as a debug session takes it, a file's breakpoints together. It reads that JSON back. The table
// refuses a text past its bound, and stays as it was
#include "ui/cli/src/debug/breakpoints.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_why[ERR_MSG_MAX_LEN];

static char s_json[1u << 14u];

static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    // a table with no tree saves nothing
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = EMBED_NULL);
}

void tearDown(void)
{
}

// the table's JSON
static const char *json_written(unsigned long long *length)
{
    VerbaLinea out = {s_json, EMBED_SIZEOF(s_json), 0ULL};
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &out);
    *length = mmgr_line_finish(&out);
    return s_json;
}

void test_a_breakpoint_turns_on_and_off_at_its_line(void)
{
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = "src/a.c", .line = 4u, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "src/a.c", .line = 4u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "src/a.c", .line = 5u));
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = "src/a.c", .line = 4u, .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "src/a.c", .line = 4u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
}

void test_the_json_puts_a_files_breakpoints_together_and_reads_back(void)
{
    (void)EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = "a.py", .line = 1u, .err_msg = &s_err_msg);
    (void)EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = "b.py", .line = 2u, .err_msg = &s_err_msg);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = "a.py", .line = 7u,
                                .condition = "x > 1", .err_msg = &s_err_msg));
    unsigned long long length = 0ULL;
    const char *const json = json_written(&length);
    CLI_TEST_ASSERT_TEXT("{\"a.py\":[{\"line\":1,\"condition\":\"\",\"hits\":\"\",\"log\":\"\"},"
                         "{\"line\":7,\"condition\":\"x > 1\",\"hits\":\"\",\"log\":\"\"}],"
                         "\"b.py\":[{\"line\":2,\"condition\":\"\",\"hits\":\"\",\"log\":\"\"}]}",
                         json, length);
    // the JSON read back gives the same table
    char copy[1u << 14u];
    memor.cpy(&(MemoriaCfg){.dst = copy, .src = json, .bytes = length + 1ULL});
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = EMBED_NULL);
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = copy, .size = length, .err_msg = &s_err_msg),
        s_why);
    TEST_ASSERT_EQUAL_UINT(3u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "a.py", .line = 7u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "b.py", .line = 2u));
}

void test_a_text_past_its_bound_is_refused_and_the_table_stays(void)
{
    char long_text[CLI_BREAKPOINT_CONDITION + 8u];
    memor.set(&(MemoriaCfg){.dst = long_text, .val = 'x', .bytes = EMBED_SIZEOF(long_text) - 1u});
    long_text[EMBED_SIZEOF(long_text) - 1u] = '\0';
    TEST_ASSERT_FALSE(EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = "a.py", .line = 3u,
                                 .condition = long_text, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    TEST_ASSERT_NOT_EQUAL(0ULL, s_err_msg.at);
}
