// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

// how far the tree's check has gone, as it last moved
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

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_servers[] = {
    "test_a_check_stopped_releases_its_files_waiting_and_stays_on_and_reports_done", NULL};
static const char *const s_fixture_servers_check[] = {
    "test_every_file_is_listing_in_order", "test_another_tree_lists_no_files",
    "test_the_checks_memory_is_sized_to_its_files", "test_stopping_the_check_releases_its_memory", NULL};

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
}
