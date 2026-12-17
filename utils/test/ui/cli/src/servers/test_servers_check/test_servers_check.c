// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_check.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_check.c
//
// Its cases come from the first suites test_servers and test_servers_check.
//
// test_servers.c: the projects a server is sent are found to six folders down, in order; a check stopped releases its
// files waiting and reports it is done; clangd serves C and names CUDA files as CUDA; the box of rust's server reads
// cargo's folder, runs rustup's and names the setting of its builds' folder; rust-analyzer and pyright find a type
// error in their boxes, which needs the folders of their toolchains; a hover reads as Markdown in each
// shape; a workspace edit reads in either shape; edits are written by UTF-16 columns and preserve line ends; a
// signature names each parameter by its span; a server requesting settings is sent its defaults; a file the check
// releases stores its diagnostics and wakes its checker; a file names another in its includes and imports only; a
// report of an attribute names it and its class; a completion is named by what it inserts; and the check slices a file
// a view's height at a time
#include "embed_atomic.h"
#include "includes/platform/platform_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the check of one file, the servers' references and the tree's own checks. They
// also take the marks of the files the check opens, the naming of the checkers, the check's cells and the queue's.
// Where s_stand is 0, each calls the tree's own, and the first suites' cases run as they did

// whether the stand-ins answer, and whether the check of a file takes away where the check reports
static int s_stand;
static volatile int s_sink_dropped;
// the files that the checkers checked, the last of them, and the references taken and given back. The checkers'
// threads count these atomically. Also the marks set, and the calls of the tree's own checks
static embed_atomic_u32 s_checked;
static char s_checked_last[CLI_PATH_MAX_LEN];
static embed_atomic_u32 s_refs;
static embed_atomic_u32 s_unrefs;
static unsigned int s_marks;
static unsigned int s_tree_calls;

static void check_one_given(const CliServersPathSinkCtx *args)
{
    if (!s_stand)
    {
        cli_servers_check_one(args);
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_checked_last, .src = args->path, .cap = sizeof(s_checked_last)});
    // a check whose report goes nowhere by its end, where the case asks
    if (s_sink_dropped)
    {
        EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = NULL, .done = 0ULL,
                   .total = 1ULL);
    }
    (void)EMBED_ATOMIC_ADD_32(&s_checked, 1u);
}

static void ref_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_ref(args);
        return;
    }
    (void)EMBED_ATOMIC_ADD_32(&s_refs, 1u);
}

static void unref_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_unref(args);
        return;
    }
    (void)EMBED_ATOMIC_ADD_32(&s_unrefs, 1u);
}

static void tree_own_given(const CliServersFilesCtx *args)
{
    if (!s_stand)
    {
        cli_servers_check_tree_own(args);
        return;
    }
    s_tree_calls += 1u;
}

static void tree_with_checkers_given(const CliServersFilesCtx *args)
{
    if (!s_stand)
    {
        cli_servers_check_tree_with_checkers(args);
        return;
    }
    s_tree_calls += 1u;
}

static unsigned int files_given(const CliServersFilesCtx *args)
{
    if (!s_stand)
    {
        return cli_servers_check_files(args);
    }
    s_tree_calls += 1u;
    return args->count;
}

static void open_set_given(const CliServersUriCtx *args)
{
    if (!s_stand)
    {
        cli_servers_check_open_set(args);
        return;
    }
    s_marks += 1u;
}

static void checkers_named_given(void)
{
    if (!s_stand)
    {
        cli_servers_checkers_named();
    }
}

// whether the pool refuses the check's cells and the queue's next cell
static int s_state_refused;
static int s_append_refused;

static int state_given(const CliServersQueueFilesCtx *args)
{
    return !s_state_refused && cli_servers_check_work_state_init(args);
}

static int append_given(const CliServersQueueCtx *args)
{
    if (s_append_refused)
    {
        s_append_refused = 0;
        return 0;
    }
    return cli_servers_check_queue_append(args);
}

static const CliServersQueueFilesNs s_test_state = {.check_work_state_init = state_given,
                                                    .check_files_append = cli_servers_check_files_append,
                                                    .check_queued_cleared = cli_servers_check_queued_cleared};
