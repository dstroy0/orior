// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_profile_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/profile_pane.c
//
// Its cases come from the first suite test_profile_pane.
//
// test_profile_pane.c: the Profile pane against reports that the suite passes to its sink, as a profile run writes
// them.
//
// - With no counts, one notice row shows.
// - A report of counts makes the table, the most time first, with the own time and the memory of each function.
// - A function in a recursion counts once for each look. A file outside the tree does not open.
// - A zoom narrows the table to the functions below it. Zoom Out and Show the Whole Run widen it again.
// - A zoom on a function with nothing below it shows a notice under the chain.
// - Two functions with one name need their file and line.
// - An end with an error shows the last line of the program's errors, as a failure.
// - The reports of a run that the pane stopped go back unread
#include "ui/cli/src/debug/profile_pane.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the counts of a run of ten looks: main calls work, work calls helper of p.py, and main calls helper of lib.py
#define CHECK_COUNTS                                                                                                   \
    "{\"type\":\"counts\",\"counts\":{\"time\":{"                                                                      \
    "\"main\\tp.py\\t1\\nwork\\tp.py\\t5\":6,"                                                                         \
    "\"main\\tp.py\\t1\\nwork\\tp.py\\t5\\nhelper\\tp.py\\t9\":3,"                                                     \
    "\"main\\tp.py\\t1\\nhelper\\tlib.py\\t3\":1},"                                                                    \
    "\"memory\":{\"main\\tp.py\\t1\\nwork\\tp.py\\t5\":2048},\"samples\":10,\"seconds\":1.25}}"

void setUp(void)
{
    cli_unity_begun();
    EMBED_CALL(cli_profile_pane.begin, CliProfilePaneCfg, .woken = EMBED_NULL);
}

void tearDown(void)
{
}

// `json` passed to `sink`, then the step run: its result
static int report_through(CliJsonSink sink, const char *json)
{
    sink.emit(&(EachJsonSizeCfg){.context = sink.context, .json = json, .size = CLI_UNITY_LENGTH(json)});
    return EMBED_CALL(cli_profile_pane.step, CliProfilePaneCfg, .now_ms = 1ULL);
}

static int report(const char *json)
{
    return report_through(EMBED_CALL(cli_profile_pane.sink, CliProfilePaneCfg, .now_ms = 0ULL), json);
}

static CliProfilePaneRow s_row;

static const CliProfilePaneRow *row_at(unsigned int at)
{
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = at, .row = &s_row));
    return &s_row;
}

static unsigned int rows(void)
{
    return EMBED_CALL(cli_profile_pane.rows, CliProfilePaneCfg, .now_ms = 0ULL);
}

// the command of the pane `name` run on `count` of `words`: its result, with why in `s_why`
static char s_why[256];

static int zoomed(const char *const *words, unsigned int count)
{
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done =
        EMBED_CALL(cli_profile_pane.zoom, CliProfilePaneCfg, .words = words, .count = count, .err_msg = &why);
    (void)mmgr_line_finish(&why);
    return done;
}

void test_with_no_counts_one_notice_row_shows(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, rows());
    TEST_ASSERT_EQUAL_UINT(CLI_PROFILE_ROW_NOTICE, row_at(0u)->type);
    CLI_TEST_ASSERT_TEXT("Profile File (Run menu) profiles the Python file in the editor.", s_row.text,
                         s_row.text_length);
    CliProfilePaneRow none;
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = 1u, .row = &none));
}

void test_the_counts_make_the_table_the_most_time_first(void)
{
    TEST_ASSERT_EQUAL_INT(1, report(CHECK_COUNTS));
    TEST_ASSERT_EQUAL_UINT(4u, rows());
    const CliProfilePaneRow *const main_row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_PROFILE_ROW_FUNCTION, main_row->type);
    CLI_TEST_ASSERT_TEXT("main", main_row->text, main_row->text_length);
    CLI_TEST_ASSERT_TEXT("p.py:1", main_row->second, main_row->second_length);
    CLI_TEST_ASSERT_TEXT("100.0%, own 0.0%, 2.0 KB", main_row->third, main_row->third_length);
    const CliProfilePaneRow *const work = row_at(1u);
    CLI_TEST_ASSERT_TEXT("work", work->text, work->text_length);
    CLI_TEST_ASSERT_TEXT("90.0%, own 60.0%, 2.0 KB", work->third, work->third_length);
    TEST_ASSERT_EQUAL_STRING("p.py", work->path);
    TEST_ASSERT_EQUAL_UINT(4u, work->line);
    TEST_ASSERT_EQUAL_INT(1, work->placed);
    const CliProfilePaneRow *const helper = row_at(2u);
    CLI_TEST_ASSERT_TEXT("p.py:9", helper->second, helper->second_length);
    CLI_TEST_ASSERT_TEXT("30.0%, own 30.0%", helper->third, helper->third_length);
    const CliProfilePaneRow *const other = row_at(3u);
    CLI_TEST_ASSERT_TEXT("lib.py:3", other->second, other->second_length);
    CliProfilePaneStatus status;
    EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
    TEST_ASSERT_EQUAL_INT(0, status.failed);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = status.text,
                                                        .cap = status.length,
                                                        .other = "10 samples over 1.2 s",
                                                        .other_cap = EMBED_SIZEOF("10 samples over 1.2 s")}));
}

