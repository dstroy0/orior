// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runner_lines.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/runner_run.c
//
// The reads of a step's two pipes are stand-ins, which give the pieces that a case names. So are the run's store of
// lines and the time since it began. The thread of the errors' stream waits until the call that carries the streams
// waits on it, and then runs. The pool's temporary cells refuse the one that a case names. The run's sink records each
// line it gets
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/command_line/command_line_base_calls.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif

// ---- the stand-ins ----

// A piece a pipe gives: its bytes, and how many times in a row it gives them
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int times;
} Piece;

// the pieces of the output's pipe, 1, and the errors' pipe, 2, each list ended by one of no bytes
static const Piece *s_pieces[3];
static unsigned int s_piece_at[3];
static unsigned int s_piece_times[3];

static unsigned long long spawn_read_given(const CapacityPipeHandleCtx *args)
{
    const unsigned int pipe = (unsigned int)args->pipe_handle;
    const Piece *const piece = &s_pieces[pipe][s_piece_at[pipe]];
    if (piece->size == 0ULL)
    {
        return 0ULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = piece->text, .bytes = (embed_word)piece->size});
    s_piece_times[pipe] += 1u;
    if (s_piece_times[pipe] >= piece->times)
    {
        s_piece_times[pipe] = 0u;
        s_piece_at[pipe] += 1u;
    }
    return piece->size;
}

// whether the errors' thread starts, and the thread that waits to run
static int s_thread_starts;
static Thread *s_waiting;

static int thread_start_given(const ThreadCtx *args)
{
    s_waiting = s_thread_starts ? args->thread : EMBED_NULL;
    return s_thread_starts;
}

static unsigned int wake_read_given(const WakeCtx *args)
{
    return wake_internal.wake_read(args);
}

static void wake_all_given(const WakeCtx *args)
{
    wake_internal.wake_all(args);
}

// the call that carries the streams waits on the errors' thread, which then runs
static void wake_wait_seen_given(const WakeCtx *args)
{
    (void)args;
    Thread *const thread = s_waiting;
    TEST_ASSERT_NOT_NULL(thread);
    s_waiting = EMBED_NULL;
    thread->run(thread->context);
}

// the lines that the run's store holds
static const char *s_stored[8];
static unsigned int s_stored_count;
static unsigned int s_appended;

static void lines_append_given(const RunnerLinesCfg *args)
{
    (void)args;
    s_appended += 1u;
}

static unsigned int lines_count_given(const RunnerLinesIndexCfg *args)
{
    (void)args;
    return s_stored_count;
}

static unsigned long long lines_longest_given(const RunnerLinesIndexCfg *args)
{
    (void)args;
    unsigned long long longest = 0ULL;
    for (unsigned int at = 0u; at < s_stored_count; at += 1u)
    {
        const unsigned long long length = CLI_UNITY_LENGTH(s_stored[at]);
        longest = (length > longest) ? length : longest;
    }
    return longest;
}

static unsigned long long lines_read_given(const RunnerLinesIndexCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = s_stored[args->index], .cap = args->capacity});
    return CLI_UNITY_LENGTH(args->out);
}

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

static const CapacityPipeHandleNs s_test_pipes = {.spawn_read = spawn_read_given};
static const ThreadNs s_test_threads = {.thread_start = thread_start_given};
static const WakeNs s_test_wake = {
    .wake_all = wake_all_given, .wake_read = wake_read_given, .wake_wait_seen = wake_wait_seen_given};
