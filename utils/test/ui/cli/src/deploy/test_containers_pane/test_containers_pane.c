// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_containers_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/containers_pane.c
//
// The pane's job runs on the case's thread, and a stand-in for the tool gives it the output of docker or kubectl.
// Stand-ins also take the act on a container, the variable's words, the menus and the wakes. The JSON, the ring of the
// reports and the cells stay the tree's own
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/deploy/containers.h"
#include "ui/cli/src/deploy/containers_internal.h"
#include "ui/cli/src/deploy/containers_pane.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls of the parts, each a word after a space
static char s_calls[2048];
// whether each stand-in below calls the tree's own part, for the cases that run a fake tool through the real ring
static int s_tree_own;

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// What the tool writes, whether it runs, and whether an act on a container works
static const char *s_tool_out;
static int s_tool_runs;
static int s_act_works;

static int tool_given(const CliContainersVariableCtx *args)
{
    if (s_tree_own)
    {
        return cli_containers_variable_internal.tool(args);
    }
    called(args->program);
    if (!s_tool_runs)
    {
        mmgr_line_put(args->err_msg, "no such program");
        return 0;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_tool_out);
    char *const out = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_runs_owner);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = s_tool_out, .bytes = size + 1ULL});
    args->run_result->out = out;
    args->run_result->out_size = size;
    return 1;
}

static int act_given(const CliContainersCfg *args)
{
    if (s_tree_own)
    {
        return cli_containers.act(args);
    }
    called(args->act);
    if (!s_act_works)
    {
        mmgr_line_put(args->err_msg, "the container refused");
    }
    return s_act_works;
}

// whether the jobs' ring starts a thread for a job, which the case runs itself, and the job that it holds
static int s_threads;
static Thread *s_pending;

static int job_start_given(const ThreadCtx *args)
{
    if (s_tree_own)
    {
        return thread_internal.job_start(args);
    }
    if (s_threads)
    {
        s_pending = args->thread;
    }
    return s_threads;
}

static void job_waited_given(const ThreadCtx *args)
{
    if (s_tree_own)
    {
        thread_internal.job_waited(args);
    }
}

// whether the pool closed before a job began
static int s_pool_closed;

static int pass_entered_given(PlatformPoolPass *pass)
{
    return !s_pool_closed && platform_pool_pass_entered(pass);
}

// The words that the variable of a tool names, EMBED_NULL for none, and their count
static const char *const *s_variable_words;
static unsigned int s_variable_count;

static int program_words_given(const RunnerVariableCfg *args)
{
    if (s_tree_own)
    {
        return runner_variable.program_words(args);
    }
    for (unsigned int at = 0u; at < s_variable_count; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
                   .word_text = s_variable_words[at]);
    }
    return s_variable_words != EMBED_NULL;
}

// The menu's items, each its command and its words after a space
static char s_menu[2048];

static void menu_begin_given(void)
{
    if (s_tree_own)
    {
        menus_own_begin();
    }
    s_menu[0] = '\0';
}

static int menu_named_given(const MenusCfg *args)
{
    if (s_tree_own)
    {
        return menus_own_named(args);
    }
    VerbaLinea line = {s_menu, EMBED_SIZEOF(s_menu), CLI_UNITY_LENGTH(s_menu)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->command);
    mmgr_line_ch(&line, '=');
    mmgr_line_put(&line, args->item_args);
    (void)mmgr_line_finish(&line);
    return 1;
}

static void menu_line_given(void)
{
    if (s_tree_own)
    {
        menus_own_line();
        return;
    }
    VerbaLinea line = {s_menu, EMBED_SIZEOF(s_menu), CLI_UNITY_LENGTH(s_menu)};
    mmgr_line_put(&line, " |");
    (void)mmgr_line_finish(&line);
}

// what another thread does at a wait for the room of the ring, in place of the sleep
static void (*s_at_wait)(void);

static void wait_seen_given(const WakeCtx *args)
{
    if (s_tree_own)
    {
        wake_internal.wake_wait_seen(args);
        return;
    }
    called("waited");
    TEST_ASSERT_NOT_NULL_MESSAGE(s_at_wait, "a wait with no other thread to end it");
    s_at_wait();
}

// the count of wakes of the view's thread
static unsigned int s_woken;

static void woken(void)
{
    s_woken += 1u;
}

// whether the pool refuses the cells of a tree of JSON, as another thread filled it
static int s_json_refused;

static unsigned int json_alloc_given(const JsonTreeTextSizeErrMsgCfg *args)
{
    if (s_json_refused)
    {
        mmgr_line_put(args->err_msg, "the pool is full");
        return JSON_NONE;
    }
    return json_tree_json_alloc(args);
}

static const JsonTreeTextSizeErrMsgNs s_test_json = {.json_alloc = json_alloc_given};
static const CliContainersVariableNs s_test_tool = {.tool = tool_given};
static const CliContainersNs s_test_containers = {.act = act_given};
static const ThreadNs s_test_thread = {.job_start = job_start_given, .job_waited = job_waited_given};
static const RunnerVariableNs s_test_variable = {.program_words = program_words_given};
static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_seen_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each movable cell of `s_movable_refused` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_movable_refused;

