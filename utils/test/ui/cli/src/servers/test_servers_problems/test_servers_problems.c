// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_problems.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_problems.c
//
// Its cases come from the first suites test_problems and test_ssh.
//
// test_problems.c: the problems read where the servers' reports are: a report published shows at the reading
// thread's next step, worst first with each message's first line; a file's next report replaces it at the end; a report
// with none takes the file out; a press closes a file's rows; and threads publishing while a reader steps and reads
// every row leave the table with each file's last report
#include "embed_atomic.h"
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/x25519.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#include "ui/cli/src/servers/servers.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static embed_atomic_u32 s_woken;

static void woken_counted(void)
{
    EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_woken, 1u);
}

static void problems_set_up(void)
{
    cli_unity_begun();
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_woken, 0u);
    cli_servers_problems_begin(woken_counted);
}

static void problems_tear_down(void)
{
    cli_servers_problems_end();
}

// a report of `count` diagnostics for `path`, each with `message`, its severity 2 then 1 by turns and its line its
// place, the path and the message positioned in the report's cell after its diagnostics, as the servers position a
// report: NULL where the cell could not be taken, which the counts then fail on, since a writer's thread cannot fail a
// test itself
static const CarcerMovableEntry *report_positioned(const char *path, unsigned int count, const char *message)
{
    const size_t path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u;
    const size_t message_bytes = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = CLI_POOL_BYTES}) + 1u;
    const unsigned long long path_at = CLI_SERVER_REPORT_ITEM_AT(count);
    const unsigned long long message_at = path_at + path_bytes;
    const CarcerMovableEntry *const report =
        g_platform_guard->movable_buf_alloc(message_at + message_bytes, g_cli_servers_owner);
    if (report == NULL)
    {
        return NULL;
    }
    const CliServerReportHead head = {count, path_at};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = path_at, .src = path, .bytes = path_bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = message_at, .src = message, .bytes = message_bytes});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliServerStoredDiagnostic item = {
            at, 0ULL, at, 4ULL, ((at % 2u) == 0u) ? 2u : 1u, message_at, message_bytes - 1u};
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = report, .offset = CLI_SERVER_REPORT_ITEM_AT(at), .src = &item, .bytes = sizeof(item)});
    }
    return report;
}

// the report of `count` diagnostics for `path` passed to the problems' sink as the servers hand one
static void reported(const char *path, unsigned int count, const char *message)
{
    const CliServersSink sink = cli_servers_problems_sink(&(CliServersProblemsCfg){.root = ""});
    const CarcerMovableEntry *const report = report_positioned(path, count, message);
    if (report == NULL)
    {
        return;
    }
    int taken = 0;
    sink.diagnostics(
        &(CliServerDiagnosticsCfg){.path = path, .item = NULL, .count = count, .report = report, .taken = &taken});
    if (!taken)
    {
        cli_servers_report_release(&(CliServersReportCfg){.report = report});
    }
}

// the writers that publish beside the reader, and the reports each publishes
#define TEST_WRITERS 4u

#define TEST_REPORTS 1500u

static embed_atomic_u32 s_writers_done;

// a writer's reports for a path of its own, each with one more diagnostic than the last, up to TEST_REPORTS, the count
// starting again from 1 past 8
static void writer_run(void *context)
{
    const char *const path = (const char *)context;
    for (unsigned int report = 1u; report <= TEST_REPORTS; report += 1u)
    {
        reported(path, ((report - 1u) % 8u) + 1u, "found\nmore");
    }
    EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_writers_done, 1u);
}

void test_a_report_shows_at_the_next_step_worst_first_with_each_message_cut_to_its_first_line(void)
{
    reported("src/one.c", 3u, "first line\nsecond line");
    TEST_ASSERT_TRUE(EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_woken) != 0u);
    TEST_ASSERT_EQUAL_UINT(0u, cli_servers_problems_counts().files);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_step());
    const CliProblemsCounts counts = cli_servers_problems_counts();
    TEST_ASSERT_EQUAL_UINT(1u, counts.files);
    TEST_ASSERT_EQUAL_UINT(3u, counts.items);
    TEST_ASSERT_EQUAL_UINT(1u, counts.errors);
    TEST_ASSERT_EQUAL_UINT(4u, counts.rows);
    CliProblemRow row;
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_INT(1, row.is_file);
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
    TEST_ASSERT_EQUAL_STRING("one.c", row.name);
    TEST_ASSERT_EQUAL_UINT64(3ULL, row.folder_length);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 1u, .row = &row}));
    TEST_ASSERT_EQUAL_INT(0, row.is_file);
    TEST_ASSERT_EQUAL_UINT(1u, row.severity);
    TEST_ASSERT_EQUAL_UINT64(1ULL, row.line);
    TEST_ASSERT_EQUAL_UINT64(10ULL, row.message_length);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = row.message, .other = "first line", .bytes = 10u}));
    TEST_ASSERT_EQUAL_INT(0, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 4u, .row = &row}));
    TEST_ASSERT_EQUAL_INT(0, cli_servers_problems_step());
}