static const RunnerLinesNs s_test_lines = {.lines_append = lines_append_given};
static const RunnerLinesIndexNs s_test_index = {
    .lines_count = lines_count_given, .lines_longest = lines_longest_given, .lines_read = lines_read_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
typedef struct CliRunnerCtx CliRunnerCtx;
static double(cli_run_since)(const CliRunnerCtx *args);

#define capacity_pipe_handle_internal s_test_pipes
#define thread_internal s_test_threads
#define wake_internal s_test_wake
#define runner_lines s_test_lines
#define runner_lines_index s_test_index
#define g_platform_guard s_test_guard
#define cli_run_since(args_) cli_run_since_source(args_)
#include "ui/cli/src/runs/runner_run.c"
#undef cli_run_since
#undef capacity_pipe_handle_internal
#undef thread_internal
#undef wake_internal
#undef runner_lines
#undef runner_lines_index
#undef g_platform_guard

static double cli_run_since(const CliRunnerCtx *args)
{
    (void)args;
    return 7.5;
}

// ---- the run ----

static CliRun s_run;
static PlatformProgram s_spawned;
// each line the sink got, `stream:text` after a `|`, and how many
static char s_events[1u << 12u];
static unsigned int s_event_count;
static unsigned long long s_longest_event;

static void event_recorded(const EachEventCfg *args)
{
    TEST_ASSERT_EQUAL_UINT(RUN_EVENT_LINE, args->event->type);
    TEST_ASSERT_TRUE(args->event->ms == 7.5);
    s_event_count += 1u;
    const unsigned long long length = CLI_UNITY_LENGTH(args->event->text);
    s_longest_event = (length > s_longest_event) ? length : s_longest_event;
    if (length > 256u)
    {
        return;
    }
    VerbaLinea line = {s_events, EMBED_SIZEOF(s_events), CLI_UNITY_LENGTH(s_events)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, args->event->stream);
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, args->event->text);
    (void)mmgr_line_finish(&line);
}

static void relayed(const Piece *out, const Piece *err)
{
    s_pieces[1] = out;
    s_pieces[2] = err;
    EMBED_CALL(cli_run_output_relay, CliRunnerRunSpawnedCtx, .run = &s_run, .spawned = &s_spawned);
}

static const Piece s_none[1] = {{"", 0ULL, 1u}};

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_piece_at[at] = 0u;
        s_piece_times[at] = 0u;
    }
    s_thread_starts = 1;
    s_waiting = EMBED_NULL;
    s_stored_count = 0u;
    s_appended = 0u;
    s_run.run = 3ULL;
    s_run.sink = (RunSink){event_recorded, EMBED_NULL};
    s_run.has_first = 0;
    s_run.first = 0.0;
    s_spawned.out = 1ULL;
    s_spawned.err = 2ULL;
    s_events[0] = '\0';
    s_event_count = 0u;
    s_longest_event = 0ULL;
}

void tearDown(void)
{
}

// ---- cli_run_line ----

void test_a_line_is_stored_and_reported_and_the_first_marks_its_time(void)
{
    EMBED_CALL(cli_run_line, CliRunnerRunStreamCtx, .run = &s_run, .stream = "stdout", .text = "one");
    s_run.first = 1.0;
    EMBED_CALL(cli_run_line, CliRunnerRunStreamCtx, .run = &s_run, .stream = "stderr", .text = "two");
    TEST_ASSERT_EQUAL_STRING("|stdout:one|stderr:two", s_events);
    TEST_ASSERT_EQUAL_UINT(2u, s_appended);
    TEST_ASSERT_TRUE(s_run.has_first);
    TEST_ASSERT_TRUE(s_run.first == 1.0);
}

// ---- cli_run_output_relay ----

void test_each_streams_lines_go_whole_as_they_end(void)
{
    static const Piece s_out[4] = {{"a\nb", 3ULL, 1u}, {"c\r\n\nd", 5ULL, 1u}, {"e", 1ULL, 1u}, {"", 0ULL, 1u}};
    static const Piece s_err[2] = {{"oops\n", 5ULL, 1u}, {"", 0ULL, 1u}};
    relayed(s_out, s_err);
    TEST_ASSERT_EQUAL_STRING("|stdout:a|stdout:bc|stdout:|stdout:de|stderr:oops", s_events);
    TEST_ASSERT_NULL(s_waiting);
}

void test_the_errors_go_before_the_output_where_their_thread_does_not_start(void)
{
    static const Piece s_out[2] = {{"out\n", 4ULL, 1u}, {"", 0ULL, 1u}};
    static const Piece s_err[2] = {{"err\n", 4ULL, 1u}, {"", 0ULL, 1u}};
    s_thread_starts = 0;
    relayed(s_out, s_err);
    TEST_ASSERT_EQUAL_STRING("|stderr:err|stdout:out", s_events);
}