static const CarcerMovableEntry *movable_refused(embed_word size, const CellOwner *owner)
{
    return ((s_movable_refused != 0u) && (size == s_movable_refused)) ? EMBED_NULL
                                                                      : pool_guard()->movable_buf_alloc(size, owner);
}

// the source compiled here, with the test's tool, act, threads, pool pass, variable, menus, wakes and guard
#define g_platform_guard s_test_guard
#define cli_containers_variable_internal s_test_tool
#define cli_containers s_test_containers
#define thread_internal s_test_thread
#define platform_pool_pass_entered pass_entered_given
#define runner_variable s_test_variable
#define menus_own_begin menu_begin_given
#define menus_own_named menu_named_given
#define menus_own_line menu_line_given
#define wake_internal s_test_wake
#define json_tree_text_size_err_msg s_test_json
#include "ui/cli/src/deploy/containers_pane.c"
#undef json_tree_text_size_err_msg
#undef g_platform_guard
#undef cli_containers_variable_internal
#undef cli_containers
#undef thread_internal
#undef platform_pool_pass_entered
#undef runner_variable
#undef menus_own_begin
#undef menus_own_named
#undef menus_own_line
#undef wake_internal

// the status line of the pane, ended
static const char *status_read(void)
{
    static char text[PANE_STATUS + 1u];
    CliContainersPaneStatus status;
    cli_containers_pane_status(&(CliContainersPaneCfg){.status_out = &status});
    memor.cpy(&(MemoriaCfg){.dst = text, .src = status.text, .bytes = status.length});
    text[status.length] = '\0';
    return text;
}

// whether the status line holds `text`
static int status_holds(const char *text)
{
    const char *const status = status_read();
    return cellul.find(&(CatenaFinitaCfg){
               .src = status, .cap = PANE_STATUS, .other = text, .other_cap = CLI_UNITY_LENGTH(text) + 1u}) !=
           EMBED_NULL;
}

// the row `at` of the pane into `row`: what the read answers
static int row_read(unsigned int at, CliContainersPaneRow *row)
{
    return cli_containers_pane_row(&(CliContainersPaneCfg){.at = at, .row = row});
}

// a read of the pane over the tool's output `out`, run and stepped: the rows that it holds
static unsigned int read_over(const char *out)
{
    s_tool_out = out;
    TEST_ASSERT_TRUE(cli_containers_pane_read(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    return s_pane.taken.count;
}

// a line of docker's list with the names, the image, the status and the state given, EMBED_NULL for a member left out
static const char *docker_line(const char *names, const char *image, const char *status, const char *state)
{
    static char line[1024];
    VerbaLinea text = {line, EMBED_SIZEOF(line), 0ULL};
    const char *const keys[4] = {"Names", "Image", "Status", "State"};
    const char *const values[4] = {names, image, status, state};
    mmgr_line_ch(&text, '{');
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (values[at] != EMBED_NULL)
        {
            mmgr_line_put(&text, (text.at > 1ULL) ? ",\"" : "\"");
            mmgr_line_put(&text, keys[at]);
            mmgr_line_put(&text, "\":\"");
            mmgr_line_put(&text, values[at]);
            mmgr_line_ch(&text, '"');
        }
    }
    mmgr_line_ch(&text, '}');
    (void)mmgr_line_finish(&text);
    return line;
}

// a text of `count` bytes of `byte`
static const char *long_text(unsigned int count, char byte)
{
    static char text[2][512];
    static unsigned int turn;
    turn ^= 1u;
    memor.set(&(MemoriaCfg){.dst = text[turn], .val = byte, .bytes = count});
    text[turn][count] = '\0';
    return text[turn];
}

// the job that the ring holds, run on the case's thread
static void pending_run(void)
{
    TEST_ASSERT_NOT_NULL(s_pending);
    s_pending->run(s_pending->context);
    s_pending = EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.movable_buf_alloc = movable_refused;
    s_movable_refused = 0u;
    s_calls[0] = '\0';
    s_tree_own = 0;
    s_tool_out = "";
    s_tool_runs = 1;
    s_act_works = 1;
    s_threads = 0;
    s_pending = EMBED_NULL;
    s_pool_closed = 0;
    s_json_refused = 0;
    s_variable_words = EMBED_NULL;
    s_variable_count = 0u;
    s_menu[0] = '\0';
    s_at_wait = EMBED_NULL;
    s_woken = 0u;
    cli_containers_pane_begin(&(CliContainersPaneCfg){.woken = woken});
}

void tearDown(void)
{
    const CarcerMovableEntry *cell = EMBED_NULL;
    while (pane_report_taken(&cell))
    {
        (void)pool_guard()->movable_buf_release(cell, g_containers_pane_owner);
    }
    (void)pool_guard()->movable_buf_release(s_pane.list, g_containers_pane_owner);
    memor.set(&(MemoriaCfg){.dst = &s_pane, .val = 0, .bytes = EMBED_SIZEOF(s_pane)});
    cli_unity_pool_emptied();
}

// ---- the list of docker ----

void test_the_first_look_reads_docker_s_list_and_counts_what_runs(void)
{
    static char out[4096];
    VerbaLinea text = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&text, docker_line("web", "nginx", "Up 2 hours", "running"));
    mmgr_line_put(&text, "\r\n\n");
    mmgr_line_put(&text, docker_line("db", "postgres", "Exited (0)", "exited"));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, docker_line("old", "busybox", "Up 1 minute", EMBED_NULL));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, docker_line("gone", "busybox", "Exited (1)", EMBED_NULL));
    (void)mmgr_line_finish(&text);
    s_tool_out = out;
    TEST_ASSERT_EQUAL_UINT(0u, cli_containers_pane_rows(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_STRING(" docker", s_calls);
    TEST_ASSERT_EQUAL_UINT(1u, s_woken);
    TEST_ASSERT_TRUE(status_holds(command_line_message("containers-pane.reading-docker-s-containers")));
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_UINT(4u, cli_containers_pane_rows(&(CliContainersPaneCfg){0}));
    CliContainersPaneRow row;
    static const int running[4] = {1, 0, 1, 0};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_TRUE(row_read(at, &row));
        TEST_ASSERT_EQUAL_INT(running[at], row.running);
    }
    TEST_ASSERT_EQUAL_STRING("web", (row_read(0u, &row), row.text));
    TEST_ASSERT_EQUAL_STRING("nginx", row.second);
    TEST_ASSERT_FALSE(row_read(4u, &row));
    TEST_ASSERT_FALSE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
}

