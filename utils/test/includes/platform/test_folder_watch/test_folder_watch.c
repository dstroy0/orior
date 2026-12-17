// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_folder_watch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/folder_watch.c
//
// Its cases come from the first suite test_watch.
//
// test_watch.c: the checks of the watch. A batch reports which folders and files changed. On Windows and on Linux, the
// system reports a written file and a new one. A poll of the tree finds what changed since the last poll. An entry that
// the patterns of the watch hide still marks its folder changed as it comes or goes. The watch leaves out the whole
// write of a hidden file
#include "includes/error_frame/error_note.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/editor/watch_internal.h"
#include "ui/cli/src/text/patterns.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[CLI_PATH_MAX_LEN];

// the tree `name`, its src/a.rs written, into s_root
static void tree_written(const char *name)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder(name, s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/a.rs", "one");
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the ring of the jobs that read and write the counts that the threads of the watches add to
static CliJobRing s_counts_jobs = CLI_JOB_RING_INIT(s_counts_jobs);

// One job on a count: the count, and the value to set or the value as the job ends
typedef struct
{
    unsigned int *count;
    unsigned int value;
} WatchJobCount;

// the job that adds 1 to the count
static void count_added_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    const WatchJobCount *const call = (const WatchJobCount *)context;
    *call->count += 1u;
}

// the job that reads the count
static void count_read_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    WatchJobCount *const call = (WatchJobCount *)context;
    call->value = *call->count;
}

// the job that sets the count to the value
static void count_set_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    const WatchJobCount *const call = (const WatchJobCount *)context;
    *call->count = call->value;
}

// 1 added to `count`
static void count_added(unsigned int *count)
{
    WatchJobCount call = {count, 0u};
    cli_job_ring_run(&s_counts_jobs, count_added_job, &call);
}

// the value of `count`
static unsigned int count_read(unsigned int *count)
{
    WatchJobCount call = {count, 0u};
    cli_job_ring_run(&s_counts_jobs, count_read_job, &call);
    return call.value;
}

// `count` set to `value`
static void count_set(unsigned int *count, unsigned int value)
{
    WatchJobCount call = {count, value};
    cli_job_ring_run(&s_counts_jobs, count_set_job, &call);
}

static unsigned int s_folder_calls;

static void folder_changed(void)
{
    count_added(&s_folder_calls);
}

// the calls of the folder watch counted while `milliseconds` pass or until `calls` came
static void folder_calls_waited(unsigned int calls, unsigned long long milliseconds)
{
    const unsigned long long until = cli_clock_milliseconds() + milliseconds;
    while ((count_read(&s_folder_calls) < calls) && (cli_clock_milliseconds() < until))
    {
        CliWake pause = CLI_WAKE_INIT;
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 20ULL);
    }
}

void test_a_folder_held_open_calls_on_a_change_under_it_and_calls_none_once_stopped(void)
{
    tree_written("watch_folder");
    cli_unity_file(s_root, "src/plugin.json", "{}");
    count_set(&s_folder_calls, 0u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_folder_watch_internal.start, CliFolderWatchCtx, .folder = s_root, .changed = folder_changed));
    cli_unity_file(s_root, "src/plugin.json", "{\"id\": \"one\"}");
    // a system with no change notice reads the folder every two seconds: the wait spans several readings
    folder_calls_waited(1u, 10000ULL);
    TEST_ASSERT_NOT_EQUAL(0u, count_read(&s_folder_calls));
    cli_folder_watch_stop();
    const unsigned int before = count_read(&s_folder_calls);
    cli_unity_file(s_root, "src/other.json", "{}");
    folder_calls_waited(before + 1u, 500ULL);
    TEST_ASSERT_EQUAL_UINT(before, count_read(&s_folder_calls));
}

void test_a_burst_of_writes_under_a_folder_held_open_calls_once(void)
{
    tree_written("watch_burst");
    count_set(&s_folder_calls, 0u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_folder_watch_internal.start, CliFolderWatchCtx, .folder = s_root, .changed = folder_changed));
    cli_unity_file(s_root, "src/plugin.json", "{}");
    cli_unity_file(s_root, "src/sample.txt", "a");
    cli_unity_file(s_root, "src/other.json", "{}");
    folder_calls_waited(1u, 10000ULL);
    folder_calls_waited(2u, 1000ULL);
    cli_folder_watch_stop();
    TEST_ASSERT_EQUAL_UINT(1u, count_read(&s_folder_calls));
}