void test_a_line_with_no_end_goes_in_pieces_of_its_max(void)
{
    static char s_x[4096];
    memor.set(&(MemoriaCfg){.dst = s_x, .val = 'x', .bytes = EMBED_SIZEOF(s_x)});
    // 65 pieces of 4096 bytes, 64 to the max of a line and one after it
    static const Piece s_out[2] = {{s_x, EMBED_SIZEOF(s_x), 65u}, {"", 0ULL, 1u}};
    relayed(s_out, s_none);
    TEST_ASSERT_EQUAL_UINT(2u, s_event_count);
    TEST_ASSERT_EQUAL_UINT64(CLI_TRANSFERRED_LINE, s_longest_event);
}

void test_a_stream_with_no_cell_goes_as_it_comes(void)
{
    static const Piece s_out[3] = {{"ab\nc", 4ULL, 1u}, {"d\n", 2ULL, 1u}, {"", 0ULL, 1u}};
    s_refused = 1u;
    s_thread_starts = 0;
    relayed(s_out, s_none);
    TEST_ASSERT_EQUAL_STRING("|stdout:ab|stdout:c|stdout:d", s_events);
}

void test_a_line_with_no_cell_to_print_in_is_lost(void)
{
    static const Piece s_out[2] = {{"a\nb\n", 4ULL, 1u}, {"", 0ULL, 1u}};
    s_refused = 3u;
    s_thread_starts = 0;
    relayed(s_out, s_none);
    TEST_ASSERT_EQUAL_STRING("|stdout:b", s_events);
}

void test_a_byte_that_starts_no_character_becomes_the_replacement(void)
{
    // whole characters of each length, at the edges of the shortest forms, then bytes that start none
    static const char s_bytes[] = "\x41\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\xe0\xa0\x80\xed\x9f\xbf\xf4\x8f\xbf\xbf"
                                  "|\x80|\xc0\x80|\xf5|\xc3\x41|\xe0\x80\x80|\xed\xa0\x80|\xf0\x80\x80\x80|"
                                  "\xf4\x90\x80\x80|\xe2\x82\n";
    const Piece out[2] = {{s_bytes, EMBED_SIZEOF(s_bytes) - 1u, 1u}, {"", 0ULL, 1u}};
    relayed(out, s_none);
    TEST_ASSERT_EQUAL_STRING(
        "|stdout:A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\xe0\xa0\x80\xed\x9f\xbf\xf4\x8f\xbf\xbf"
        "|\xef\xbf\xbd|\xef\xbf\xbd\xef\xbf\xbd|\xef\xbf\xbd|\xef\xbf\xbd\x41|\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd|"
        "\xef\xbf\xbd\xef\xbf\xbd"
        "\xef\xbf\xbd|\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd|\xef\xbf\xbd\xef\xbf\xbd\xef"
        "\xbf\xbd\xef\xbf\xbd|\xef\xbf\xbd\xef\xbf\xbd",
        s_events);
}

// ---- cli_run_pages ----

static char s_root[PATH_MAX_LEN];
static char s_view[PATH_MAX_LEN];
static char s_views[VIEWS_MAX][PATH_MAX_LEN];

// a page written at `name` under the tree, its folder made
static void page(const char *name)
{
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    cli_unity_file(s_root, name, "<html></html>");
}

static unsigned int pages(void)
{
    return EMBED_CALL(cli_run_pages, CliRunnerRootCtx, .root = s_root, .view_out = s_view, .lines = EMBED_NULL,
                      .views = s_views);
}

static void tree_made(void)
{
    cli_unity_folder("runner_lines", s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "view", .joined = s_view);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_view));
}