static const CliServersQueueNs s_test_append = {.check_queue_append = append_given};
static const CliServersPathSinkNs s_test_one = {.check_one = check_one_given};
static const CliLspContextNs s_test_lsp = {.ref = ref_given,
                                           .unref = unref_given,
                                           .alive = cli_lsp_alive,
                                           .stop = cli_lsp_stop,
                                           .kill = cli_lsp_kill,
                                           .open_each = cli_lsp_open_each};
static const CliServersFilesNs s_test_files = {
    .check_tree_own = tree_own_given, .check_tree_with_checkers = tree_with_checkers_given, .check_files = files_given};
static const CliServersUriNs s_test_uri = {.check_open = cli_servers_check_open, .check_open_set = open_set_given};

// the source compiled here, with the test's checks, references, marks and guard
#define cli_servers_path_sink_internal s_test_one
#define cli_lsp_context s_test_lsp
#define cli_servers_files_internal s_test_files
#define cli_servers_uri_internal s_test_uri
#define cli_servers_checkers_named checkers_named_given
#define cli_servers_queue_files_internal s_test_state
#define cli_servers_queue_internal s_test_append
#include "ui/cli/src/servers/servers_check.c"
#undef cli_servers_queue_files_internal
#undef cli_servers_queue_internal
#undef cli_servers_path_sink_internal
#undef cli_lsp_context
#undef cli_servers_files_internal
#undef cli_servers_uri_internal
#undef cli_servers_checkers_named

static char s_events[16][4096];

static unsigned int s_event_count;

static CliServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const CliEachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], sizeof(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const CliServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, sizeof(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

static void servers_set_up(void)
{
    cli_unity_begun();
    s_sink = (CliServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

static void servers_tear_down(void)
{
}

void test_a_check_stopped_releases_its_files_waiting_and_stays_on_and_reports_done(void)
{
    int on = 0;
    unsigned int waiting = 1u;
    unsigned long long done = 0ULL;
    unsigned long long total = 0ULL;
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = &s_sink, .done = 3ULL,
               .total = 10ULL);
    cli_servers_stop_check();
    EMBED_CALL(cli_servers_on_internal.check_count, CliServersOnCtx, .on_pointer = &on, .waiting_u32s = &waiting,
               .done_pointer = &done, .total_pointer = &total);
    const unsigned int moves = s_check_moves;
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 0, .sink = NULL, .done = 0ULL,
               .total = 0ULL);
    TEST_ASSERT_EQUAL_UINT(0u, waiting);
    TEST_ASSERT_EQUAL_UINT64(3ULL, done);
    TEST_ASSERT_EQUAL_UINT64(3ULL, total);
    TEST_ASSERT_TRUE(on);
    TEST_ASSERT_EQUAL_UINT(1u, moves);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_check_done);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_check_total);
}

// ---- the cases of the first suite test_servers_check ----

// more files than the check's first allocation fits, each named by its index
#define CHECK_FILES 5000u

static char s_names[CHECK_FILES][64];

static const char *s_files[CHECK_FILES];

static char s_owners[1u << 18u];

static char s_root[CLI_PATH_MAX_LEN];

// the servers' events are ignored
static void events_ignored(const CliEachEventJsonSizeCfg *args)
{
    (void)args;
}

// the bytes in use by the tree check's owners, as the memory audit counts them
static unsigned long long check_bytes_in_use(void)
{
    VerbaLinea out = {s_owners, sizeof(s_owners), 0ULL};
    cli_pool_owners_write(&out);
    (void)mmgr_line_finish(&out);
    static const char s_named[] = "the tree's check";
    unsigned long long in_use = 0ULL;
    const char *line = s_owners;
    while (*line != '\0')
    {
        const char *const tab =
            line + cellul.span_not(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .other = "\t"});
        if ((*tab == '\t') &&
            (memor.cmp(&(MemoriaCfg){.src = line, .other = s_named, .bytes = sizeof(s_named) - 1u}) == 0))
        {
            in_use += cellul.to_ulong(&(TransfiguroCfg){.src = tab + 1u});
        }
        line += cellul.span_not(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .other = "\n"});
        line += (*line != '\0') ? 1u : 0u;
    }
    return in_use;
}

