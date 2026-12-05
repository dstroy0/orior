// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_watch.c: the checks of the watch. A batch reports which folders and files changed. On Windows and on Linux, the
// system reports a written file and a new one. A poll of the tree finds what changed since the last poll. An entry that
// the patterns of the watch hide still marks its folder changed as it comes or goes. The watch leaves out the whole
// write of a hidden file
#include "../../../../../../../../src/cu/engine/engine_note.h"
#include "../../../../../../../../ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/editor/watch_internal.h"
#include "ui/cli/src/text/patterns.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const unsigned int s_types[5] = {CLI_CHANGE_ADDED, CLI_CHANGE_MODIFIED, CLI_CHANGE_MODIFIED, CLI_CHANGE_REMOVED,
                                        CLI_CHANGE_ADDED};
static const char *const s_paths[5] = {"src/b.rs", "src/a.rs", "src", "old.txt", ".git/objects/ab/cdef"};

static char s_out[1u << 16u];
static char s_batches[1u << 16u];
static unsigned long long s_batches_at;
static char s_seen[1u << 14u];
static VerbaLinea s_seen_line = {s_seen, sizeof(s_seen), 0ULL};
static char s_root[CLI_PATH_MAX_LEN];
static unsigned long long s_temporary_mark;
static unsigned long long s_lists_in_use;
static int s_watch_run_result;

// the tree `name`, its src/a.rs written, into s_root
static void tree_written(const char *name)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder(name, s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/a.rs", "one");
}

// a change reported, `path type` appended to the others, `|` between them
static void change_recorded(const CliEachPathTypeCfg *args)
{
    mmgr_line_put(&s_seen_line, (s_seen_line.at > 0ULL) ? "|" : "");
    mmgr_line_put(&s_seen_line, args->path);
    mmgr_line_ch(&s_seen_line, ' ');
    mmgr_line_decimal(&s_seen_line, args->type, 1u);
}

// the test fixture: a first poll of the tree, one file changed, one file added, then a second poll. The changes go
// into s_seen with a NUL terminator. The fixture runs once per process: a tree's first reading stays in memory until
// its process ends
static void tree_polled(void)
{
    static int s_polled = 0;
    if (s_polled)
    {
        return;
    }
    s_polled = 1;
    tree_written("watch_poll");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_watch_internal.first_read_state, CliWatchCtx, .root = s_root));
    cli_unity_file(s_root, "src/a.rs", "a longer text");
    cli_unity_file(s_root, "src/b.rs", "three");
    s_seen_line.at = 0ULL;
    EMBED_CALL(cli_watch_internal.read_again, CliWatchCtx, .root = s_root, .emit = change_recorded, .context = NULL);
    (void)mmgr_line_finish(&s_seen_line);
}

// the seen changes contain `path` with `type`
static void assert_seen(const char *path, unsigned int type)
{
    char required[CLI_PATH_MAX_LEN];
    VerbaLinea line = {required, sizeof(required), 0ULL};
    mmgr_line_put(&line, path);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, type, 1u);
    (void)mmgr_line_finish(&line);
    CLI_TEST_ASSERT_CONTAINS(required, s_seen);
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

// how many batches a watch started passed to its take
static unsigned int s_live_batches;

static void live_batch_recorded(const CliWatchBatchCfg *args)
{
    (void)args;
    count_added(&s_live_batches);
}