void test_the_pages_of_the_view_folder_and_those_the_lines_name_are_found_in_order(void)
{
    tree_made();
    page("view/b.html");
    page("view/a.html");
    page("view/notes.txt");
    page("view/README");
    char dir[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "view/sub.html", .joined = dir);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = dir));
    page("out/c.html");
    static char s_whole[PATH_MAX_LEN + 64u];
    VerbaLinea line = {s_whole, EMBED_SIZEOF(s_whole), 0ULL};
    mmgr_line_put(&line, "wrote \"");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/out/c.html\", and 'view/a.html': gone.html x.htm .html");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    s_stored[0] = s_whole;
    s_stored[1] = "  view/sub.html \"':, done";
    s_stored_count = 2u;
    TEST_ASSERT_EQUAL_UINT(3u, pages());
    TEST_ASSERT_EQUAL_STRING("out/c.html", s_views[0]);
    TEST_ASSERT_EQUAL_STRING("view/a.html", s_views[1]);
    TEST_ASSERT_EQUAL_STRING("view/b.html", s_views[2]);
}

void test_a_page_outside_the_tree_is_not_found(void)
{
    tree_made();
    char beside[PATH_MAX_LEN];
    VerbaLinea line = {beside, EMBED_SIZEOF(beside), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "2");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    cli_unity_file(beside, "p.html", "<html></html>");
    static char s_named[PATH_MAX_LEN + 16u];
    VerbaLinea named = {s_named, EMBED_SIZEOF(s_named), 0ULL};
    mmgr_line_put(&named, beside);
    mmgr_line_put(&named, "/p.html ../runner_lines2/p.html");
    TEST_ASSERT_TRUE(mmgr_line_finish(&named));
    s_stored[0] = s_named;
    s_stored_count = 1u;
    TEST_ASSERT_EQUAL_UINT(0u, pages());
}

void test_a_page_beside_the_tree_whose_name_starts_with_the_trees_is_not_found(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a name on Windows holds no backslash");
#else
    tree_made();
    // a file beside the tree, named as the tree's folder and a backslash, which POSIX reads as a byte of its name
    char beside[PATH_MAX_LEN];
    VerbaLinea line = {beside, EMBED_SIZEOF(beside), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "\\p.html");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    PlatformFile *const written = platform_file_open(beside, "wb");
    TEST_ASSERT_NOT_NULL(written);
    (void)platform_file_close(written);
    s_stored[0] = beside;
    s_stored_count = 1u;
    const unsigned int found = pages();
    (void)platform_file_removed(beside);
    TEST_ASSERT_EQUAL_UINT(0u, found);
#endif
}

void test_a_page_outside_the_trees_folder_is_not_found(void)
{
    tree_made();
    char parent[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = s_root, .out = parent));
    cli_unity_file(parent, "zz_page.html", "<html></html>");
    static char s_named[PATH_MAX_LEN + 16u];
    VerbaLinea named = {s_named, EMBED_SIZEOF(s_named), 0ULL};
    mmgr_line_put(&named, parent);
    mmgr_line_put(&named, "/zz_page.html");
    TEST_ASSERT_TRUE(mmgr_line_finish(&named));
    s_stored[0] = s_named;
    s_stored_count = 1u;
    TEST_ASSERT_EQUAL_UINT(0u, pages());
}

// A page whose link leads to a file too deep for a path's room. The case makes the deep folder by a path from the
// working folder. It removes it a folder at a time from its deepest
void test_a_page_whose_full_path_passes_the_room_of_a_path_is_not_found(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a link on Windows needs the right to make one");
#else
    tree_made();
    char deep[PATH_MAX_LEN * 2u];
    VerbaLinea line = {deep, EMBED_SIZEOF(deep), 0ULL};
    mmgr_line_put(&line, "runner_lines/view/deep");
    while (line.at < (PATH_MAX_LEN + 32u))
    {
        mmgr_line_put(&line, "/dddddddddddddddd");
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    // macOS makes no path this long
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = deep))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    char target[PATH_MAX_LEN * 2u];
    VerbaLinea to = {target, EMBED_SIZEOF(target), 0ULL};
    mmgr_line_put(&to, deep);
    mmgr_line_put(&to, "/p.html");
    (void)mmgr_line_finish(&to);
    PlatformFile *const written = platform_file_open(target, "wb");
    TEST_ASSERT_NOT_NULL(written);
    (void)platform_file_close(written);
    // the link leads to the file by a path from the view folder
    char link[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "view/l.html", .joined = link);
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(target + CLI_UNITY_LENGTH("runner_lines/view/"), link));
    s_stored[0] = "view/l.html";
    s_stored_count = 1u;
    const unsigned int found = pages();
    (void)platform_file_removed(link);
    (void)platform_file_removed(target);
    const unsigned long long top = CLI_UNITY_LENGTH("runner_lines/view");
    unsigned long long length = CLI_UNITY_LENGTH(deep);
    while (length > top)
    {
        deep[length] = '\0';
        (void)platform_folder_removed(deep);
        while ((length > top) && (deep[length - 1u] != '/'))
        {
            length -= 1u;
        }
        length -= (length > top) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(0u, found);
#endif
}