static void servers_check_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("servers_check", s_root);
    for (unsigned int at = 0u; at < CHECK_FILES; at += 1u)
    {
        VerbaLinea name = {s_names[at], sizeof(s_names[at]), 0ULL};
        mmgr_line_put(&name, "notes/a_note_of_the_tree_numbered_");
        mmgr_line_decimal(&name, at, 5u);
        mmgr_line_put(&name, ".txt");
        (void)mmgr_line_finish(&name);
        s_files[at] = s_names[at];
    }
    CliServersSink sink = {.emit = events_ignored};
    (void)EMBED_CALL(cli_servers_root_sink_count.check_tree, CliServersRootSinkCountCfg, .root = s_root,
                     .files = s_files, .count = CHECK_FILES, .sink = &sink);
}

static void servers_check_tear_down(void)
{
    cli_servers_check_let_go();
}

void test_every_file_is_listing_in_order(void)
{
    unsigned long long listed_size = 0ULL;
    char *const list_entries = EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx,
                                          .root = s_root, .size_pointer = &listed_size);
    TEST_ASSERT_NOT_NULL(list_entries);
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < listed_size; count += 1u)
    {
        const char *const file = list_entries + at;
        TEST_ASSERT_LESS_THAN_UINT(CHECK_FILES, count);
        TEST_ASSERT_EQUAL_STRING(s_names[count], file);
        at += CLI_UNITY_LENGTH(file) + 1ULL;
    }
    TEST_ASSERT_EQUAL_UINT(CHECK_FILES, count);
    g_platform_guard->buf_release(list_entries, g_cli_servers_owner);
}

void test_another_tree_lists_no_files(void)
{
    unsigned long long listed_size = 1ULL;
    TEST_ASSERT_NULL(EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx,
                                .root = "another tree", .size_pointer = &listed_size));
    TEST_ASSERT_EQUAL_UINT64(0ULL, listed_size);
}

void test_the_checks_memory_is_sized_to_its_files(void)
{
    TEST_ASSERT_LESS_THAN_UINT64(1ULL << 20u, check_bytes_in_use());
}

void test_stopping_the_check_releases_its_memory(void)
{
    cli_servers_check_let_go();
    TEST_ASSERT_EQUAL_UINT64(0ULL, check_bytes_in_use());
}

// ---- the checkers, the queue, a file put first, and the tree's files changed ----

// the case's tree with its files, two of them on the disk
static char s_tree[CLI_PATH_MAX_LEN];
static const char *const s_tree_files[3] = {"a.py", "b.py", "gone.py"};
static CliServersSink s_check_sink;
static volatile unsigned long long s_moved_done;
static volatile unsigned long long s_moved_total;
static embed_atomic_u32 s_moved;

static void moved(const CliServerCheckCfg *args)
{
    s_moved_done = args->done;
    s_moved_total = args->total;
    (void)EMBED_ATOMIC_ADD_32(&s_moved, 1u);
}

// the reports of how far the check went, as the checkers last counted them
static unsigned int moves_now(void)
{
    return EMBED_ATOMIC_ADD_32(&s_moved, 0u);
}

// two servers, each a place that the references name
static CliLsp *const s_server = (CliLsp *)(void *)&s_tree[1];

static void check_run_set_up(void)
{
    cli_unity_begun();
    s_stand = 1;
    s_state_refused = 0;
    s_sink_dropped = 0;
    s_append_refused = 0;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_checked, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_refs, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_unrefs, 0u);
    s_checked_last[0] = '\0';
    s_marks = 0u;
    s_tree_calls = 0u;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_moved, 0u);
    s_moved_done = 0ULL;
    s_moved_total = 0ULL;
    cli_unity_folder("servers_check_run", s_tree);
    cli_unity_file(s_tree, "a.py", "a\n");
    cli_unity_file(s_tree, "b.py", "b\n");
    s_check_sink = (CliServersSink){.emit = events_ignored, .check_moved = moved};
}