void test_lines_that_break_docker_s_form_are_dropped_and_counted(void)
{
    static char out[8192];
    VerbaLinea text = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&text, docker_line("web", "nginx", "Up", "running"));
    mmgr_line_put(&text, "\nnot json\n[1]\n");
    mmgr_line_put(&text, docker_line("", "nginx", "Up", "running"));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, "{\"Names\":5}\n");
    mmgr_line_put(&text, docker_line(long_text(CLI_CONTAINERS_TEXT, 'n'), "nginx", "Up", "running"));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, docker_line("a", long_text(CLI_CONTAINERS_TEXT, 'i'), "Up", "running"));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, docker_line("a", "i", long_text(CLI_CONTAINERS_TEXT, 's'), "running"));
    mmgr_line_ch(&text, '\n');
    mmgr_line_put(&text, docker_line("a", "i", "Up", long_text(CLI_CONTAINERS_TEXT, 'r')));
    (void)mmgr_line_finish(&text);
    TEST_ASSERT_EQUAL_UINT(1u, read_over(out));
    TEST_ASSERT_EQUAL_UINT(8u, s_pane.taken.refused);
    TEST_ASSERT_FALSE(s_pane.failed);
}

void test_the_status_line_counts_one_container_or_none(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, read_over(docker_line("web", "nginx", "Up", "running")));
    const char *const status = status_read();
    TEST_ASSERT_NOT_EQUAL(0, status[0]);
    TEST_ASSERT_EQUAL_UINT(0u, read_over(""));
    CliContainersPaneRow row;
    TEST_ASSERT_EQUAL_UINT(1u, cli_containers_pane_rows(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_TRUE(row_read(0u, &row));
    TEST_ASSERT_EQUAL_UINT(CLI_CONTAINERS_ROW_NOTICE, row.type);
    TEST_ASSERT_EQUAL_STRING(command_line_message("containers-pane.no-containers"), row.text);
    TEST_ASSERT_FALSE(row_read(1u, &row));
}

void test_a_read_with_no_cell_or_no_tool_fails_on_the_status_line(void)
{
    // the cell of one row after the report
    s_movable_refused = PANE_ROW_AT(1u);
    TEST_ASSERT_EQUAL_UINT(0u, read_over(docker_line("web", "nginx", "Up", "running")));
    TEST_ASSERT_TRUE(s_pane.failed);
    s_movable_refused = 0u;
    s_tool_runs = 0;
    TEST_ASSERT_EQUAL_UINT(0u, read_over(""));
    TEST_ASSERT_TRUE(status_holds("no such program"));
    CliContainersPaneRow row;
    TEST_ASSERT_EQUAL_UINT(0u, cli_containers_pane_rows(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_FALSE(row_read(0u, &row));
}

void test_a_report_with_no_cell_says_the_pool_had_no_room(void)
{
    s_tool_runs = 0;
    s_movable_refused = EMBED_SIZEOF(ContainersReport);
    TEST_ASSERT_EQUAL_UINT(0u, read_over(""));
    TEST_ASSERT_TRUE(status_holds(command_line_message("containers-pane.pool-no-room-list")));
}

// ---- the acts ----

void test_an_act_runs_on_its_container_and_then_reads_the_list(void)
{
    s_threads = 1;
    s_tool_out = docker_line("web", "nginx", "Up", "running");
    TEST_ASSERT_TRUE(cli_containers_pane_act(&(CliContainersPaneCfg){.name = "web", .act = "stop"}));
    TEST_ASSERT_TRUE(status_holds("docker stop web"));
    TEST_ASSERT_FALSE(cli_containers_pane_read(&(CliContainersPaneCfg){0}));
    cli_containers_pane_waited(&(CliContainersPaneCfg){0});
    pending_run();
    TEST_ASSERT_EQUAL_STRING(" stop docker", s_calls);
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_UINT(1u, s_pane.taken.count);
    cli_containers_pane_waited(&(CliContainersPaneCfg){0});
}

void test_an_act_that_fails_keeps_the_last_list_and_says_why(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, read_over(docker_line("web", "nginx", "Up", "running")));
    s_act_works = 0;
    TEST_ASSERT_TRUE(cli_containers_pane_act(&(CliContainersPaneCfg){.name = "web", .act = "start"}));
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_UINT(1u, s_pane.taken.count);
    TEST_ASSERT_TRUE(status_holds("the container refused"));
    TEST_ASSERT_EQUAL_UINT(1u, cli_containers_pane_rows(&(CliContainersPaneCfg){0}));
}

void test_an_act_on_a_name_past_its_room_does_not_start(void)
{
    TEST_ASSERT_FALSE(
        cli_containers_pane_act(&(CliContainersPaneCfg){.name = long_text(CLI_CONTAINERS_TEXT, 'n'), .act = "stop"}));
}

void test_a_read_whose_json_finds_no_cell_drops_each_line_or_fails(void)
{
    s_json_refused = 1;
    TEST_ASSERT_EQUAL_UINT(0u, read_over(docker_line("web", "nginx", "Up", "running")));
    TEST_ASSERT_EQUAL_UINT(1u, s_pane.taken.refused);
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_TRUE(s_pane.failed);
}

void test_a_list_with_a_job_out_shows_no_notice(void)
{
    s_threads = 1;
    TEST_ASSERT_TRUE(cli_containers_pane_read(&(CliContainersPaneCfg){0}));
    CliContainersPaneRow row;
    TEST_ASSERT_FALSE(row_read(0u, &row));
    pending_run();
}

void test_a_job_after_the_pool_closed_pushes_nothing(void)
{
    s_pool_closed = 1;
    TEST_ASSERT_TRUE(cli_containers_pane_read(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_FALSE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// ---- the pods ----

// a pod of kubectl's list
#define TEST_POD(space_, name_, phase_, containers_)                                                                   \
    "{\"metadata\":{\"namespace\":\"" space_ "\",\"name\":\"" name_ "\"},\"status\":{\"phase\":\"" phase_              \
    "\"},\"spec\":{\"containers\":[" containers_ "]}}"

void test_the_kind_of_pods_reads_the_cluster_s_pods_with_their_containers(void)
{
    s_tool_out = "{\"items\":[" TEST_POD("ns", "web", "Running", "{\"name\":\"app\"},{\"name\":\"side\"}") "," TEST_POD(
        "ns", "job", "Succeeded", "") ",{\"metadata\":{\"name\":\"bare\"}}]}";
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    TEST_ASSERT_TRUE(status_holds(command_line_message("containers-pane.reading-cluster-s-pods")));
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_STRING(" kubectl", s_calls);
    TEST_ASSERT_EQUAL_UINT(3u, s_pane.taken.count);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(row_read(0u, &row));
    TEST_ASSERT_EQUAL_STRING("ns/web", row.text);
    TEST_ASSERT_EQUAL_STRING("app, side", row.second);
    TEST_ASSERT_EQUAL_STRING("app", row.container);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_TRUE(row_read(2u, &row));
    TEST_ASSERT_EQUAL_STRING("/bare", row.text);
    TEST_ASSERT_EQUAL_STRING("", row.second);
}

void test_pods_that_break_their_form_are_dropped_and_counted(void)
{
    static char out[8192];
    VerbaLinea text = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&text, "{\"items\":[" TEST_POD("ns", "", "Running", "") ",");
    mmgr_line_put(&text, "{\"metadata\":{\"namespace\":\"");
    mmgr_line_put(&text, long_text(CLI_CONTAINERS_TEXT, 's'));
    mmgr_line_put(&text, "\",\"name\":\"a\"}},{\"metadata\":{\"name\":\"");
    mmgr_line_put(&text, long_text(CLI_CONTAINERS_TEXT, 'n'));
    mmgr_line_put(&text, "\"}},{\"metadata\":{\"name\":\"a\"},\"status\":{\"phase\":\"");
    mmgr_line_put(&text, long_text(CLI_CONTAINERS_TEXT, 'p'));
    mmgr_line_put(&text, "\"}},{\"metadata\":{\"name\":\"a\"},\"spec\":{\"containers\":[{\"name\":\"");
    mmgr_line_put(&text, long_text(CLI_CONTAINERS_TEXT, 'c'));
    // a namespace and a name that each fit, whose join passes its room
    mmgr_line_put(&text, "\"}]}},{\"metadata\":{\"namespace\":\"");
    mmgr_line_put(&text, long_text(100u, 's'));
    mmgr_line_put(&text, "\",\"name\":\"");
    mmgr_line_put(&text, long_text(100u, 'n'));
    // containers whose list passes its room
    mmgr_line_put(&text, "\"}},{\"metadata\":{\"name\":\"a\"},\"spec\":{\"containers\":[");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_put(&text, (at > 0u) ? ",{\"name\":\"" : "{\"name\":\"");
        mmgr_line_put(&text, long_text(60u, 'k'));
        mmgr_line_put(&text, "\"}");
    }
    mmgr_line_put(&text, "]}}]}");
    (void)mmgr_line_finish(&text);
    s_tool_out = out;
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_UINT(0u, s_pane.taken.count);
    TEST_ASSERT_EQUAL_UINT(7u, s_pane.taken.refused);
    TEST_ASSERT_TRUE(status_holds("7"));
}

void test_a_text_that_is_no_list_of_pods_fails_and_says_why(void)
{
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_TRUE(s_pane.failed);
    TEST_ASSERT_EQUAL_UINT(0u, read_over("{\"items\":5}"));
    TEST_ASSERT_TRUE(status_holds(command_line_message("containers-pane.kubectl-wrote-no-list")));
    s_movable_refused = PANE_ROW_AT(0u);
    TEST_ASSERT_EQUAL_UINT(0u, read_over("{\"items\":[]}"));
    TEST_ASSERT_TRUE(s_pane.failed);
    CliContainersPaneRow row;
    TEST_ASSERT_FALSE(row_read(0u, &row));
}

void test_a_kind_set_while_a_job_is_out_reads_the_new_kind_once_the_job_ends(void)
{
    s_threads = 1;
    TEST_ASSERT_TRUE(cli_containers_pane_read(&(CliContainersPaneCfg){0}));
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    pending_run();
    s_tool_out = "{\"items\":[]}";
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    // the step starts the read of pods, which the case runs
    pending_run();
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_EQUAL_STRING(" docker kubectl", s_calls);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(row_read(0u, &row));
    TEST_ASSERT_EQUAL_STRING(command_line_message("containers-pane.no-pods"), row.text);
    // an act on a pod says kubectl on the status line
    TEST_ASSERT_TRUE(cli_containers_pane_act(&(CliContainersPaneCfg){.name = "ns/web", .act = "restart"}));
    TEST_ASSERT_TRUE(status_holds("kubectl restart ns/web"));
    pending_run();
}

// the step pops the ring as the job waits for room
static void ring_popped(void)
{
    s_at_wait = EMBED_NULL;
    const CarcerMovableEntry *cell = EMBED_NULL;
    TEST_ASSERT_TRUE(pane_report_taken(&cell));
}

void test_a_report_waits_for_room_on_the_ring(void)
{
    static ContainersRun runs[(1u << PANE_REPORTS_SHIFT) + 1u];
    for (unsigned int at = 0u; at < (1u << PANE_REPORTS_SHIFT); at += 1u)
    {
        pane_report_pushed(&(ContainersPaneCtx){.run = &runs[at]});
    }
    s_at_wait = ring_popped;
    pane_report_pushed(&(ContainersPaneCtx){.run = &runs[1u << PANE_REPORTS_SHIFT]});
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
}

void test_a_report_with_no_view_to_wake_wakes_none(void)
{
    s_pane.woken = EMBED_NULL;
    static ContainersRun run;
    pane_report_pushed(&(ContainersPaneCtx){.run = &run});
    TEST_ASSERT_EQUAL_UINT(0u, s_woken);
}

// ---- the command lines ----

// the line of `words` for the tool of `kind`: what the call answers, the line into `line`
static int line_of(unsigned int kind, const char *const *words, unsigned int count, CliContainersLine *line)
{
    return cli_containers_pane_line(
        &(CliContainersPaneCfg){.kind = kind, .words = words, .count = count, .line_out = line});
}

void test_a_line_starts_with_the_tool_or_the_words_of_its_variable(void)
{
    static CliContainersLine line;
    TEST_ASSERT_TRUE(line_of(CLI_CONTAINERS_DOCKER, (const char *const[]){"ps"}, 1u, &line));
    TEST_ASSERT_EQUAL_UINT(2u, line.count);
    TEST_ASSERT_EQUAL_STRING("docker", line.word[0]);
    TEST_ASSERT_EQUAL_STRING("ps", line.word[1]);
    TEST_ASSERT_NULL(line.word[2]);
    s_variable_words = (const char *const[]){"podman", "--remote"};
    s_variable_count = 2u;
    TEST_ASSERT_TRUE(line_of(CLI_CONTAINERS_PODS, EMBED_NULL, 0u, &line));
    TEST_ASSERT_EQUAL_STRING("podman", line.word[0]);
    TEST_ASSERT_EQUAL_UINT(2u, line.count);
}

void test_a_line_past_its_words_or_its_bytes_is_refused(void)
{
    static CliContainersLine line;
    static const char *words[CLI_CONTAINERS_WORDS + 1u];
    for (unsigned int at = 0u; at <= CLI_CONTAINERS_WORDS; at += 1u)
    {
        words[at] = "w";
    }
    TEST_ASSERT_FALSE(line_of(CLI_CONTAINERS_DOCKER, words, CLI_CONTAINERS_WORDS, &line));
    static const char *big[8];
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        big[at] = long_text(400u, 'b');
    }
    TEST_ASSERT_FALSE(line_of(CLI_CONTAINERS_DOCKER, big, 8u, &line));
    static const char *many[1u << 12u];
    for (unsigned int at = 0u; at < (1u << 12u); at += 1u)
    {
        many[at] = long_text(100u, 'm');
    }
    TEST_ASSERT_FALSE(line_of(CLI_CONTAINERS_DOCKER, many, 1u << 12u, &line));
}

// the command of `act` on the words given: what the call answers, the line into s_line
static CliContainersLine s_line;

static int command_of(const char *act, const char *const *words, unsigned int count)
{
    return cli_containers_pane_command(
        &(CliContainersPaneCfg){.act = act, .words = words, .count = count, .line_out = &s_line});
}

// the words of s_line joined by spaces
static const char *line_text(void)
{
    static char text[1024];
    VerbaLinea joined = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int at = 0u; at < s_line.count; at += 1u)
    {
        mmgr_line_put(&joined, (at > 0u) ? " " : "");
        mmgr_line_put(&joined, s_line.word[at]);
    }
    (void)mmgr_line_finish(&joined);
    return text;
}

void test_a_container_s_logs_terminal_and_run_make_docker_s_lines(void)
{
    TEST_ASSERT_TRUE(command_of("logs", (const char *const[]){"web"}, 1u));
    TEST_ASSERT_EQUAL_STRING("docker logs -f --tail 500 web", line_text());
    TEST_ASSERT_TRUE(command_of("terminal", (const char *const[]){"web"}, 1u));
    TEST_ASSERT_EQUAL_STRING("docker exec -it web sh", line_text());
    TEST_ASSERT_TRUE(command_of("run", (const char *const[]){"web", "ls", "-l"}, 3u));
    TEST_ASSERT_EQUAL_STRING("docker exec -it web ls -l", line_text());
}

void test_a_pod_s_logs_and_terminal_make_kubectl_s_lines(void)
{
    TEST_ASSERT_TRUE(command_of("logs", (const char *const[]){"ns/web", "app"}, 2u));
    TEST_ASSERT_EQUAL_STRING("kubectl logs -f --tail=500 -n ns web -c app", line_text());
    TEST_ASSERT_TRUE(command_of("terminal", (const char *const[]){"ns/web", ""}, 2u));
    TEST_ASSERT_EQUAL_STRING("kubectl exec -it -n ns web -- sh", line_text());
    TEST_ASSERT_TRUE(command_of("terminal", (const char *const[]){"ns/web"}, 1u));
}

void test_a_command_that_breaks_its_form_makes_no_line(void)
{
    TEST_ASSERT_FALSE(command_of("logs", EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(command_of("open", (const char *const[]){"web"}, 1u));
    TEST_ASSERT_FALSE(command_of("run", (const char *const[]){"ns/web", "ls"}, 2u));
    TEST_ASSERT_FALSE(command_of("run", (const char *const[]){"web"}, 1u));
    TEST_ASSERT_FALSE(command_of("logs", (const char *const[]){"/web"}, 1u));
    TEST_ASSERT_FALSE(command_of("logs", (const char *const[]){"ns/"}, 1u));
    static const char *words[CLI_CONTAINERS_WORDS];
    for (unsigned int at = 0u; at < CLI_CONTAINERS_WORDS; at += 1u)
    {
        words[at] = "w";
    }
    TEST_ASSERT_FALSE(command_of("run", words, CLI_CONTAINERS_WORDS));
}

// ---- the menus ----

void test_a_running_container_s_menu_offers_its_stop_and_restart(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, read_over(docker_line("web", "nginx", "Up", "running")));
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_STRING(" container-logs=web container-terminal=web container-run=web container-open=web |"
                             " container-stop=web container-restart=web | containers-read= containers-type=pods",
                             s_menu);
    TEST_ASSERT_EQUAL_UINT(1u, read_over(docker_line("db", "pg", "Exited", "exited")));
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 0u}));
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = s_menu, .cap = EMBED_SIZEOF(s_menu), .other = "container-start=db", .other_cap = 19u}) !=
        EMBED_NULL);
}

