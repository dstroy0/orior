// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tests_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/tests_pane.c
//
// Its cases come from the first suite test_testing.
//
// test_testing.c: tests are found as pytest and unittest find them, a tree's configuration sets pytest's rules, and a
// tree is searched for its tests
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "includes/base/pool/pool.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/tests/cargo_tests.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/tests/testing.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the finder of the tree's tests, the run's start and stop, the notices, the saved choices and the
// pool. The reports of a run are the run's own JSON, passed through the pane's ring as a run's thread passes them

// the tests that the finder finds, and their count
static const CliTest *s_tests_found;
static unsigned int s_found_count;
// Whether the run starts, the why it gives where it does not, and what the run took: the count and the first name.
// Then the last notice posted and whether it was a failure. Last, the Parallel choice saved, EMBED_NULL for none
static int s_starts;
static const char *s_start_why;
static unsigned int s_supplied_count;
static char s_supplied_first[256];
static char s_notice[256];
static int s_notice_failed;
static const char *s_saved;
// the pool's refusals: of its next movable cell and of its next temporary cell
static int s_movable_refused;
static int s_temporary_refused;
static int s_wakes;

static void find_given(const CliTestingRootCfg *args)
{
    for (unsigned int at = 0u; at < s_found_count; at += 1u)
    {
        args->each(&(CliTestEachCfg){.context = args->context, .test = &s_tests_found[at]});
    }
}

static int start_given(const CliTestRunsRootCfg *args)
{
    s_supplied_count = args->count;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_supplied_first, .src = args->supplied[0], .cap = EMBED_SIZEOF(s_supplied_first)});
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, s_start_why);
    }
    return s_starts;
}

static void stop_given(void)
{
}

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = EMBED_SIZEOF(s_notice)});
    s_notice_failed = args->failed;
}

static const char *entry_given(const StateEntryCfg *args)
{
    if (s_saved == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = s_saved, .cap = args->capacity});
    return args->out;
}

static void woken(void)
{
    s_wakes += 1;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses its next movable or temporary cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static const CarcerMovableEntry *movable_refused(embed_word size, const CellOwner *owner)
{
    if (s_movable_refused)
    {
        s_movable_refused = 0;
        return EMBED_NULL;
    }
    return pool_guard()->movable_buf_alloc(size, owner);
}

// the movable write and read that the guard refuses, counted from 1 from the case's ask, 0 for none
static unsigned int s_write_refused;
static unsigned int s_read_refused;

static embed_bool write_refused(const CarcerMovableCfg *args)
{
    if ((s_write_refused != 0u) && (--s_write_refused == 0u))
    {
        return 0;
    }
    return pool_guard()->movable_buf_write(args);
}

static embed_bool read_refused(const CarcerMovableCfg *args)
{
    if ((s_read_refused != 0u) && (--s_read_refused == 0u))
    {
        return 0;
    }
    return pool_guard()->movable_buf_read(args);
}

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    if (s_temporary_refused)
    {
        s_temporary_refused = 0;
        return EMBED_NULL;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// whether the home folder is not there
static int s_homeless;

static int home_given(const FolderCtx *args)
{
    return !s_homeless && machine_home_folder(args);
}

static const FolderNs s_test_home = {.temp_folder = platform_temp_folder,
                                     .home_folder = home_given,
                                     .home_plugins = machine_home_plugins,
                                     .home_languages = machine_home_languages};
static const CliTestingRootNs s_test_find = {.tests_python_find = cli_tests_python_find, .tests_find = find_given};
static const CliTestRunsRootNs s_test_runs = {.start = start_given};

// the source compiled here, with the test's finder, run, notices, choices and guard
#define g_platform_guard s_test_guard
#define cli_testing_root s_test_find
#define cli_test_runs_root s_test_runs
#define cli_test_runs_stop stop_given
#define notice_post notice_given
#define state_entry_value entry_given
#define folder_internal s_test_home
#include "ui/cli/src/tests/tests_pane.c"
#undef g_platform_guard
#undef cli_testing_root
#undef cli_test_runs_root
#undef cli_test_runs_stop
#undef notice_post
#undef state_entry_value
#undef folder_internal

static CliTestRules s_rules;

static char s_ids[4096];

static VerbaLinea s_found = {s_ids, EMBED_SIZEOF(s_ids), 0ULL};

static unsigned int s_count;

// the found tests cleared
static void found_cleared(void)
{
    s_found.at = 0ULL;
    s_count = 0u;
}

void setUp(void)
{
    cli_unity_begun();
    found_cleared();
    EMBED_CALL(cli_testing_rules.test_rules_own, CliTestingRulesCfg, .rules = &s_rules);
    s_guard = *pool_guard();
    s_guard.movable_buf_alloc = movable_refused;
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.movable_buf_write = write_refused;
    s_guard.movable_buf_read = read_refused;
    s_write_refused = 0u;
    s_read_refused = 0u;
    s_movable_refused = 0;
    s_temporary_refused = 0;
    s_tests_found = EMBED_NULL;
    s_found_count = 0u;
    s_starts = 1;
    s_start_why = "";
    s_supplied_count = 0u;
    s_supplied_first[0] = '\0';
    s_notice[0] = '\0';
    s_notice_failed = -1;
    s_saved = EMBED_NULL;
    s_wakes = 0;
    s_homeless = 0;
    // each case starts with no coverage shown and no run on, whatever the case before left
    s_tests.covers = 0u;
    s_running = 0;
}

void tearDown(void)
{
}

void test_a_runs_spread_over_the_cores_is_set_and_saved(void)
{
    char home[PATH_MAX_LEN];
    cli_unity_folder("testing_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg, .on = 1);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .on = 0));
    EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg, .on = 0);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .on = 0));
}