void test_a_function_in_a_recursion_counts_once_a_look(void)
{
    TEST_ASSERT_EQUAL_INT(1, report("{\"type\":\"counts\",\"counts\":{\"time\":{"
                                    "\"walk\\t/usr/lib/w.py\\t2\\nwalk\\t/usr/lib/w.py\\t2\\n"
                                    "walk\\t/usr/lib/w.py\\t2\":4},"
                                    "\"memory\":{},\"samples\":4,\"seconds\":0.5}}"));
    TEST_ASSERT_EQUAL_UINT(1u, rows());
    const CliProfilePaneRow *const walk = row_at(0u);
    CLI_TEST_ASSERT_TEXT("100.0%, own 100.0%", walk->third, walk->third_length);
    TEST_ASSERT_EQUAL_INT(0, walk->placed);
}

void test_a_zoom_narrows_the_table_and_zoom_out_and_the_whole_run_widen_it(void)
{
    TEST_ASSERT_EQUAL_INT(1, report(CHECK_COUNTS));
    const char *const work[1] = {"work"};
    TEST_ASSERT_EQUAL_INT(1, zoomed(work, 1u));
    TEST_ASSERT_EQUAL_UINT(2u, rows());
    const CliProfilePaneRow *const chain = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_PROFILE_ROW_ZOOM, chain->type);
    CLI_TEST_ASSERT_TEXT("work", chain->text, chain->text_length);
    CLI_TEST_ASSERT_TEXT("90.0%, 2.0 KB", chain->third, chain->third_length);
    const CliProfilePaneRow *const below = row_at(1u);
    TEST_ASSERT_EQUAL_UINT(1u, below->depth);
    CLI_TEST_ASSERT_TEXT("helper", below->text, below->text_length);
    CLI_TEST_ASSERT_TEXT("30.0%, own 30.0%", below->third, below->third_length);
    const char *const helper[1] = {"helper"};
    TEST_ASSERT_EQUAL_INT(1, zoomed(helper, 1u));
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    TEST_ASSERT_EQUAL_UINT(CLI_PROFILE_ROW_NOTICE, row_at(2u)->type);
    CLI_TEST_ASSERT_TEXT("No function runs below the zoomed function.", s_row.text, s_row.text_length);
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_profile_pane.zoom_out, CliProfilePaneCfg, .err_msg = &why));
    TEST_ASSERT_EQUAL_UINT(2u, rows());
    EMBED_CALL(cli_profile_pane.whole, CliProfilePaneCfg, .now_ms = 0ULL);
    TEST_ASSERT_EQUAL_UINT(4u, rows());
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_profile_pane.zoom_out, CliProfilePaneCfg, .err_msg = &why));
}

void test_two_functions_with_one_name_need_their_file_and_line(void)
{
    TEST_ASSERT_EQUAL_INT(1, report(CHECK_COUNTS));
    const char *const helper[1] = {"helper"};
    TEST_ASSERT_EQUAL_INT(0, zoomed(helper, 1u));
    TEST_ASSERT_EQUAL_STRING("two functions are named helper: give its file:line too", s_why);
    const char *const placed[2] = {"helper", "lib.py:3"};
    CliProfilePaneRow row;
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_profile_pane.function, CliProfilePaneCfg, .words = placed, .count = 2u,
                                        .row = &row, .err_msg = &why));
    TEST_ASSERT_EQUAL_STRING("lib.py", row.path);
    TEST_ASSERT_EQUAL_UINT(2u, row.line);
    const char *const missing[1] = {"nothing"};
    TEST_ASSERT_EQUAL_INT(0, zoomed(missing, 1u));
    TEST_ASSERT_EQUAL_STRING("the profile has no function nothing", s_why);
}

void test_an_end_with_an_error_shows_the_last_error_line_as_a_failure(void)
{
    TEST_ASSERT_EQUAL_INT(0, report("{\"type\":\"output\",\"text\":\"ValueError: bad\",\"error\":true}"));
    TEST_ASSERT_EQUAL_INT(1, report("{\"type\":\"done\",\"code\":1,\"message\":\"\"}"));
    CliProfilePaneStatus status;
    EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
    TEST_ASSERT_EQUAL_INT(1, status.failed);
    TEST_ASSERT_EQUAL_INT(0, status.running);
    CLI_TEST_ASSERT_TEXT(" ended with an error: ValueError: bad", status.text, status.length);
}

void test_the_reports_of_a_stopped_run_go_back_unread(void)
{
    const CliJsonSink before = EMBED_CALL(cli_profile_pane.sink, CliProfilePaneCfg, .now_ms = 0ULL);
    EMBED_CALL(cli_profile_pane.stop, CliProfilePaneCfg, .now_ms = 0ULL);
    TEST_ASSERT_EQUAL_INT(0, report_through(before, CHECK_COUNTS));
    TEST_ASSERT_EQUAL_UINT(CLI_PROFILE_ROW_NOTICE, row_at(0u)->type);
}