void test_a_pod_s_menu_names_its_first_container(void)
{
    s_tool_out = "{\"items\":[" TEST_POD("ns", "web", "Running", "{\"name\":\"app\"}") "," TEST_POD("ns", "bare",
                                                                                                    "Running", "") "]}";
    cli_containers_pane_kind_set(&(CliContainersPaneCfg){.kind = CLI_CONTAINERS_PODS});
    TEST_ASSERT_TRUE(cli_containers_pane_step(&(CliContainersPaneCfg){0}));
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_STRING(" container-logs=ns/web\tapp container-terminal=ns/web\tapp | containers-read="
                             " containers-type=docker",
                             s_menu);
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 1u}));
    TEST_ASSERT_EQUAL_STRING(" container-logs=ns/bare container-terminal=ns/bare | containers-read="
                             " containers-type=docker",
                             s_menu);
}

void test_the_menu_of_no_item_offers_the_read_and_the_kind(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, read_over(""));
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_STRING(" containers-read= containers-type=pods", s_menu);
    TEST_ASSERT_TRUE(cli_containers_pane_menu(&(CliContainersPaneCfg){.at = 5u}));
    TEST_ASSERT_EQUAL_STRING(" containers-read= containers-type=pods", s_menu);
}

// ---- the cases of the first suite of containers_pane.c ----
//
// The pane's list read on its thread from a fake docker and a fake kubectl, one Python file that the case
// writes. ORIOR_DOCKER and ORIOR_KUBECTL name it with its kind, and the stand-ins call the tree's own parts