// ---- the pane's rows, its runs and their reports ----

// the report `json` passed by a run's thread, then taken by the window's: whether the window took any
static int reported(const char *json)
{
    cli_tests_pane_event(&(EachJsonSizeCfg){.context = EMBED_NULL, .json = json, .size = CLI_UNITY_LENGTH(json)});
    return cli_tests_pane_changed(&(CliTestsPaneCfg){.root = EMBED_NULL});
}

// the row `at` into s_row: whether there is one
static CliTestsRow s_row;

static int row_at(unsigned int at)
{
    return cli_tests_pane_row(&(CliTestsPaneCfg){.at = at, .row = &s_row});
}

static unsigned int rows(void)
{
    return cli_tests_pane_rows(&(CliTestsPaneCfg){.root = EMBED_NULL});
}

// the summary into s_summary, whether the run failed into s_summary_failed: its bytes
static char s_summary[CLI_TESTS_SUMMARY];
static int s_summary_failed;

static unsigned long long summary(void)
{
    s_summary[0] = '\0';
    return cli_tests_pane_summary(&(CliTestsPaneCfg){.text = s_summary, .failed_out = &s_summary_failed});
}

// the tests read anew from the finder's `count` tests
static void tests_read(const CliTest *tests, unsigned int count)
{
    s_tests_found = tests;
    s_found_count = count;
    cli_tests_pane_read(&(CliTestsPaneCfg){.root = "."});
}

// a run of every test, or of the failed alone, with coverage where `cover`: whether it started
static int run(int failed, int cover)
{
    return cli_tests_pane_run(&(CliTestsPaneCfg){.root = ".", .failed = failed, .cover = cover});
}

// the run ended with no counts, where one goes on
static void run_ended(void)
{
    if (cli_tests_pane_running(&(CliTestsPaneCfg){.root = EMBED_NULL}))
    {
        (void)reported("{\"type\":\"done\"}");
    }
}

static const CliTest s_listed[4] = {{"a/t.py::test_one", "a/t.py", EMBED_NULL, "test_one", 3u},
                                    {"a/t.py::K::test_two", "a/t.py", "K", "test_two", 7u},
                                    {"b.rs::m::x", "b.rs", "m", "x", 1u},
                                    {"c.py::test_c", "c.py", EMBED_NULL, "test_c", 0u}};