void test_a_files_next_report_replaces_it_at_the_end_and_one_with_none_takes_it_out(void)
{
    reported("src/one.c", 1u, "one");
    reported("src/two.c", 2u, "two");
    (void)cli_servers_problems_step();
    CliProblemRow row;
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
    reported("src/one.c", 3u, "again");
    // the rows read before the next step are as they were
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
    TEST_ASSERT_EQUAL_UINT(1u, row.count);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_step());
    TEST_ASSERT_EQUAL_UINT(2u, cli_servers_problems_counts().files);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/two.c", row.path);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 3u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
    TEST_ASSERT_EQUAL_UINT(3u, row.count);
    reported("src/two.c", 0u, "");
    (void)cli_servers_problems_step();
    TEST_ASSERT_EQUAL_UINT(1u, cli_servers_problems_counts().files);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
}

void test_a_press_on_a_files_row_closes_its_rows_and_one_on_a_diagnostic_names_its_place(void)
{
    reported("src/one.c", 2u, "one");
    (void)cli_servers_problems_step();
    CliProblemRow row;
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_press(&(CliServersProblemsCfg){.at = 2u, .row = &row}));
    TEST_ASSERT_EQUAL_STRING("src/one.c", row.path);
    TEST_ASSERT_EQUAL_UINT64(0ULL, row.line);
    TEST_ASSERT_EQUAL_INT(0, cli_servers_problems_press(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(1u, cli_servers_problems_counts().rows);
    TEST_ASSERT_EQUAL_INT(1, cli_servers_problems_row(&(CliServersProblemsCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_INT(1, row.closed);
}

void test_threads_publishing_while_a_reader_steps_and_reads_every_row_leave_each_files_last_report(void)
{
    static const char *const s_paths[TEST_WRITERS] = {"src/a.c", "src/b.c", "src/c.c", "src/d.c"};
    static CliThread s_threads[TEST_WRITERS];
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_writers_done, 0u);
    for (unsigned int writer = 0u; writer < TEST_WRITERS; writer += 1u)
    {
        s_threads[writer] = (CliThread){writer_run, (void *)s_paths[writer], PLATFORM_PRIORITY_WORK};
        TEST_ASSERT_EQUAL_INT(1, cli_thread_start(&(CliThreadCtx){.thread = &s_threads[writer]}));
    }
    unsigned long long rows_read = 0ULL;
    const unsigned long long until = cli_clock_milliseconds() + 60000ULL;
    while ((EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_writers_done) < TEST_WRITERS) &&
           (cli_clock_milliseconds() < until))
    {
        (void)cli_servers_problems_step();
        CliProblemRow row;
        for (unsigned int at = 0u; cli_servers_problems_row(&(CliServersProblemsCfg){.at = at, .row = &row}); at += 1u)
        {
            TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = row.path, .other = "src/", .bytes = 4u}));
            TEST_ASSERT_TRUE(row.is_file ||
                             ((row.message_length == 5ULL) &&
                              (memor.cmp(&(MemoriaCfg){.src = row.message, .other = "found", .bytes = 5u}) == 0)));
            rows_read += 1ULL;
        }
    }
    TEST_ASSERT_EQUAL_UINT(TEST_WRITERS, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_writers_done));
    TEST_ASSERT_TRUE(rows_read != 0ULL);
    (void)cli_servers_problems_step();
    const CliProblemsCounts counts = cli_servers_problems_counts();
    TEST_ASSERT_EQUAL_UINT(TEST_WRITERS, counts.files);
    TEST_ASSERT_EQUAL_UINT(TEST_WRITERS * (((TEST_REPORTS - 1u) % 8u) + 1u), counts.items);
}

// ---- the cases of the first suite test_ssh ----

static void ssh_set_up(void)
{
    cli_unity_begun();
}