static char s_root[PATH_MAX_LEN];

// The fake tool. Its first word is its kind. docker's ps writes a JSON object a line. A start of db writes started.txt,
// and db runs while it is there. An act on `missing` fails. kubectl's get writes one object with its pods in `items`
static const char s_fake[] =
    "import os, sys\n"
    "here = os.path.dirname(os.path.abspath(__file__))\n"
    "started = os.path.join(here, 'started.txt')\n"
    "kind, words = sys.argv[1], sys.argv[2:]\n"
    "long = 'x' * 200\n"
    "if kind == 'docker' and words[0] == 'ps':\n"
    "    print('{\"Names\":\"web\",\"Image\":\"nginx:1\",\"State\":\"running\",\"Status\":\"Up 2 hours\"}')\n"
    "    if os.path.exists(started):\n"
    "        print('{\"Names\":\"db\",\"Image\":\"postgres:16\",\"State\":\"running\",\"Status\":\"Up 1 second\"}')\n"
    "    else:\n"
    "        print('{\"Names\":\"db\",\"Image\":\"postgres:16\",\"State\":\"exited\",\"Status\":\"Exited (0) 3 "
    "minutes ago\"}')\n"
    "    print('{\"Names\":\"' + long + '\",\"Image\":\"a\",\"State\":\"running\",\"Status\":\"Up\"}')\n"
    "elif kind == 'docker':\n"
    "    if words[1] == 'missing':\n"
    "        sys.stderr.write('Error response from daemon: No such container: missing\\n')\n"
    "        sys.exit(1)\n"
    "    if words[0] == 'start' and words[1] == 'db':\n"
    "        open(started, 'w').write('db')\n"
    "else:\n"
    "    print('{\"items\":[{\"metadata\":{\"name\":\"web-7f\",\"namespace\":\"shop\"},\"spec\":{\"containers\":"
    "[{\"name\":\"web\"},{\"name\":\"proxy\"}]},\"status\":{\"phase\":\"Running\"}},{\"metadata\":{\"name\":"
    "\"job-1\",\"namespace\":\"batch\"},\"spec\":{\"containers\":[{\"name\":\"run\"}]},\"status\":{\"phase\":"
    "\"Succeeded\"}}]}')\n";