void test_the_pane_holds_nothing_before_its_cell_is_taken(void)
{
    // the pane reads a report that comes before it takes its cell as nothing
    (void)reported("{\"type\":\"done\",\"passed\":3}");
    s_movable_refused = 1;
    tests_read(s_listed, 4u);
    TEST_ASSERT_FALSE(cli_tests_pane_loaded(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    TEST_ASSERT_FALSE(row_at(0u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, summary());
    TEST_ASSERT_FALSE(s_summary_failed);
    TEST_ASSERT_FALSE(cli_tests_pane_any_failed(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    cli_tests_pane_toggle(&(CliTestsPaneCfg){.at = 0u});
    TEST_ASSERT_FALSE(cli_tests_pane_said(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    // a run of the failed reads nothing first, and with no cell runs nothing
    TEST_ASSERT_FALSE(run(1, 0));
    // no tree read gives a pane with no tests
    cli_tests_pane_read(&(CliTestsPaneCfg){.root = EMBED_NULL});
    TEST_ASSERT_TRUE(cli_tests_pane_loaded(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    TEST_ASSERT_EQUAL_UINT64(0ULL, summary());
}

void test_the_parallel_choice_is_read_back_as_it_was_saved(void)
{
    s_saved = "false";
    cli_tests_pane_begin(&(CliTestsPaneCfg){.woken = woken});
    TEST_ASSERT_FALSE(cli_tests_pane_parallel(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    s_saved = "true";
    cli_tests_pane_begin(&(CliTestsPaneCfg){.woken = woken});
    TEST_ASSERT_TRUE(cli_tests_pane_parallel(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    s_saved = EMBED_NULL;
    cli_tests_pane_begin(&(CliTestsPaneCfg){.woken = woken});
    TEST_ASSERT_TRUE(cli_tests_pane_parallel(&(CliTestsPaneCfg){.root = EMBED_NULL}));
}

void test_the_tests_found_are_rows_under_their_files(void)
{
    tests_read(s_listed, 4u);
    (void)reported("{\"type\":\"coverage\"}");
    TEST_ASSERT_EQUAL_UINT(7u, rows());
    TEST_ASSERT_TRUE(row_at(0u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_FILE, s_row.type);
    TEST_ASSERT_EQUAL_STRING("t.py", s_row.name);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_row.folder_length);
    TEST_ASSERT_TRUE(s_row.open);
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_NONE, s_row.outcome);
    TEST_ASSERT_TRUE(row_at(2u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_TEST, s_row.type);
    TEST_ASSERT_EQUAL_STRING("K.test_two", s_row.name);
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_row.line);
    TEST_ASSERT_TRUE(row_at(3u));
    TEST_ASSERT_EQUAL_STRING("b.rs", s_row.name);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_row.folder_length);
    TEST_ASSERT_TRUE(row_at(4u));
    TEST_ASSERT_EQUAL_STRING("m::x", s_row.name);
    TEST_ASSERT_FALSE(row_at(7u));
    // a file's row closes and opens its tests; a test's row does neither
    cli_tests_pane_toggle(&(CliTestsPaneCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(5u, rows());
    TEST_ASSERT_TRUE(row_at(0u));
    TEST_ASSERT_FALSE(s_row.open);
    cli_tests_pane_toggle(&(CliTestsPaneCfg){.at = 2u});
    TEST_ASSERT_EQUAL_UINT(5u, rows());
    cli_tests_pane_toggle(&(CliTestsPaneCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(7u, rows());
}

void test_a_runs_reports_give_each_test_its_outcome_and_the_run_its_summary(void)
{
    tests_read(s_listed, 4u);
    TEST_ASSERT_TRUE(run(0, 0));
    TEST_ASSERT_EQUAL_UINT(3u, s_supplied_count);
    TEST_ASSERT_EQUAL_STRING("a/t.py", s_supplied_first);
    TEST_ASSERT_TRUE(cli_tests_pane_running(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    TEST_ASSERT_TRUE(cli_tests_pane_said(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    cli_tests_pane_begin(&(CliTestsPaneCfg){.woken = woken});
    TEST_ASSERT_TRUE(reported("{\"type\":\"started\",\"runner\":\"pytest\",\"workers\":2}"));
    TEST_ASSERT_EQUAL_INT(1, s_wakes);
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("Running with pytest over 2 processes: 0 done.", s_summary);
    TEST_ASSERT_TRUE(row_at(1u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_RUNNING, s_row.outcome);
    // a start again sets every test given running, over one process now
    (void)reported("{\"type\":\"started\",\"runner\":\"pytest\",\"workers\":1}");
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"a/t.py::test_one\",\"outcome\":\"passed\","
                   "\"seconds\":0.25}}");
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"a/t.py::K::test_two\",\"outcome\":\"failed\","
                   "\"message\":\"first line\\r\\nsecond\",\"line\":9,\"seconds\":1e-07}}");
    // a second message of the same test keeps the first
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"a/t.py::K::test_two\",\"outcome\":\"failed\","
                   "\"message\":\"later\",\"line\":9}}");
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"c.py::test_c\",\"outcome\":\"skipped\","
                   "\"seconds\":2}}");
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"b.rs::m::x\",\"outcome\":\"xfail\","
                   "\"seconds\":\"slow\"}}");
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"none::of_these\",\"outcome\":\"passed\"}}");
    (void)reported("{\"type\":\"other\"}");
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("Running with pytest over 1 process: 3 done.", s_summary);
    // the file's worst outcome and its counts, the test's time, its failed line and its message's first line
    TEST_ASSERT_TRUE(row_at(0u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_FAILED, s_row.outcome);
    TEST_ASSERT_EQUAL_UINT(1u, s_row.passed);
    TEST_ASSERT_EQUAL_UINT(1u, s_row.failed);
    TEST_ASSERT_TRUE(row_at(1u));
    TEST_ASSERT_EQUAL_UINT(250u, s_row.milliseconds);
    TEST_ASSERT_TRUE(row_at(2u));
    TEST_ASSERT_EQUAL_UINT64(9ULL, s_row.line);
    TEST_ASSERT_EQUAL_UINT(0u, s_row.milliseconds);
    TEST_ASSERT_TRUE(row_at(3u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_MESSAGE, s_row.type);
    TEST_ASSERT_EQUAL_STRING("first line", s_row.name);
    TEST_ASSERT_TRUE(row_at(5u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_NONE, s_row.outcome);
    TEST_ASSERT_TRUE(row_at(7u));
    TEST_ASSERT_EQUAL_UINT(2000u, s_row.milliseconds);
    TEST_ASSERT_EQUAL_UINT(8u, rows());
    // the coverage: a head row over every file, then a row of each file with its first missed line
    (void)reported("{\"type\":\"coverage\",\"files\":[{\"file\":\"a/t.py\",\"ran\":[1,2,3],\"missed\":[9,4,12]},"
                   "{\"file\":\"c.py\",\"ran\":[1],\"missed\":[]},{\"file\":\"d.py\"}]}");
    TEST_ASSERT_EQUAL_UINT(12u, rows());
    TEST_ASSERT_TRUE(row_at(8u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_COVER_HEAD, s_row.type);
    TEST_ASSERT_EQUAL_UINT(4u, s_row.passed);
    TEST_ASSERT_EQUAL_UINT(3u, s_row.failed);
    TEST_ASSERT_TRUE(row_at(9u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_COVER, s_row.type);
    TEST_ASSERT_EQUAL_STRING("a/t.py", s_row.name);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_row.line);
    TEST_ASSERT_TRUE(row_at(10u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_row.line);
    TEST_ASSERT_FALSE(row_at(12u));
    (void)reported("{\"type\":\"done\",\"passed\":1,\"failed\":1,\"skipped\":1,\"seconds\":1.26,\"message\":\"\"}");
    TEST_ASSERT_FALSE(cli_tests_pane_running(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("1 passed, 1 failed, 1 skipped in 1.3 s", s_summary);
    TEST_ASSERT_TRUE(s_summary_failed);
    TEST_ASSERT_TRUE(cli_tests_pane_any_failed(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    (void)reported("{\"type\":\"coverage\"}");
}

void test_a_run_of_the_failed_runs_them_alone_and_says_where_none_ran(void)
{
    // the outcomes stay from the last run: test_two failed
    TEST_ASSERT_TRUE(run(1, 0));
    TEST_ASSERT_EQUAL_UINT(1u, s_supplied_count);
    TEST_ASSERT_EQUAL_STRING("a/t.py::K::test_two", s_supplied_first);
    (void)reported("{\"type\":\"started\",\"runner\":\"pytest\",\"workers\":\"many\"}");
    // the tests not given count as none done
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    CLI_TEST_ASSERT_CONTAINS(": 0 done.", s_summary);
    (void)reported("{\"type\":\"done\",\"passed\":0,\"failed\":2,\"message\":\"two failed\"}");
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("0 passed, 2 failed in 0.0 s", s_summary);
    (void)reported("{\"type\":\"done\",\"passed\":1,\"failed\":0,\"message\":\"one passed\"}");
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("1 passed, 0 failed in 0.0 s", s_summary);
    (void)reported("{\"type\":\"done\",\"passed\":0,\"failed\":0,\"message\":\"no tests ran\"}");
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("No test ran: no tests ran", s_summary);
    (void)reported("{\"type\":\"done\",\"passed\":2,\"seconds\":0.04}");
    TEST_ASSERT_NOT_EQUAL(0ULL, summary());
    TEST_ASSERT_EQUAL_STRING("2 passed, 0 failed in 0.0 s", s_summary);
    TEST_ASSERT_FALSE(s_summary_failed);
}

void test_a_run_with_nothing_to_run_says_so(void)
{
    tests_read(s_listed, 4u);
    TEST_ASSERT_FALSE(run(1, 0));
    TEST_ASSERT_EQUAL_STRING("No tests failed in the last run.", s_notice);
    TEST_ASSERT_FALSE(s_notice_failed);
    TEST_ASSERT_FALSE(cli_tests_pane_running(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    s_tests_found = EMBED_NULL;
    s_found_count = 0u;
    TEST_ASSERT_FALSE(run(0, 0));
    TEST_ASSERT_EQUAL_STRING("No tests found. Use Run > Find Tests to discover tests.", s_notice);
    TEST_ASSERT_TRUE(s_notice_failed);
    // coverage runs the Python files alone: a tree of Rust tests alone has none to run
    s_tests_found = &s_listed[2];
    s_found_count = 1u;
    TEST_ASSERT_FALSE(run(0, 1));
    TEST_ASSERT_EQUAL_STRING("No tests found. Use Run > Find Tests to discover tests.", s_notice);
    s_tests_found = s_listed;
    s_found_count = 4u;
    TEST_ASSERT_TRUE(run(0, 1));
    TEST_ASSERT_EQUAL_UINT(2u, s_supplied_count);
    run_ended();
}

void test_a_run_that_does_not_start_says_why(void)
{
    tests_read(s_listed, 4u);
    s_starts = 0;
    s_start_why = "no python";
    TEST_ASSERT_FALSE(run(0, 0));
    TEST_ASSERT_EQUAL_STRING("no python", s_notice);
    TEST_ASSERT_FALSE(cli_tests_pane_running(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    s_start_why = "";
    TEST_ASSERT_FALSE(run(0, 0));
    TEST_ASSERT_EQUAL_STRING("Cannot run the tests.", s_notice);
    s_starts = 1;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(run(0, 0));
}

void test_the_tests_are_not_read_again_while_a_run_goes_on(void)
{
    tests_read(s_listed, 4u);
    TEST_ASSERT_TRUE(run(0, 0));
    tests_read(EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_UINT(7u, rows());
    cli_tests_pane_stop(&(CliTestsPaneCfg){.root = EMBED_NULL});
    run_ended();
}

void test_a_report_with_no_cell_is_passed_over(void)
{
    s_movable_refused = 1;
    TEST_ASSERT_FALSE(reported("{\"type\":\"done\"}"));
    s_temporary_refused = 1;
    TEST_ASSERT_TRUE(reported("{\"type\":\"done\",\"passed\":5}"));
    // the pane passes over a report whose size, text or end the cell does not take
    for (unsigned int at = 1u; at <= 3u; at += 1u)
    {
        s_write_refused = at;
        TEST_ASSERT_FALSE(reported("{\"type\":\"done\"}"));
    }
    // the pane reads a report that the cell does not give back whole as none
    s_read_refused = 2u;
    TEST_ASSERT_TRUE(reported("{\"type\":\"done\",\"passed\":7}"));
}

// the reports that a run's thread passes past the ring's room, and whether the thread passed them all
#define TESTS_PUSHED ((1u << TESTS_REPORTS_SHIFT) + 1u)
static volatile int s_pushed_all;

static void pusher(void *context)
{
    (void)context;
    static const char s_other[] = "{\"type\":\"other\"}";
    for (unsigned int at = 0u; at < TESTS_PUSHED; at += 1u)
    {
        cli_tests_pane_event(
            &(EachJsonSizeCfg){.context = EMBED_NULL, .json = s_other, .size = EMBED_SIZEOF(s_other) - 1u});
    }
    s_pushed_all = 1;
}

void test_a_report_past_the_rings_room_waits_for_the_window_to_take_one(void)
{
    cli_tests_pane_begin(&(CliTestsPaneCfg){.woken = EMBED_NULL});
    s_pushed_all = 0;
    const embed_u32 first = EMBED_ATOMIC_ADD_32(&s_report_ticket, 0u);
    TEST_ASSERT_TRUE(platform_thread_started(pusher, EMBED_NULL));
    // every report is under its ticket: the last waits for its place while the ring is full
    while ((embed_u32)(EMBED_ATOMIC_ADD_32(&s_report_ticket, 0u) - first) < TESTS_PUSHED)
    {
        platform_thread_yield();
    }
    TEST_ASSERT_FALSE(s_pushed_all);
    TEST_ASSERT_TRUE(cli_tests_pane_changed(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    while (!s_pushed_all)
    {
        platform_thread_yield();
    }
    // the last report went in while the window took the others, or after: the window took it by now either way
    (void)cli_tests_pane_changed(&(CliTestsPaneCfg){.root = EMBED_NULL});
    TEST_ASSERT_FALSE(cli_tests_pane_changed(&(CliTestsPaneCfg){.root = EMBED_NULL}));
}

// the tests of the limits, each its own name in s_names
static CliTest s_many[TESTS_TESTS + 1u];
static char s_names[TESTS_TESTS + 1u][24];

void test_files_and_tests_past_the_panes_room_are_left_out(void)
{
    for (unsigned int at = 0u; at < (TESTS_FILES + 1u); at += 1u)
    {
        VerbaLinea line = {s_names[at], EMBED_SIZEOF(s_names[0]), 0ULL};
        mmgr_line_put(&line, "f");
        mmgr_line_decimal(&line, at, 0u);
        mmgr_line_put(&line, ".py");
        (void)mmgr_line_finish(&line);
        s_many[at] = (CliTest){s_names[at], s_names[at], EMBED_NULL, "t", 0u};
    }
    tests_read(s_many, TESTS_FILES + 1u);
    TEST_ASSERT_EQUAL_UINT(2u * TESTS_FILES, rows());
    for (unsigned int at = 0u; at < (TESTS_TESTS + 1u); at += 1u)
    {
        VerbaLinea line = {s_names[at], EMBED_SIZEOF(s_names[0]), 0ULL};
        mmgr_line_put(&line, "t");
        mmgr_line_decimal(&line, at, 0u);
        (void)mmgr_line_finish(&line);
        s_many[at] = (CliTest){s_names[at], "one.py", EMBED_NULL, "t", 0u};
    }
    tests_read(s_many, TESTS_TESTS + 1u);
    TEST_ASSERT_EQUAL_UINT(1u + TESTS_TESTS, rows());
}

void test_a_label_or_a_text_past_its_room_is_left_out(void)
{
    // a class whose name with the test's passes a label's room
    static char s_class[PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_class, .val = 'K', .bytes = PATH_MAX_LEN});
    s_class[PATH_MAX_LEN] = '\0';
    // A name that takes the texts' room but 2000 bytes, and a name of 1023 that fits after it with its label: 966 bytes
    // remain. Then a file whose path does not fit, though the read cuts it at a path's room. Then a name of 964 that
    // fits with no room for its label, and a name that does not fit
    static char s_id[TESTS_TEXT - 1999u];
    memor.set(&(MemoriaCfg){.dst = s_id, .val = 'i', .bytes = EMBED_SIZEOF(s_id) - 1u});
    s_id[EMBED_SIZEOF(s_id) - 1u] = '\0';
    static char s_long_file[2048];
    memor.set(&(MemoriaCfg){.dst = s_long_file, .val = 'p', .bytes = EMBED_SIZEOF(s_long_file) - 1u});
    s_long_file[EMBED_SIZEOF(s_long_file) - 1u] = '\0';
    static char s_mid[1024];
    memor.set(&(MemoriaCfg){.dst = s_mid, .val = 'm', .bytes = EMBED_SIZEOF(s_mid) - 1u});
    s_mid[EMBED_SIZEOF(s_mid) - 1u] = '\0';
    static char s_short[965];
    memor.set(&(MemoriaCfg){.dst = s_short, .val = 's', .bytes = EMBED_SIZEOF(s_short) - 1u});
    s_short[EMBED_SIZEOF(s_short) - 1u] = '\0';
    const CliTest limits[6] = {{"x.py::K::t", "x.py", s_class, "t", 0u}, {s_id, "x.py", EMBED_NULL, "t", 0u},
                               {s_mid, "x.py", EMBED_NULL, "u", 0u},     {"y", s_long_file, EMBED_NULL, "t", 0u},
                               {s_short, "x.py", EMBED_NULL, "v", 0u},   {s_mid, "x.py", EMBED_NULL, "w", 0u}};
    tests_read(limits, 6u);
    // the file x.py and its two tests that fit
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    // a covered file whose path does not fit the text left is the last read
    (void)reported("{\"type\":\"coverage\",\"files\":[{\"file\":\"a/long/enough/path.py\",\"ran\":[1]}]}");
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    // a toggle past the rows changes nothing
    cli_tests_pane_toggle(&(CliTestsPaneCfg){.at = 99u});
    TEST_ASSERT_EQUAL_UINT(3u, rows());
}

void test_the_times_a_run_writes_are_read_in_milliseconds(void)
{
    static const CliTest s_one[1] = {{"q", "q.py", EMBED_NULL, "q", 0u}};
    tests_read(s_one, 1u);
    TEST_ASSERT_TRUE(run(0, 0));
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"q\",\"outcome\":\"passed\",\"seconds\":1.2345}}");
    TEST_ASSERT_TRUE(row_at(1u));
    TEST_ASSERT_EQUAL_UINT(1234u, s_row.milliseconds);
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"q\",\"outcome\":\"passed\",\"seconds\":2E-7}}");
    TEST_ASSERT_TRUE(row_at(1u));
    TEST_ASSERT_EQUAL_UINT(0u, s_row.milliseconds);
    // a failure with an empty message, and one whose message opens with its end of line, show none
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"q\",\"outcome\":\"failed\",\"message\":\"\"}}");
    TEST_ASSERT_EQUAL_UINT(2u, rows());
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"q\",\"outcome\":\"failed\",\"message\":\"\\nlater\"}}");
    TEST_ASSERT_EQUAL_UINT(2u, rows());
    // the pane reads an empty report as none
    cli_tests_pane_event(&(EachJsonSizeCfg){.context = EMBED_NULL, .json = "", .size = 0ULL});
    TEST_ASSERT_TRUE(cli_tests_pane_changed(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    run_ended();
}

void test_failures_messages_past_their_room_are_left_out(void)
{
    static const CliTest s_four[4] = {{"m1", "m.py", EMBED_NULL, "a", 0u},
                                      {"m2", "m.py", EMBED_NULL, "b", 0u},
                                      {"m3", "m.py", EMBED_NULL, "c", 0u},
                                      {"m4", "m.py", EMBED_NULL, "d", 0u}};
    tests_read(s_four, 4u);
    TEST_ASSERT_TRUE(run(0, 0));
    static char s_report[TESTS_MESSAGES / 2u + 256u];
    for (unsigned int at = 1u; at <= 3u; at += 1u)
    {
        VerbaLinea line = {s_report, EMBED_SIZEOF(s_report), 0ULL};
        mmgr_line_put(&line, "{\"type\":\"result\",\"outcome\":{\"id\":\"m");
        mmgr_line_decimal(&line, at, 0u);
        mmgr_line_put(&line, "\",\"outcome\":\"failed\",\"message\":\"");
        for (unsigned int each = 0u; each < (TESTS_MESSAGES / 3u); each += 1u)
        {
            mmgr_line_ch(&line, 'w');
        }
        mmgr_line_put(&line, "\"}}");
        (void)mmgr_line_finish(&line);
        (void)reported(s_report);
    }
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"m4\",\"outcome\":\"passed\",\"seconds\":1.5e3}}");
    // the file, its four tests, and the messages of the two that fit
    TEST_ASSERT_EQUAL_UINT(7u, rows());
    // the file's worst outcome stays failed past a test that passed
    TEST_ASSERT_TRUE(row_at(0u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_FAILED, s_row.outcome);
    TEST_ASSERT_EQUAL_UINT(3u, s_row.failed);
    // the pane cuts a message's row at a row's room, and a row past a message's goes on to the next test
    TEST_ASSERT_TRUE(row_at(2u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_MESSAGE, s_row.type);
    TEST_ASSERT_EQUAL_UINT64(CLI_TESTS_ROW_TEXT - 1ULL, s_row.name_length);
    TEST_ASSERT_TRUE(row_at(5u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_TEST, s_row.type);
    TEST_ASSERT_EQUAL_STRING("c", s_row.name);
    // past a failure with no message, the next test; a time written with an exponent reads as none
    TEST_ASSERT_TRUE(row_at(6u));
    TEST_ASSERT_EQUAL_STRING("d", s_row.name);
    TEST_ASSERT_EQUAL_UINT(0u, s_row.milliseconds);
    TEST_ASSERT_FALSE(row_at(7u));
    run_ended();
}

void test_a_message_of_a_test_in_a_later_file_shows_under_that_file(void)
{
    static const CliTest s_two_files[2] = {{"p1", "p1.py", EMBED_NULL, "one", 0u},
                                           {"p2", "p2.py", EMBED_NULL, "two", 0u}};
    tests_read(s_two_files, 2u);
    TEST_ASSERT_TRUE(run(0, 0));
    (void)reported("{\"type\":\"result\",\"outcome\":{\"id\":\"p2\",\"outcome\":\"failed\",\"message\":\"boom\"}}");
    TEST_ASSERT_EQUAL_UINT(5u, rows());
    TEST_ASSERT_TRUE(row_at(4u));
    TEST_ASSERT_EQUAL_UINT(CLI_TESTS_ROW_MESSAGE, s_row.type);
    TEST_ASSERT_EQUAL_STRING("boom", s_row.name);
    run_ended();
}

void test_the_parallel_choice_with_no_home_is_set_and_not_saved(void)
{
    s_homeless = 1;
    cli_tests_pane_parallel_set(&(CliTestsPaneCfg){.on = 0});
    TEST_ASSERT_FALSE(cli_tests_pane_parallel(&(CliTestsPaneCfg){.root = EMBED_NULL}));
    cli_tests_pane_parallel_set(&(CliTestsPaneCfg){.on = 1});
    TEST_ASSERT_TRUE(cli_tests_pane_parallel(&(CliTestsPaneCfg){.root = EMBED_NULL}));
}