static void check_run_tear_down(void)
{
    cli_servers_check_let_go();
    s_stand = 0;
}

// the check's counts
static void counted(int *on, unsigned int *waiting, unsigned long long *done, unsigned long long *total)
{
    EMBED_CALL(cli_servers_on_internal.check_count, CliServersOnCtx, .on_pointer = on, .waiting_u32s = waiting,
               .done_pointer = done, .total_pointer = total);
}

// the checkers given time until they check `count` files: whether they did
static int checked_by_now(unsigned int count)
{
    for (unsigned long long tries = 0ULL; tries < 50000000ULL; tries += 1ULL)
    {
        if (EMBED_ATOMIC_ADD_32(&s_checked, 0u) >= count)
        {
            return 1;
        }
        platform_thread_yield();
    }
    return 0;
}

// the check of the case's tree begun: the files it counts
static unsigned int tree_checked(void)
{
    return EMBED_CALL(cli_servers_root_sink_count.check_tree, CliServersRootSinkCountCfg, .root = s_tree,
                      .files = s_tree_files, .count = 3u, .sink = &s_check_sink);
}

// `count` paths pushed for their server
static void pushed(const char *const *paths, unsigned int count)
{
    CliServersWaiting waiting[8];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        waiting[at] = (CliServersWaiting){s_server, "server"};
    }
    (void)EMBED_CALL(cli_servers_check_queue, CliServersCountCtx, .count = count, .waiting = waiting,
                     .sink = &s_check_sink, .paths = paths);
}

void test_a_check_whose_cells_the_pool_refuses_does_not_begin(void)
{
    TEST_ASSERT_FALSE(cli_servers_check_on());
    s_state_refused = 1;
    TEST_ASSERT_EQUAL_UINT(0u, tree_checked());
    TEST_ASSERT_EQUAL_UINT(0u, s_tree_calls);
    TEST_ASSERT_FALSE(cli_servers_check_on());
}

void test_the_checkers_check_each_file_pushed_once_and_report_how_far(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    TEST_ASSERT_EQUAL_UINT(3u, s_tree_calls);
    TEST_ASSERT_TRUE(cli_servers_check_on());
    // a tree's file pushed twice in one push waits once; the second gives its reference back. With nowhere to report
    // the checkers take no file. Thus none takes the first before the push reads the second
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = NULL, .done = 0ULL,
               .total = 0ULL);
    static const char *const s_paths[3] = {"a.py", "a.py", "elsewhere.py"};
    pushed(s_paths, 3u);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_unrefs, 0u));
    // the sink set wakes no checker: a push of nothing while files wait wakes them
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = &s_check_sink, .done = 0ULL,
               .total = 2ULL);
    pushed(NULL, 0u);
    TEST_ASSERT_TRUE(checked_by_now(2u));
    int on = 0;
    unsigned int waiting = 9u;
    unsigned long long done = 0ULL;
    unsigned long long total = 0ULL;
    for (unsigned long long tries = 0ULL; (done < 2ULL) && (tries < 50000000ULL); tries += 1ULL)
    {
        counted(&on, &waiting, &done, &total);
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT64(2ULL, done);
    TEST_ASSERT_EQUAL_UINT64(2ULL, total);
    TEST_ASSERT_TRUE(on);
    TEST_ASSERT_FALSE(cli_servers_checking());
    TEST_ASSERT_TRUE(EMBED_ATOMIC_ADD_32(&s_unrefs, 0u) >= 3u);
    // each checker reports after it counts its file done: both reports come in before the push below
    for (unsigned long long tries = 0ULL; (moves_now() < 2u) && (tries < 50000000ULL); tries += 1ULL)
    {
        platform_thread_yield();
    }
    // a push of nothing, with no file in wait, reports how far the check went
    const unsigned int moves = moves_now();
    pushed(NULL, 0u);
    TEST_ASSERT_EQUAL_UINT(moves + 1u, moves_now());
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_moved_total);
}