// The variable's text that runs the fake as `kind`: the Python of ORIOR_TEST_PYTHON, then the fake and the kind, each
// path in single quotes. Unity ignores the test where ORIOR_TEST_PYTHON names no Python
static void fake_line(char *text, unsigned long long capacity, const char *kind)
{
    char python[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_PYTHON",
                    .value_out = python, .capacity = EMBED_SIZEOF(python)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_TEST_PYTHON names no Python to run the fake tool");
    }
    VerbaLinea line = {text, capacity, 0ULL};
    mmgr_line_ch(&line, '\'');
    mmgr_line_put(&line, python);
    mmgr_line_put(&line, "' -I '");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/fake.py' ");
    mmgr_line_put(&line, kind);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
}

// the fake written, and ORIOR_DOCKER and ORIOR_KUBECTL set to run it with its kind
static void fake_named(void)
{
    s_tree_own = 1;
    cli_unity_folder("containers_pane_tree", s_root);
    cli_unity_file(s_root, "fake.py", s_fake);
    static char s_docker[(2u * PATH_MAX_LEN) + 64u];
    static char s_kubectl[(2u * PATH_MAX_LEN) + 64u];
    fake_line(s_docker, EMBED_SIZEOF(s_docker), "docker");
    fake_line(s_kubectl, EMBED_SIZEOF(s_kubectl), "kubectl");
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_DOCKER", .value = s_docker));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_KUBECTL", .value = s_kubectl));
}

