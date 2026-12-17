// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_test_reports.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/test_reports.c
//
// Its cases come from the first suite test_test_runs.
//
// test_test_runs.c: the checks of the test runs. A run spreads by whole files, the largest first. The run reads verbose
// reports. A report records the message and line of each failure. A run reports each result, its failures and its
// coverage. The run reads the failures of unittest
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/tests/test_runs_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_xml[] =
    "<testsuites><testsuite><testcase classname=\"tests.test_a\" name=\"test_one\" file=\"tests/test_a.py\" "
    "line=\"3\" time=\"0.002\"><failure message=\"assert 1 == 2\">tests/test_a.py:5: in test_one\n    helper()\n"
    "tests/test_a.py:9: in helper\n    assert 1 == 2\nE   assert 1 == 2</failure></testcase><testcase "
    "classname=\"tests.test_a.TestX\" name=\"test_two\" file=\"tests/test_a.py\" line=\"12\" time=\"0.1\" />"
    "<testcase classname=\"tests.test_a.TestX\" name=\"test_skip\" file=\"tests/test_a.py\" line=\"14\" "
    "time=\"0\"><skipped type=\"pytest.skip\" message=\"not here\">skip</skipped></testcase></testsuite>"
    "</testsuites>";

static CliTestRun s_run;

static CliWake s_wake = CLI_WAKE_INIT;

static char s_events[1u << 20u];

static unsigned long long s_events_at;

static char s_seen[1u << 20u];

static const CliJson *s_json;

// The lines that a run reports go in, and the check copies them out, one job at a time on a ring of their own. The
// readers of the run's processes report from threads of their own
static CliJobRing s_events_jobs = CLI_JOB_RING_INIT(s_events_jobs);

// the job that records a line that the run reports
static void event_recorded_job(void *context)
{
    // Explicit cast reads the context as the line that the job records
    const CliEachJsonSizeCfg *const args = (const CliEachJsonSizeCfg *)context;
    if (s_events_at + args->size + 1ULL < sizeof(s_events))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_events + s_events_at, .src = args->json, .bytes = args->size});
        s_events[s_events_at + args->size] = '\n';
        s_events_at += args->size + 1ULL;
    }
}

// what a run reports recorded, a line each
static void event_recorded(const CliEachJsonSizeCfg *args)
{
    // Explicit cast passes the line as the job's context, which the job reads and does not change
    cli_job_ring_run(&s_events_jobs, event_recorded_job, (void *)args);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// the job that clears the lines reported
static void events_cleared_job(void *context)
{
    (void)context;
    s_events_at = 0ULL;
}

// the job that copies the lines reported so far into what the check reads, their size into `context`
static void events_seen_job(void *context)
{
    // Explicit cast reads the context as the size that the job writes
    unsigned long long *const size = (unsigned long long *)context;
    *size = s_events_at;
    memor.cpy(&(MemoriaCfg){.dst = s_seen, .src = s_events, .bytes = s_events_at});
}

// the first line reported of `type` after the `from`th line, and of the result `id` where it is not NULL. The result is
// its node in the shared tree, CLI_JSON_NONE where none is. The count of lines goes into `lines`
static unsigned int line_found(const char *type, const char *id, unsigned int from, unsigned int *lines)
{
    unsigned long long size = 0ULL;
    cli_job_ring_run(&s_events_jobs, events_seen_job, &size);
    unsigned int index = 0u;
    unsigned int found = CLI_JSON_NONE;
    for (unsigned long long at = 0ULL; at < size; index += 1u)
    {
        const char *const end = memor.chr(&(MemoriaCfg){.src = s_seen + at, .val = '\n', .bytes = size - at});
        // a line ends inside the copy, past its start
        const unsigned long long length = (unsigned long long)(end - (s_seen + at));
        if ((found == CLI_JSON_NONE) && (index >= from))
        {
            unsigned int one = CLI_JSON_NONE;
            const CliJson *const read = cli_unity_parsed(s_seen + at, length, &one);
            const unsigned int outcome = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                    .json_read = read, .object = one, .name = "outcome");
            const int type_matches = cellul.eq(
                &(CatenaFinitaCfg){.src = cli_unity_member_text(one, "type"), .other = type, .cap = CLI_POOL_BYTES});
            const int id_matches =
                (id == NULL) || cellul.eq(&(CatenaFinitaCfg){
                                    .src = cli_unity_member_text(outcome, "id"), .other = id, .cap = CLI_POOL_BYTES});
            if (type_matches && id_matches)
            {
                s_json = read;
                found = one;
            }
        }
        at += length + 1ULL;
    }
    *lines = index;
    return found;
}

