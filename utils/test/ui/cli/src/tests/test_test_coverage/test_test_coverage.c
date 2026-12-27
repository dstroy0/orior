// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_test_coverage.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/test_runs.c
//
// A run of the case holds its processes. The reading of a process's coverage file is a stand-in, which gives the text
// that a case names for the process. So are the pool's temporary cells, which refuse the one that a case names. The
// run's sink records what the call reports
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the coverage text of each process, by the digit that its file's name holds, EMBED_NULL for none. Also the texts let
// go
static const char *s_texts[4];
static unsigned long long s_sizes[4];
static unsigned int s_let_go;

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
typedef struct CliTestRunsPathCtx CliTestRunsPathCtx;
static const char *(cli_test_file_read)(const CliTestRunsPathCtx *args);
typedef struct CliTestRunsTextWorkerCtx CliTestRunsTextWorkerCtx;
static void(cli_test_file_let_go)(const CliTestRunsTextWorkerCtx *args);

#define g_platform_guard s_test_guard
#define cli_test_file_read(args_) cli_test_file_read_source(args_)
#define cli_test_file_let_go(args_) cli_test_file_let_go_source(args_)
#include "ui/cli/src/tests/test_runs.c"
#undef cli_test_file_read
#undef cli_test_file_let_go
#undef g_platform_guard

static const char *cli_test_file_read(const CliTestRunsPathCtx *args)
{
    const unsigned int index = (unsigned int)(args->path[0] - '0');
    *args->size_pointer = (s_texts[index] == EMBED_NULL) ? 0ULL : s_sizes[index];
    return s_texts[index];
}

static void cli_test_file_let_go(const CliTestRunsTextWorkerCtx *args)
{
    (void)args;
    s_let_go += 1u;
}

// ---- the run ----

static CliTestRun s_run;
// what the sink got last, and how many times
static char s_emitted[8192];
static unsigned int s_emits;

static void emit_recorded(const EachJsonSizeCfg *args)
{
    TEST_ASSERT_TRUE(args->size < EMBED_SIZEOF(s_emitted));
    memor.cpy(&(MemoriaCfg){.dst = s_emitted, .src = args->json, .bytes = args->size});
    s_emitted[args->size] = '\0';
    s_emits += 1u;
}

// a process of the run whose coverage file gives `text`, EMBED_NULL for no file. `cargo` marks it cargo's
static void worker_add(const char *text, int cargo)
{
    const unsigned int index = s_run.worker_count;
    s_texts[index] = text;
    s_sizes[index] = (text == EMBED_NULL) ? 0ULL : CLI_UNITY_LENGTH(text);
    s_run.workers[index].cargo = cargo;
    s_run.workers[index].covered[0] = (char)('0' + index);
    s_run.workers[index].covered[1] = '\0';
    s_run.worker_count += 1u;
}

static void emitted(void)
{
    EMBED_CALL(cli_test_coverage_emit, CliTestRunsRunTextCtx, .run = &s_run);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_let_go = 0u;
    s_emits = 0u;
    s_emitted[0] = '\0';
    s_run.number = 7ULL;
    s_run.sink = (CliJsonSink){emit_recorded, EMBED_NULL};
    s_run.worker_count = 0u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_texts[at] = EMBED_NULL;
        s_sizes[at] = 0ULL;
    }
}

void tearDown(void)
{
}

// ---- the cases ----

void test_a_files_lines_that_ran_and_that_it_missed_are_reported(void)
{
    worker_add("{\"a.py\": {\"ran\": [1, 2], \"could\": [1, 2, 3]}}", 0);
    emitted();
    TEST_ASSERT_EQUAL_UINT(1u, s_emits);
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0,1],"
                             "\"missed\":[2]}]}",
                             s_emitted);
    TEST_ASSERT_EQUAL_UINT(2u, s_let_go);
    TEST_ASSERT_NULL(s_cover);
}

void test_the_processes_of_a_run_put_one_files_lines_together(void)
{
    worker_add("{\"a.py\": {\"ran\": [2], \"could\": [1, 2, 3]}}", 0);
    worker_add("{\"a.py\": {\"ran\": [2, 3], \"could\": [1, 2, 3]}}", 0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[1,2],"
                             "\"missed\":[0]}]}",
                             s_emitted);
}

void test_a_line_that_ran_where_the_file_could_not_run_it_is_left_out(void)
{
    worker_add("{\"a.py\": {\"ran\": [5, 1], \"could\": [1, 2]}}", 0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0],"
                             "\"missed\":[1]}]}",
                             s_emitted);
}

void test_a_file_with_no_lines_it_could_run_reports_each_that_ran(void)
{
    worker_add("{\"b.py\": {\"ran\": [3, 1, 3]}}", 0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"b.py\",\"ran\":[0,2],"
                             "\"missed\":[]}]}",
                             s_emitted);
}