// 1 where the menu's own rows hold the command `command` with the args `words`
static int own_has(const char *command, const char *words)
{
    for (unsigned int at = 0u; at < menus_own_count(); at += 1u)
    {
        CommandLineItem row;
        if (menus_own_read(&(MenusCfg){.at = at, .item = &row}) && (row.command != EMBED_NULL) &&
            (row.args != EMBED_NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.command, .other = command, .cap = 64ULL}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.args, .other = words, .cap = 512ULL}))
        {
            return 1;
        }
    }
    return 0;
}

// the job that is out waited for on its ticket, and its list taken: 1 where the step took it
static int run_taken(void)
{
    EMBED_CALL(cli_containers_pane.waited, CliContainersPaneCfg, .kind = 0u);
    return EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u);
}

// the pane's status line, ignored where the system has no python to run the fake
static CliContainersPaneStatus status_taken(void)
{
    CliContainersPaneStatus status;
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &status);
    if (status.failed && cellul.starts(&(CatenaFinitaCfg){
                             .src = status.text, .other = "python is not found", .cap = status.length + 1ULL}))
    {
        TEST_IGNORE_MESSAGE("the system has no python to run the fake tool");
    }
    return status;
}

// the pane begun on Docker, and its first list read through the first look at its rows
static void docker_read(void)
{
    fake_named();
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = EMBED_NULL);
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_DOCKER);
    TEST_ASSERT_TRUE(run_taken());
}

void test_docker_lists_each_container_with_its_image_status_and_run(void)
{
    docker_read();
    const CliContainersPaneStatus status = status_taken();
    TEST_ASSERT_FALSE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Docker: 2 containers, 1 running, 1 dropped (text too long)", status.text);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_containers_pane.rows, CliContainersPaneCfg, .kind = 0u));
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_CONTAINERS_ROW_ITEM, row.type);
    TEST_ASSERT_EQUAL_STRING("web", row.text);
    TEST_ASSERT_EQUAL_STRING("nginx:1", row.second);
    TEST_ASSERT_EQUAL_STRING("Up 2 hours", row.third);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("db", row.text);
    TEST_ASSERT_FALSE(row.running);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 2u, .row = &row));
}