void test_a_watch_started_passes_a_change_and_passes_none_once_stopped(void)
{
    tree_written("watch_live");
    count_set(&s_live_batches, 0u);
    cli_watch_start(&(CliWatchCfg){.root = s_root, .take = live_batch_recorded, .context = NULL});
    cli_unity_file(s_root, "src/c.rs", "four");
    // a system that reports nothing reads the tree every two seconds, and a cold runner spawns git slowly: the wait
    // spans several readings
    const unsigned long long began = cli_clock_milliseconds();
    const unsigned long long until = began + 15000ULL;
    while ((count_read(&s_live_batches) == 0u) && (cli_clock_milliseconds() < until))
    {
        CliWake pause = CLI_WAKE_INIT;
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 20ULL);
    }
    const unsigned long long waited = cli_clock_milliseconds() - began;
    cli_watch_stop();
    if (count_read(&s_live_batches) == 0u)
    {
        // a run with no batch reports the wait and what a reading of the tree finds now, which names the part that gave
        // none
        s_seen_line.at = 0ULL;
        EMBED_CALL(cli_watch_internal.read_again, CliWatchCtx, .root = s_root, .emit = change_recorded,
                   .context = NULL);
        (void)mmgr_line_finish(&s_seen_line);
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  diag watch_live: no batch in ");
            mmgr_line_decimal(&engine_note.line, waited, 1u);
            mmgr_line_put(&engine_note.line, " ms; a reading now reports '");
            mmgr_line_put(&engine_note.line, s_seen);
            mmgr_line_put(&engine_note.line, "'");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    TEST_ASSERT_NOT_EQUAL(0u, count_read(&s_live_batches));
    const unsigned int before = count_read(&s_live_batches);
    cli_unity_file(s_root, "src/d.rs", "five");
    CliWake rest = CLI_WAKE_INIT;
    (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &rest, .milliseconds_u64 = 500ULL);
    TEST_ASSERT_EQUAL_UINT(before, count_read(&s_live_batches));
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

static char s_folders[1024];
static unsigned int s_folders_count;
static unsigned int s_files_count;

// a batch's folders recorded, `|` between them, and its folders and files counted
static void batch_recorded(const CliWatchBatchCfg *args)
{
    VerbaLinea line = {s_folders, sizeof(s_folders), 0ULL};
    for (unsigned int at = 0u; at < args->folders->count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        char folder[CLI_PATH_MAX_LEN];
        mmgr_line_put(&line, EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = args->folders, .index = at,
                                        .path_out = folder));
    }
    (void)mmgr_line_finish(&line);
    s_folders_count = args->folders->count;
    s_files_count = args->files->count;
}

// gather the `count` changes in `paths`, with their types in `types`, into one batch, the ignore patterns set to hide
// `hidden`. Return 1 where a change remains in the batch
static int hidden_gathered(const char *hidden, const char *const *paths, const unsigned int *types, unsigned int count)
{
    const char *const lines[1] = {hidden};
    tree_written("watch_hidden");
    (void)EMBED_CALL(cli_patterns_lines_count.set, CliPatternsLinesCountCfg, .lines = lines, .count = 1u,
                     .part = CLI_PART_WATCHING);
    s_folders[0] = '\0';
    s_folders_count = 0u;
    s_files_count = 0u;
    const int any = EMBED_CALL(cli_watch_paths_internal.gathered_get, CliWatchPathsCtx, .root = s_root, .paths = paths,
                               .types = types, .count = count, .take = batch_recorded, .context = NULL);
    (void)EMBED_CALL(cli_patterns_lines_count.set, CliPatternsLinesCountCfg, .lines = lines, .count = 0u,
                     .part = CLI_PART_WATCHING);
    return any;
}

void test_a_hidden_folder_removed_marks_the_folder_it_was_in_changed(void)
{
    static const char *const s_gone[1] = {"deps"};
    static const unsigned int s_gone_types[1] = {CLI_CHANGE_REMOVED};
    TEST_ASSERT_TRUE(hidden_gathered("deps", s_gone, s_gone_types, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, s_folders_count);
    TEST_ASSERT_EQUAL_STRING("", s_folders);
    TEST_ASSERT_EQUAL_UINT(0u, s_files_count);
}

void test_a_hidden_file_written_is_left_out_whole(void)
{
    static const char *const s_written[1] = {"deps/x.txt"};
    static const unsigned int s_written_types[1] = {CLI_CHANGE_MODIFIED};
    TEST_ASSERT_FALSE(hidden_gathered("deps/x.txt", s_written, s_written_types, 1u));
}

void test_a_poll_finds_a_written_file(void)
{
    tree_polled();
    assert_seen("src/a.rs", CLI_CHANGE_MODIFIED);
}

void test_a_poll_finds_a_new_file(void)
{
    tree_polled();
    assert_seen("src/b.rs", CLI_CHANGE_ADDED);
}