void test_files_that_wait_while_the_check_stops_are_not_checked(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    // with nowhere to report, the checkers take no file
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = NULL, .done = 0ULL,
               .total = 0ULL);
    // eight files pass the five checkers of the tree's ring, which wait with their tickets: three wait in the ring
    static const char *const s_paths[8] = {"a.py", "b.py", "c.py", "d.py", "e.py", "f.py", "g.py", "h.py"};
    pushed(s_paths, 8u);
    TEST_ASSERT_TRUE(cli_servers_checking());
    // The stop leaves the eight files stale while the checkers have nowhere to report. Thus no checker checks one,
    // awake or not. The sink set after it wakes no checker. A push of nothing, with three files in the ring, wakes them
    // all. They drop the stale files, and give their references back
    cli_servers_stop_check();
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = &s_check_sink, .done = 0ULL,
               .total = 2ULL);
    pushed(NULL, 0u);
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_ADD_32(&s_unrefs, 0u) < 8u) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(8u, EMBED_ATOMIC_ADD_32(&s_unrefs, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_ADD_32(&s_checked, 0u));
}

void test_a_file_the_editor_changes_goes_first_while_the_check_is_on(void)
{
    // with the check off, nothing goes
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_allocs, CliServersPathLspCtx, .path = "a.py", .lsp = s_server));
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_check_allocs, CliServersPathLspCtx, .path = "a.py", .lsp = s_server));
    TEST_ASSERT_EQUAL_UINT(1u, s_marks);
    TEST_ASSERT_TRUE(checked_by_now(1u));
    TEST_ASSERT_EQUAL_STRING("a.py", s_checked_last);
    // a file whose cell the pool refuses does not go, and its reference goes back
    s_append_refused = 1;
    const unsigned int unrefs = EMBED_ATOMIC_ADD_32(&s_unrefs, 0u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_allocs, CliServersPathLspCtx, .path = "b.py", .lsp = s_server));
    TEST_ASSERT_EQUAL_UINT(unrefs + 1u, EMBED_ATOMIC_ADD_32(&s_unrefs, 0u));
}

void test_the_trees_files_change_to_those_the_disk_still_holds_and_those_added(void)
{
    CliServersSink sink;
    static const char *const s_added[2] = {"a.py", "new.py"};
    // with the check off, the files stay as they are
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_files_change, CliServersFilesCountCtx, .files = s_added, .count = 2u,
                                 .root = s_tree, .sink_out = &sink));
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    cli_unity_file(s_tree, "new.py", "n\n");
    // the change leaves out a file whose path passes a path's room
    static char s_long[CLI_PATH_MAX_LEN + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    const char *const added[3] = {"a.py", "new.py", s_long};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_check_files_change, CliServersFilesCountCtx, .files = added, .count = 3u,
                                .root = s_tree, .sink_out = &sink));
    unsigned long long size = 0ULL;
    char *const list = EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx,
                                  .root = s_tree, .size_pointer = &size);
    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_EQUAL_STRING("a.py", list);
    TEST_ASSERT_EQUAL_STRING("b.py", list + 5);
    TEST_ASSERT_EQUAL_STRING("new.py", list + 10);
    TEST_ASSERT_EQUAL_UINT64(17ULL, size);
    g_platform_guard->buf_release(list, g_cli_servers_owner);
    // another tree changes nothing
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_files_change, CliServersFilesCountCtx, .files = added, .count = 1u,
                                 .root = "elsewhere", .sink_out = &sink));
}