// a whole number member of a node of the shared tree, -1 where it is none
static long long integer_member(unsigned int node, const char *name)
{
    const unsigned int number = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                           .object = node, .name = name);
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json, .node = number,
                    .type = CFG_JSON_NUMBER))
    {
        return -1LL;
    }
    long long value = 0LL;
    for (unsigned long long at = 0ULL; at < s_json->node[number].length; at += 1ULL)
    {
        // a digit's value is below 10
        value = value * 10LL + (long long)(s_json->text[s_json->node[number].text + at] - '0');
    }
    return value;
}

// a worker of the run set up to report into the recorded events, empty
static void report_ready(void)
{
    s_run.sink = (CliJsonSink){event_recorded, NULL};
    memor.cpy(&(MemoriaCfg){.dst = s_run.root, .src = "D:/t", .bytes = 5ULL});
    s_run.workers[0].run = &s_run;
    cli_job_ring_run(&s_events_jobs, events_cleared_job, NULL);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_failure_has_its_message_and_the_line_it_failed_at(void)
{
    unsigned int lines = 0u;
    report_ready();
    EMBED_CALL(cli_test_runs_worker_internal.test_report_emit, CliTestRunsWorkerCtx, .worker = &s_run.workers[0],
               .xml = s_xml, .size = sizeof(s_xml) - 1u);
    const unsigned int one = line_found("result", "tests/test_a.py::test_one", 0u, &lines);
    const unsigned int outcome = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                            .object = one, .name = "outcome");
    TEST_ASSERT_EQUAL_UINT(3u, lines);
    TEST_ASSERT_EQUAL_STRING("assert 1 == 2", cli_unity_member_text(outcome, "message"));
    TEST_ASSERT_EQUAL_INT64(8LL, integer_member(outcome, "line"));
}

void test_a_test_that_passed_has_its_time(void)
{
    char seconds[32];
    unsigned int lines = 0u;
    report_ready();
    EMBED_CALL(cli_test_runs_worker_internal.test_report_emit, CliTestRunsWorkerCtx, .worker = &s_run.workers[0],
               .xml = s_xml, .size = sizeof(s_xml) - 1u);
    const unsigned int one = line_found("result", "tests/test_a.py::TestX::test_two", 0u, &lines);
    const unsigned int outcome = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                            .object = one, .name = "outcome");
    VerbaLinea line = {seconds, sizeof(seconds), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = s_json,
               .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                  .object = outcome, .name = "seconds"),
               .out = &line, .indent = 0u, .sorted = 0);
    TEST_ASSERT_EQUAL_STRING("passed", cli_unity_member_text(outcome, "outcome"));
    CLI_TEST_ASSERT_TEXT("0.1", seconds, line.at);
}

void test_a_test_skipped_has_its_line(void)
{
    unsigned int lines = 0u;
    report_ready();
    EMBED_CALL(cli_test_runs_worker_internal.test_report_emit, CliTestRunsWorkerCtx, .worker = &s_run.workers[0],
               .xml = s_xml, .size = sizeof(s_xml) - 1u);
    const unsigned int one = line_found("result", "tests/test_a.py::TestX::test_skip", 0u, &lines);
    const unsigned int outcome = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                            .object = one, .name = "outcome");
    TEST_ASSERT_EQUAL_STRING("skipped", cli_unity_member_text(outcome, "outcome"));
    TEST_ASSERT_EQUAL_INT64(14LL, integer_member(outcome, "line"));
}

void test_a_reports_tags_and_texts_are_in_cells_sized_to_it_and_released(void)
{
    report_ready();
    EMBED_CALL(cli_test_runs_worker_internal.test_report_emit, CliTestRunsWorkerCtx, .worker = &s_run.workers[0],
               .xml = s_xml, .size = sizeof(s_xml) - 1u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_test_report_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_test_report_owner));
    TEST_ASSERT_LESS_THAN_UINT64(sizeof(s_xml) * 4u, mmgr_owner_high_water(g_cli_test_report_owner));
}