void test_kubectl_lists_each_pod_with_its_containers_and_phase(void)
{
    docker_read();
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_PODS);
    TEST_ASSERT_TRUE(run_taken());
    const CliContainersPaneStatus status = status_taken();
    TEST_ASSERT_EQUAL_STRING("Kubernetes: 2 pods, 1 running", status.text);
    TEST_ASSERT_EQUAL_UINT(CLI_CONTAINERS_PODS, status.kind);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("shop/web-7f", row.text);
    TEST_ASSERT_EQUAL_STRING("web, proxy", row.second);
    TEST_ASSERT_EQUAL_STRING("Running", row.third);
    TEST_ASSERT_EQUAL_STRING("web", row.container);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("batch/job-1", row.text);
    TEST_ASSERT_FALSE(row.running);
}

void test_a_start_runs_before_the_list_comes_again(void)
{
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .name = "db", .act = "start"));
    CliContainersPaneStatus status;
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &status);
    TEST_ASSERT_TRUE(status.running);
    TEST_ASSERT_EQUAL_STRING("docker start db", status.text);
    // a second run waits for the first to end
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u));
    TEST_ASSERT_TRUE(run_taken());
    status = status_taken();
    TEST_ASSERT_FALSE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Docker: 2 containers, 2 running, 1 dropped (text too long)", status.text);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("db", row.text);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_EQUAL_STRING("Up 1 second", row.third);
}

void test_an_act_that_fails_keeps_the_list_and_tells_why(void)
{
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .name = "missing", .act = "stop"));
    TEST_ASSERT_TRUE(run_taken());
    const CliContainersPaneStatus status = status_taken();
    TEST_ASSERT_TRUE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Error response from daemon: No such container: missing", status.text);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_containers_pane.rows, CliContainersPaneCfg, .kind = 0u));
}

void test_a_row_menu_holds_the_commands_of_its_kind(void)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(own_has("container-stop", "web"));
    TEST_ASSERT_FALSE(own_has("container-start", "web"));
    TEST_ASSERT_TRUE(own_has("containers-type", "pods"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 1u));
    TEST_ASSERT_TRUE(own_has("container-start", "db"));
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_PODS);
    TEST_ASSERT_TRUE(run_taken());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(own_has("container-logs", "shop/web-7f\tweb"));
    TEST_ASSERT_FALSE(own_has("container-run", "shop/web-7f"));
}

void test_the_line_puts_the_variable_words_first(void)
{
    fake_named();
    const char *const words[3] = {"logs", "-f", "web"};
    CliContainersLine line;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.line, CliContainersPaneCfg, .kind = CLI_CONTAINERS_DOCKER,
                                .words = words, .count = 3u, .line_out = &line));
    TEST_ASSERT_EQUAL_UINT(7u, line.count);
    TEST_ASSERT_EQUAL_STRING("-I", line.word[1]);
    TEST_ASSERT_EQUAL_STRING("docker", line.word[3]);
    TEST_ASSERT_EQUAL_STRING("web", line.word[6]);
    TEST_ASSERT_NULL(line.word[7]);
}

// The command line of `act` on `words`, `count` of them, with the words after the fake's 4 in `expected`, ended by
// EMBED_NULL. The fake's fourth word is its kind
static void command_is(const char *act, const char *const *words, unsigned int count, const char *const *expected)
{
    fake_named();
    CliContainersLine line;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = act, .words = words,
                                .count = count, .line_out = &line));
    unsigned int at = 0u;
    while (expected[at] != EMBED_NULL)
    {
        TEST_ASSERT_EQUAL_STRING(expected[at], line.word[4u + at]);
        at += 1u;
    }
    TEST_ASSERT_EQUAL_UINT(4u + at, line.count);
    TEST_ASSERT_NULL(line.word[line.count]);
}

void test_a_containers_logs_follow_its_last_lines_in_docker(void)
{
    const char *const words[1] = {"web"};
    const char *const expected[] = {"logs", "-f", "--tail", "500", "web", EMBED_NULL};
    command_is("logs", words, 1u, expected);
}

void test_a_pods_terminal_runs_a_shell_in_its_namespace_and_container(void)
{
    const char *const words[2] = {"shop/web-7f", "web"};
    const char *const expected[] = {"exec", "-it", "-n", "shop", "web-7f", "-c", "web", "--", "sh", EMBED_NULL};
    command_is("terminal", words, 2u, expected);
}

void test_a_pods_logs_with_no_container_name_none(void)
{
    const char *const words[1] = {"shop/web-7f"};
    const char *const expected[] = {"logs", "-f", "--tail=500", "-n", "shop", "web-7f", EMBED_NULL};
    command_is("logs", words, 1u, expected);
}

void test_a_command_runs_in_a_container_with_its_words_after(void)
{
    const char *const words[3] = {"db", "ls", "/data"};
    const char *const expected[] = {"exec", "-it", "db", "ls", "/data", EMBED_NULL};
    command_is("run", words, 3u, expected);
}

void test_a_command_line_refuses_no_name_a_pods_run_and_an_unknown_act(void)
{
    fake_named();
    CliContainersLine line;
    const char *const pod[2] = {"shop/web-7f", "ls"};
    const char *const bare[1] = {"db"};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "logs", .words = EMBED_NULL,
                                 .count = 0u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "run", .words = pod,
                                 .count = 2u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "run", .words = bare,
                                 .count = 1u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "remove", .words = bare,
                                 .count = 1u, .line_out = &line));
}