void test_a_check_on_with_no_tree_or_no_sink_finds_lists_and_changes_nothing(void)
{
    // off, the check is not checking
    TEST_ASSERT_FALSE(cli_servers_checking());
    unsigned long long none = 1ULL;
    TEST_ASSERT_NULL(EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx, .root = "",
                                .size_pointer = &none));
    TEST_ASSERT_EQUAL_UINT64(0ULL, none);
    // on with no tree's files: a file put first finds no place of the tree's and goes all the same. The files list
    // as none
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = &s_check_sink, .done = 0ULL,
               .total = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_check_allocs, CliServersPathLspCtx, .path = "a.py", .lsp = s_server));
    TEST_ASSERT_TRUE(checked_by_now(1u));
    // the checker reports the file after it counts it checked: the report comes in before the case goes on
    for (unsigned long long tries = 0ULL; (moves_now() < 1u) && (tries < 50000000ULL); tries += 1ULL)
    {
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(1u, moves_now());
    unsigned long long size = 1ULL;
    TEST_ASSERT_NULL(EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx, .root = "",
                                .size_pointer = &size));
    CliServersSink sink;
    static const char *const s_one[1] = {"a.py"};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_files_change, CliServersFilesCountCtx, .files = s_one, .count = 1u,
                                 .root = "", .sink_out = &sink));
    // with the tree's files and nowhere to report, the files do not change, and a stop reports nothing
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = NULL, .done = 0ULL,
               .total = 0ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_check_files_change, CliServersFilesCountCtx, .files = s_one, .count = 1u,
                                 .root = s_tree, .sink_out = &sink));
    const unsigned int moves = moves_now();
    cli_servers_stop_check();
    TEST_ASSERT_EQUAL_UINT(moves, moves_now());
}

void test_a_check_whose_report_goes_nowhere_by_its_end_reports_nothing(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    s_sink_dropped = 1;
    static const char *const s_one[1] = {"a.py"};
    pushed(s_one, 1u);
    TEST_ASSERT_TRUE(checked_by_now(1u));
    // the checker counts the file done and reports nothing: give it time to end its turn
    unsigned long long done = 0ULL;
    for (unsigned long long tries = 0ULL; (done < 1ULL) && (tries < 50000000ULL); tries += 1ULL)
    {
        int on = 0;
        unsigned int waiting = 0u;
        unsigned long long total = 0ULL;
        counted(&on, &waiting, &done, &total);
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT64(1ULL, done);
    TEST_ASSERT_EQUAL_UINT(0u, moves_now());
}

void test_a_push_the_queue_refuses_or_while_files_run_wakes_the_checkers(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, tree_checked());
    // a file the queue refuses gives its reference back and counts nothing
    s_append_refused = 1;
    static const char *const s_one[1] = {"elsewhere.py"};
    pushed(s_one, 1u);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_unrefs, 0u));
    // with files counted that the checkers have not finished, a push of nothing wakes the checkers and reports nothing
    EMBED_CALL(cli_servers_sink_internal.check_set, CliServersSinkCtx, .on = 1, .sink = &s_check_sink, .done = 0ULL,
               .total = 5ULL);
    const unsigned int moves = moves_now();
    pushed(NULL, 0u);
    TEST_ASSERT_EQUAL_UINT(moves, moves_now());
    TEST_ASSERT_TRUE(cli_servers_checking());
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_servers[] = {
    "test_a_check_stopped_releases_its_files_waiting_and_stays_on_and_reports_done", NULL};
static const char *const s_fixture_servers_check[] = {
    "test_every_file_is_listing_in_order", "test_another_tree_lists_no_files",
    "test_the_checks_memory_is_sized_to_its_files", "test_stopping_the_check_releases_its_memory", NULL};
static const char *const s_fixture_check_run[] = {
    "test_a_check_whose_cells_the_pool_refuses_does_not_begin",
    "test_the_checkers_check_each_file_pushed_once_and_report_how_far",
    "test_files_that_wait_while_the_check_stops_are_not_checked",
    "test_a_file_the_editor_changes_goes_first_while_the_check_is_on",
    "test_the_trees_files_change_to_those_the_disk_still_holds_and_those_added",
    "test_a_check_on_with_no_tree_or_no_sink_finds_lists_and_changes_nothing",
    "test_a_check_whose_report_goes_nowhere_by_its_end_reports_nothing",
    "test_a_push_the_queue_refuses_or_while_files_run_wakes_the_checkers",
    NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_servers))
    {
        servers_set_up();
    }
    if (fixture_holds(s_fixture_servers_check))
    {
        servers_check_set_up();
    }
    if (fixture_holds(s_fixture_check_run))
    {
        check_run_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_servers))
    {
        servers_tear_down();
    }
    if (fixture_holds(s_fixture_servers_check))
    {
        servers_check_tear_down();
    }
    if (fixture_holds(s_fixture_check_run))
    {
        check_run_tear_down();
    }
}