static void ssh_tear_down(void)
{
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, sizeof(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = sizeof(named), .byte = '@'});
    TEST_ASSERT_NOT_NULL_MESSAGE(at, "ORIOR_REMOTE_TEST_HOST names user@host");
    // the user lies before the @, within the name
    const unsigned long long user_size = (unsigned long long)(at - named);
    memor.cpy(&(MemoriaCfg){.dst = user, .src = named, .bytes = user_size});
    user[user_size] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host, .src = at + 1, .cap = 256u});
    return 1;
}

// the output of `spawned` read to its end into `out`, sized for `capacity`, ended by a 0: its count
static unsigned long long output_read(PlatformProgram *spawned, char *out, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned->out, .piece = &out[size], .capacity = capacity - 1u - size);
        if (got == 0ULL)
        {
            break;
        }
        size += got;
    }
    out[size] = '\0';
    return size;
}

// What a shell line run on the far host wrote, into `out`, sized for `capacity`, with its exit code
static long long far_line_run(const char *line, char *out, unsigned long long capacity)
{
    const char *const shell[4] = {"sh", "-c", line, NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const PlatformStart start = {.words = shell, .err_msg = &err_msg};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &start, .program = &spawned,
                                .err_msg = &err_msg));
    (void)output_read(&spawned, out, capacity);
    const long long code = EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned);
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    return code;
}

// the text of a far file copied into the buffer that `context` names, with a 0 after it
static void far_text_copied(void *context, const char *bytes, unsigned long long size)
{
    char *const out = context;
    const unsigned long long retained = (size < 255ULL) ? size : 255ULL;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = bytes, .bytes = retained});
    out[retained] = '\0';
}

void test_in_the_remote_mode_the_far_server_of_a_far_file_reports_its_errors_to_the_near_problems(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, sizeof(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE(
            "ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    cli_servers_problems_begin(NULL);
    char command[(CLI_PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // a C file of the far tree with a name that nothing declares, which clangd on the far host reports
    char shell_line[CLI_PATH_MAX_LEN + 128u];
    VerbaLinea made = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&made, "printf 'int main(void) { return undeclared_name; }\\n' > ");
    mmgr_line_put(&made, tree);
    mmgr_line_put(&made, "/remote_views_case.c");
    (void)mmgr_line_finish(&made);
    static char s_out[4096];
    TEST_ASSERT_EQUAL_INT64(0LL, far_line_run(shell_line, s_out, sizeof(s_out)));
    char text[256];
    int answer = CLI_REMOTE_VIEW_WAITS;
    for (unsigned int wait = 0u; (answer == CLI_REMOTE_VIEW_WAITS) && (wait < 400u); wait += 1u)
    {
        err_msg.at = 0ULL;
        answer = cli_remote_view_text("remote_views_case.c", far_text_copied, text, &err_msg);
        if (answer == CLI_REMOTE_VIEW_WAITS)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        }
    }
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_REMOTE_VIEW_CAME, answer, why);
    // the far server's report comes to the problems of this end, a server's start and parse within half a minute
    unsigned int errors = 0u;
    for (unsigned int wait = 0u; (errors == 0u) && (wait < 300u); wait += 1u)
    {
        (void)cli_servers_problems_step();
        errors = cli_servers_problems_counts().errors;
        if (errors == 0u)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
        }
    }
    VerbaLinea gone = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&gone, "rm -f ");
    mmgr_line_put(&gone, tree);
    mmgr_line_put(&gone, "/remote_views_case.c");
    (void)mmgr_line_finish(&gone);
    (void)far_line_run(shell_line, s_out, sizeof(s_out));
    cli_remote_mode_ended();
    cli_servers_problems_end();
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0u, errors, "no error of the far server came to the near problems");
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_problems[] = {
    "test_a_files_next_report_replaces_it_at_the_end_and_one_with_none_takes_it_out",
    "test_a_press_on_a_files_row_closes_its_rows_and_one_on_a_diagnostic_names_its_place",
    "test_a_report_shows_at_the_next_step_worst_first_with_each_message_cut_to_its_first_line",
    "test_threads_publishing_while_a_reader_steps_and_reads_every_row_leave_each_files_last_report", NULL};
static const char *const s_fixture_ssh[] = {
    "test_in_the_remote_mode_the_far_server_of_a_far_file_reports_its_errors_to_the_near_problems", NULL};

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
    if (fixture_holds(s_fixture_problems))
    {
        problems_set_up();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_problems))
    {
        problems_tear_down();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_tear_down();
    }
}