void test_the_files_go_in_the_order_of_their_names(void)
{
    worker_add("{\"z.py\": {\"ran\": [4, 2], \"could\": [2, 4, 6]}, \"m.py\": {\"could\": [1]}, "
               "\"a.py\": {\"ran\": [1], \"could\": [1, 3]}}",
               0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0],"
                             "\"missed\":[2]},{\"file\":\"m.py\",\"ran\":[],\"missed\":[0]},{\"file\":\"z.py\","
                             "\"ran\":[1,3],\"missed\":[5]}]}",
                             s_emitted);
}

void test_the_other_members_of_a_file_and_of_the_report_are_passed_over(void)
{
    worker_add("{\"a.py\": {\"name\": \"x\", \"ran\": [1], \"extra\": {\"k\": [1, {\"q\": \"r\"}, []], \"m\": true, "
               "\"e\": {}}, \"could\": [1, 2]}, \"meta\": [1, 2], \"n\": 5, \"s\": \"text\"}",
               0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0],"
                             "\"missed\":[1]},{\"file\":\"meta\",\"ran\":[],\"missed\":[]},{\"file\":\"n\","
                             "\"ran\":[],\"missed\":[]},{\"file\":\"s\",\"ran\":[],\"missed\":[]}]}",
                             s_emitted);
}

void test_a_list_marks_its_whole_numbers_and_passes_over_the_rest(void)
{
    worker_add("{\"a.py\": {\"ran\": [1.5, -2, \"3\", 0, 12345678901234567890, 4, null, [7], {\"x\": 8}, 1e3], "
               "\"could\": \"none\"}, \"b.py\": {\"ran\": 9, \"could\": [2]}}",
               0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0,3],"
                             "\"missed\":[]},{\"file\":\"b.py\",\"ran\":[],\"missed\":[1]}]}",
                             s_emitted);
}

void test_a_names_escapes_are_read_and_its_backslashes_turn_to_slashes(void)
{
    worker_add("{\"pkg\\\\a.py\": {\"ran\": [1]}, \"q\\\"b.py\": {\"ran\": [2]}, \"\\u0063.py\": {\"ran\": [3]}}", 0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"c.py\",\"ran\":[2],"
                             "\"missed\":[]},{\"file\":\"pkg/a.py\",\"ran\":[0],\"missed\":[]},{\"file\":"
                             "\"q\\\"b.py\",\"ran\":[1],\"missed\":[]}]}",
                             s_emitted);
}

void test_spaces_anywhere_between_the_parts_are_passed_over(void)
{
    worker_add(" \t\r\n{ \"a.py\" : { \"ran\" : [ 1 , 2 ] , \"could\" : [ 1 , 3 ] , \"o\" : { \"k\" : [ 1 , 2 ] } "
               "} , \"b.py\" : [ ] }\n",
               0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"a.py\",\"ran\":[0],"
                             "\"missed\":[2]},{\"file\":\"b.py\",\"ran\":[],\"missed\":[]}]}",
                             s_emitted);
}

void test_a_name_too_long_to_read_is_recorded_as_none(void)
{
    static char s_long[PATH_MAX_LEN + 128u];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, "{\"");
    for (unsigned int at = 0u; at < PATH_MAX_LEN + 8u; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    mmgr_line_put(&line, "\": {\"ran\": [1]}, \"a.py\": {\"ranranranranranran\": [1], \"ran\": [2]}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    worker_add(s_long, 0);
    emitted();
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"coverage\",\"run\":7,\"files\":[{\"file\":\"\",\"ran\":[0],"
                             "\"missed\":[]},{\"file\":\"a.py\",\"ran\":[1],\"missed\":[]}]}",
                             s_emitted);
}

void test_a_cargo_process_or_one_with_no_file_reports_nothing(void)
{
    worker_add("{\"a.py\": {\"ran\": [1]}}", 1);
    worker_add(EMBED_NULL, 0);
    emitted();
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    TEST_ASSERT_EQUAL_UINT(4u, s_let_go);
    TEST_ASSERT_EQUAL_UINT(1u, s_taken);
}

void test_a_file_that_is_no_json_object_reports_nothing(void)
{
    worker_add("{\"a.py\": ", 0);
    worker_add("[1, 2]", 0);
    worker_add("", 0);
    worker_add("{}", 0);
    emitted();
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
}

void test_no_cell_for_the_coverage_reports_nothing(void)
{
    worker_add("{\"a.py\": {\"ran\": [1]}}", 0);
    s_refused = 1u;
    emitted();
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    TEST_ASSERT_NULL(s_cover);
    TEST_ASSERT_EQUAL_UINT(1u, s_let_go);
}

void test_no_cell_for_the_report_reports_nothing(void)
{
    worker_add("{\"a.py\": {\"ran\": [1]}}", 0);
    s_refused = 2u;
    emitted();
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    TEST_ASSERT_NULL(s_cover);
}