// A view folder so deep that a page's name in it passes the room of a path. The case makes it from the working folder,
// by a path from there, and removes it a folder at a time from its deepest
void test_a_page_whose_name_passes_the_room_of_a_path_in_the_view_folder_is_not_found(void)
{
    tree_made();
    char deep[PATH_MAX_LEN * 2u];
    VerbaLinea line = {deep, EMBED_SIZEOF(deep), 0ULL};
    mmgr_line_put(&line, "runner_lines/view");
    while ((CLI_UNITY_LENGTH(s_root) + line.at) < (PATH_MAX_LEN - 200u))
    {
        mmgr_line_put(&line, "/dddddddddddddddd");
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    // Windows makes no folder this deep
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = deep))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    char page_path[PATH_MAX_LEN * 2u];
    VerbaLinea named = {page_path, EMBED_SIZEOF(page_path), 0ULL};
    mmgr_line_put(&named, deep);
    mmgr_line_ch(&named, '/');
    for (unsigned int at = 0u; at < 240u; at += 1u)
    {
        mmgr_line_ch(&named, 'n');
    }
    mmgr_line_put(&named, ".html");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&named));
    PlatformFile *const written = platform_file_open(page_path, "wb");
    // macOS makes no path this long
    if (written == EMBED_NULL)
    {
        TEST_IGNORE_MESSAGE("the system makes no file at a path this long");
    }
    (void)platform_file_close(written);
    // the deep folder as the view folder, by its full path
    char view[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = deep,
                                .full = view, .capacity = EMBED_SIZEOF(view)));
    const unsigned int found = EMBED_CALL(cli_run_pages, CliRunnerRootCtx, .root = s_root, .view_out = view,
                                          .lines = EMBED_NULL, .views = s_views);
    (void)platform_file_removed(page_path);
    const unsigned long long top = CLI_UNITY_LENGTH("runner_lines/view");
    unsigned long long length = CLI_UNITY_LENGTH(deep);
    while (length > top)
    {
        deep[length] = '\0';
        (void)platform_folder_removed(deep);
        while ((length > top) && (deep[length - 1u] != '/'))
        {
            length -= 1u;
        }
        length -= (length > top) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(0u, found);
}

void test_a_word_too_long_for_a_path_names_no_page(void)
{
    tree_made();
    static char s_long[(PATH_MAX_LEN * 2u) + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = PATH_MAX_LEN * 2u});
    memor.cpy(&(MemoriaCfg){.dst = s_long + (PATH_MAX_LEN * 2u), .src = ".html", .bytes = 6u});
    s_stored[0] = s_long;
    s_stored[1] = s_long + PATH_MAX_LEN;
    s_stored_count = 2u;
    TEST_ASSERT_EQUAL_UINT(0u, pages());
}

void test_no_cell_for_the_lines_finds_only_the_view_folders_pages(void)
{
    tree_made();
    page("view/a.html");
    page("out/c.html");
    s_stored[0] = "out/c.html";
    s_stored_count = 1u;
    s_refused = 1u;
    TEST_ASSERT_EQUAL_UINT(1u, pages());
    TEST_ASSERT_EQUAL_STRING("view/a.html", s_views[0]);
}

void test_the_pages_stop_at_their_max(void)
{
    tree_made();
    for (unsigned int at = 0u; at < VIEWS_MAX + 1u; at += 1u)
    {
        char name[32];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "view/p");
        mmgr_line_decimal(&line, at, 3u);
        mmgr_line_put(&line, ".html");
        (void)mmgr_line_finish(&line);
        page(name);
    }
    TEST_ASSERT_EQUAL_UINT(VIEWS_MAX, pages());
}
