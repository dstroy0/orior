// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sessions.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/comms/sessions.c
//
// Its cases come from the first suite test_sessions.
//
// test_sessions.c: the sessions that one window holds. With none, the list shows none, and the window refuses a send
// or a leave with why. A far end of impero's runs the command as impero, and answers under its name. A session on
// this machine starts no process and runs the command in this process. The window refuses a command that impero cannot
// run, with its errors. Every host answers on a line of its own, and a host that left answers no more.
//
// The window refuses a second command while it gathers the first, and it reports a far end that ended
//
// The source compiles here too, under stand-ins. A far end's loop runs in this process on standard handles of the
// case's own. They read frames that the case wrote, and write the answers into a buffer of the case's. The pool's
// guard refuses the cell that a case names. Every other pipe and cell is the tree's own
#include "includes/program/command_line/command_line_base.h"
#include "ui/cli/src/comms/sessions.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the far end's standard input and output, which no pipe of the system holds
#define RELAY_IN 0xfeed0001ULL
#define RELAY_OUT 0xfeed0002ULL

static unsigned long long relay_input_given(void)
{
    return RELAY_IN;
}

static unsigned long long relay_output_given(void)
{
    return RELAY_OUT;
}

// the frames that the far end reads, how far it read them, and the answers that it wrote
static unsigned char s_relay_in[1u << 17u];
static unsigned long long s_relay_in_size;
static unsigned long long s_relay_in_at;
static unsigned char s_relay_out[1u << 16u];
static unsigned long long s_relay_out_size;

static unsigned long long read_given(const CapacityPipeHandleCtx *args)
{
    if (args->pipe_handle != RELAY_IN)
    {
        return capacity_pipe_handle_internal.spawn_read(args);
    }
    const unsigned long long left = s_relay_in_size - s_relay_in_at;
    const unsigned long long piece = (left < args->capacity) ? left : args->capacity;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_relay_in + s_relay_in_at, .bytes = piece});
    s_relay_in_at += piece;
    return piece;
}

// how long a count of 0 takes to come back, 0 where it comes at once. Bytes that arrive in that time are in no count
static unsigned int s_waiting_late_ms;

static unsigned long long waiting_given(const CapacityPipeHandleCtx *args)
{
    const unsigned long long waiting = capacity_pipe_handle_internal.spawn_waiting(args);
    if ((waiting == 0ULL) && (s_waiting_late_ms != 0u))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = s_waiting_late_ms);
    }
    return waiting;
}

static int write_given(const PipeHandleCtx *args)
{
    if (args->pipe_handle != RELAY_OUT)
    {
        return pipe_handle_internal.spawn_write(args);
    }
    TEST_ASSERT_TRUE(s_relay_out_size + args->size <= EMBED_SIZEOF(s_relay_out));
    memor.cpy(&(MemoriaCfg){.dst = s_relay_out + s_relay_out_size, .src = args->bytes, .bytes = args->size});
    s_relay_out_size += args->size;
    return 1;
}

// the temporary cell at count `s_refused` that the pool refuses, none where 0, and whether it refuses each movable cell
static unsigned int s_refused;
static unsigned int s_taken;
static int s_movable_refused;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    return s_movable_refused ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

// whether the system refuses the start of a far end or of the server, where the case says
static int s_spawn_refused;

static int spawn_piped_given(const WordsErrMsgCtx *args)
{
    if (s_spawn_refused)
    {
        mmgr_line_put(args->err_msg, "no process");
        return 0;
    }
    return words_err_msg_internal.spawn_piped_as(args);
}

static int spawn_given(const WordsErrMsgCtx *args)
{
    if (s_spawn_refused)
    {
        mmgr_line_put(args->err_msg, "no process");
        return 0;
    }
    return words_err_msg_internal.spawn(args);
}

// whether the server's start runs a program that ends at once with a reason, in place of git daemon
static int s_daemon_dies;

// whether the server's start runs a program that never serves and never ends, in place of git daemon
static int s_daemon_hangs;

static int daemon_given(const WordsErrMsgCtx *args)
{
    if (!s_daemon_dies && !s_daemon_hangs)
    {
        return spawn_given(args);
    }
    static const char *const s_dies[4] = {"sh", "-c", "echo no daemon >&2; exit 1", EMBED_NULL};
    static const char *const s_hangs[3] = {"sleep", "60", EMBED_NULL};
    WordsErrMsgCtx dying = *args;
    dying.words = s_daemon_dies ? s_dies : s_hangs;
    return words_err_msg_internal.spawn(&dying);
}

// whether no port is free, where the case says
static int s_ports_refused;

// the port that the server's start takes as free, 0 where the system gives one
static unsigned int s_port_held;

static int port_free_given(const ErrMsgPortCtx *args)
{
    if (s_port_held != 0u)
    {
        *args->port_pointer = s_port_held;
        return 1;
    }
    if (s_ports_refused)
    {
        mmgr_line_put(args->err_msg, "no free port");
        return 0;
    }
    return err_msg_port_internal.port_free(args);
}

static int listening_given(const ErrMsgPortCtx *args)
{
    return err_msg_port_internal.socket_listening(args);
}

// The job of a session on this machine, kept back where the case says, until the case runs it. A job kept back counts
// as started, and its wait does nothing
static int s_jobs_held;
static const Thread *s_held;

static int job_start_given(const ThreadCtx *args)
{
    if (s_jobs_held)
    {
        s_held = args->thread;
        return 1;
    }
    return thread_internal.job_start(args);
}

static void job_waited_given(const ThreadCtx *args)
{
    if (args->thread != s_held)
    {
        thread_internal.job_waited(args);
    }
}

static int thread_start_given(const ThreadCtx *args)
{
    return thread_internal.thread_start(args);
}

// A run of git refused, where the case says, or one that fails with output and no errors
static int s_run_refused;
static int s_run_quiet;

static int run_given(const WordsCtx *args)
{
    if (s_run_refused)
    {
        mmgr_line_put(args->err_msg, "no run");
        return 0;
    }
    if (!s_run_quiet)
    {
        return words_internal.run(args);
    }
    static const char *const s_quiet[4] = {"sh", "-c", "echo quiet; exit 1", EMBED_NULL};
    WordsCtx quiet = *args;
    quiet.words = s_quiet;
    quiet.folder = EMBED_NULL;
    return words_internal.run(&quiet);
}

static void run_result_free_given(const WordsCtx *args)
{
    words_internal.run_result_free(args);
}

static const WordsNs s_test_words = {.run = run_given, .run_result_free = run_result_free_given};
static const WordsErrMsgNs s_test_spawn = {.spawn = daemon_given, .spawn_piped_as = spawn_piped_given};
static const ErrMsgPortNs s_test_port = {.port_free = port_free_given, .socket_listening = listening_given};
static const ThreadNs s_test_threads = {
    .thread_start = thread_start_given, .job_start = job_start_given, .job_waited = job_waited_given};
static const CapacityPipeHandleNs s_test_read = {.spawn_read = read_given, .spawn_waiting = waiting_given};
static const PipeHandleNs s_test_write = {.spawn_write = write_given};

#define standard_input relay_input_given
#define standard_output relay_output_given
#define capacity_pipe_handle_internal s_test_read
#define pipe_handle_internal s_test_write
#define words_err_msg_internal s_test_spawn
#define err_msg_port_internal s_test_port
#define thread_internal s_test_threads
#define words_internal s_test_words
#define g_platform_guard s_test_guard
#include "ui/cli/src/comms/sessions.c"
#undef standard_input
#undef standard_output
#undef capacity_pipe_handle_internal
#undef pipe_handle_internal
#undef words_err_msg_internal
#undef err_msg_port_internal
#undef thread_internal
#undef words_internal
#undef g_platform_guard

static char s_error[512];

static char s_text[ERR_MSG_MAX_LEN];

static char s_imp[PATH_MAX_LEN];

static char s_home[PATH_MAX_LEN];

static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_error[0] = '\0';
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_guard.movable_buf_alloc = movable_given;
    s_waiting_late_ms = 0u;
    s_refused = 0u;
    s_taken = 0u;
    s_movable_refused = 0;
    s_spawn_refused = 0;
    s_daemon_dies = 0;
    s_ports_refused = 0;
    s_port_held = 0u;
    s_jobs_held = 0;
    s_held = EMBED_NULL;
    s_daemon_hangs = 0;
    s_run_refused = 0;
    s_run_quiet = 0;
    s_relay_in_size = 0ULL;
    s_relay_in_at = 0ULL;
    s_relay_out_size = 0ULL;
}

void tearDown(void)
{
    cli_sessions_close();
}

// The answer that waits, stepped until it is whole or ten seconds pass. 1 where it came, with its text into s_text.
// Whether every host ran the command goes into `done`
static int stepped(int *done)
{
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while (clock_milliseconds() < until)
    {
        if (EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = done))
        {
            (void)mmgr_line_finish(&line);
            return 1;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 5u);
    }
    return 0;
}

// Impero as ORIOR_IMP names it. The test ignores itself where ORIOR_IMP names none. Orior's home is a folder of this
// test's own, where the far end finds no window
static void imp_needed(void)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_IMP",
                    .value_out = s_imp, .capacity = EMBED_SIZEOF(s_imp)))
    {
        TEST_IGNORE_MESSAGE("no impero is named for the tests");
    }
    cli_unity_folder("sessions_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
}

// a far end of impero's started as the session `address`, its join answered
static void relay_joined(const char *address)
{
    const char *const words[4] = {s_imp, "sessions", "relay", EMBED_NULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = address, .words = words, .err_msg = &s_err_msg),
        s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE(done);
    CLI_TEST_ASSERT_CONTAINS("joined ", s_text);
}

// `about` of the Help menu sent to every host: whether every one took it
static int about_sent(void)
{
    return EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "help", .command = "about", .request = EMBED_NULL,
                      .count = 0u, .err_msg = &s_err_msg);
}

// the hosts listed into s_text
static void listed(void)
{
    VerbaLinea out = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    EMBED_CALL(cli_sessions.list, CliSessionsCfg, .out = &out);
    (void)mmgr_line_finish(&out);
}

// orior's home a folder of this test's own, where the command finds no window
static void home_own(void)
{
    cli_unity_folder("sessions_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
}

// a session on this machine joined as `local:<folder>`, on a folder of this test's own, its join answered. It starts
// no process. Its address goes into s_local_address
static char s_local_address[PATH_MAX_LEN + 8u];

static void local_joined(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_folder("sessions_local", folder);
    VerbaLinea address = {s_local_address, EMBED_SIZEOF(s_local_address), 0ULL};
    mmgr_line_put(&address, "local:");
    mmgr_line_put(&address, folder);
    (void)mmgr_line_finish(&address);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.join, CliSessionsCfg, .address = s_local_address,
                                        .request = EMBED_NULL, .count = 0u, .err_msg = &s_err_msg),
                             s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE(done);
    CLI_TEST_ASSERT_CONTAINS("joined local:", s_text);
}

// a repository made at `root` with one commit of the file `name` reading `text`, and the hash of its HEAD into `hash`,
// NAME_MAX_LEN bytes
static void repository_committed(const char *root, const char *name, const char *text, char *hash)
{
    cli_unity_file(root, name, text);
    const char *const add[2] = {"add", name};
    cli_unity_git(root, add, 2u);
    const char *const commit[4] = {"commit", "-q", "-m", "one"};
    cli_unity_git(root, commit, 4u);
    const char *const head[4] = {"git", "rev-parse", "HEAD", EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    TEST_ASSERT_TRUE(EMBED_CALL(words_internal.run, WordsCtx, .words = head, .folder = root, .settings = EMBED_NULL,
                                .count = 0u, .run_result = run_result, .err_msg = &s_err_msg));
    VerbaLinea line = {hash, NAME_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, run_result->out, (run_result->out_size > 40ULL) ? 40ULL : run_result->out_size);
    (void)mmgr_line_finish(&line);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
}

// a repository at `root` begun with the file `name` reading `text`, its HEAD's hash into `hash`
static void repository_made(const char *root, const char *name, const char *text, char *hash)
{
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(root, init, 2u);
    const char *const user[4] = {"config", "user.email", "sessions@localhost"};
    cli_unity_git(root, user, 3u);
    const char *const named[3] = {"config", "user.name", "sessions"};
    cli_unity_git(root, named, 3u);
    repository_committed(root, name, text, hash);
}

void test_no_session_lists_as_none(void)
{
    listed();
    TEST_ASSERT_EQUAL_STRING("no sessions", s_text);
}

void test_a_send_with_no_session_is_refused(void)
{
    TEST_ASSERT_FALSE(about_sent());
    CLI_TEST_ASSERT_CONTAINS("no session is open", s_error);
}

void test_leaving_a_host_with_no_session_is_refused(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sessions.leave, CliSessionsCfg, .address = "nobody", .err_msg = &s_err_msg));
    CLI_TEST_ASSERT_CONTAINS("no session is open on nobody", s_error);
}

void test_a_far_end_with_no_window_runs_the_command_as_impero(void)
{
    imp_needed();
    relay_joined("one");
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS("one: imp ", s_text);
}

void test_a_command_the_far_end_cannot_run_is_refused_with_its_errors(void)
{
    imp_needed();
    relay_joined("one");
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "nowhere", .command = "nothing",
                                        .request = EMBED_NULL, .count = 0u, .err_msg = &s_err_msg),
                             s_error);
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    CLI_TEST_ASSERT_CONTAINS("one refused: ", s_text);
    CLI_TEST_ASSERT_CONTAINS("nowhere", s_text);
}

void test_every_host_answers_on_a_line_of_its_own(void)
{
    imp_needed();
    relay_joined("one");
    relay_joined("two");
    listed();
    TEST_ASSERT_EQUAL_STRING("one\ntwo", s_text);
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS("one: imp ", s_text);
    CLI_TEST_ASSERT_CONTAINS("\ntwo: imp ", s_text);
}

void test_a_host_left_answers_no_more(void)
{
    imp_needed();
    relay_joined("one");
    relay_joined("two");
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.leave, CliSessionsCfg, .address = "one", .err_msg = &s_err_msg),
                             s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_EQUAL_STRING("left one", s_text);
    listed();
    TEST_ASSERT_EQUAL_STRING("two", s_text);
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    TEST_ASSERT_TRUE(stepped(&done));
    CLI_TEST_ASSERT_CONTAINS("two: imp ", s_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("one", s_text);
}

void test_a_session_on_this_machine_runs_the_command_in_this_process(void)
{
    home_own();
    local_joined();
    listed();
    TEST_ASSERT_EQUAL_STRING(s_local_address, s_text);
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS(s_local_address, s_text);
    CLI_TEST_ASSERT_CONTAINS(": imp ", s_text);
}

void test_a_command_a_session_on_this_machine_cannot_run_is_refused_with_its_errors(void)
{
    home_own();
    local_joined();
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "nowhere", .command = "nothing",
                                        .request = EMBED_NULL, .count = 0u, .err_msg = &s_err_msg),
                             s_error);
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    CLI_TEST_ASSERT_CONTAINS(" refused: ", s_text);
    CLI_TEST_ASSERT_CONTAINS("nowhere", s_text);
}

void test_a_second_command_while_one_gathers_is_refused(void)
{
    imp_needed();
    relay_joined("one");
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    TEST_ASSERT_FALSE(about_sent());
    CLI_TEST_ASSERT_CONTAINS("an answer is still gathered", s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
}

void test_the_tree_is_served_on_the_loopback(void)
{
    static char s_tree[PATH_MAX_LEN];
    static char s_url[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_served", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    VerbaLinea url = {s_url, EMBED_SIZEOF(s_url), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.served, CliSessionsCfg, .root = s_tree, .address = "me@host:tree",
                                        .out = &url, .err_msg = &s_err_msg),
                             s_error);
    (void)mmgr_line_finish(&url);
    CLI_TEST_ASSERT_CONTAINS("git://127.0.0.1:", s_url);
    CLI_TEST_ASSERT_CONTAINS("/sessions_served", s_url);
    const char *const listed[4] = {"git", "ls-remote", s_url, EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    TEST_ASSERT_TRUE(EMBED_CALL(words_internal.run, WordsCtx, .words = listed, .folder = EMBED_NULL,
                                .settings = EMBED_NULL, .count = 0u, .run_result = run_result, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_INT64(0, run_result->code);
    CLI_TEST_ASSERT_CONTAINS(hash, run_result->out);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    // a container reaches the server by the host's name a container knows
    url.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_sessions.served, CliSessionsCfg, .root = s_tree, .address = "docker:box:/tree",
                                .out = &url, .err_msg = &s_err_msg));
    (void)mmgr_line_finish(&url);
    CLI_TEST_ASSERT_CONTAINS("git://host.docker.internal:", s_url);
}

void test_the_far_end_clones_the_served_tree_and_pulls_each_state(void)
{
    imp_needed();
    static char s_tree[PATH_MAX_LEN];
    static char s_clone[PATH_MAX_LEN];
    char first[NAME_MAX_LEN];
    char second[NAME_MAX_LEN];
    cli_unity_folder("sessions_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", first);
    cli_unity_folder("sessions_clone_parent", s_clone);
    VerbaLinea clone = {s_clone, EMBED_SIZEOF(s_clone), CLI_UNITY_LENGTH(s_clone)};
    mmgr_line_put(&clone, "/clone");
    (void)mmgr_line_finish(&clone);
    // the far end, given a path as the served address, clones from the path: the protocol is git's own either way
    const char *const words[7] = {s_imp, "sessions", "relay", s_clone, "--git", s_tree, EMBED_NULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = "clone", .words = words, .err_msg = &s_err_msg),
        s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "sessions", .command = "pull",
                                        .request = EMBED_NULL, .count = 0u, .err_msg = &s_err_msg),
                             s_error);
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS(first, s_text);
    repository_committed(s_tree, "two.txt", "two\n", second);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = first, .other = second, .cap = POOL_BYTES}));
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "sessions", .command = "pull",
                                        .request = EMBED_NULL, .count = 0u, .err_msg = &s_err_msg),
                             s_error);
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS(second, s_text);
    // a state named gets checked out, not the newest
    const char *const back[1] = {first};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = "sessions", .command = "pull",
                                        .request = back, .count = 1u, .err_msg = &s_err_msg),
                             s_error);
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
    CLI_TEST_ASSERT_CONTAINS(first, s_text);
}

void test_a_relay_that_ended_gives_no_answer(void)
{
    imp_needed();
    const char *const words[4] = {s_imp, "help", "about", EMBED_NULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = "gone", .words = words, .err_msg = &s_err_msg),
        s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 500u);
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING("gone: no response", s_text);
    // The pipe of the far end closes before its process ends, and the list reads the end of the process. The check
    // waits ten seconds at max for that end
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    listed();
    while (!cellul.eq(&(CatenaFinitaCfg){.src = s_text, .other = "gone ended", .cap = EMBED_SIZEOF(s_text)}) &&
           (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 5u);
        listed();
    }
    TEST_ASSERT_EQUAL_STRING("gone ended", s_text);
}

// ---- what the window refuses, and why ----

// `call` of the sessions with `args`, its why put after a fresh s_error: what it gave
static int asked(int (*call)(const CliSessionsCfg *), CliSessionsCfg args)
{
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    args.err_msg = &s_err_msg;
    const int done = call(&args);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

void test_each_join_or_leave_that_cannot_go_says_why(void)
{
    TEST_ASSERT_FALSE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = EMBED_NULL}));
    TEST_ASSERT_EQUAL_STRING("type the address of a host", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = EMBED_NULL}));
    TEST_ASSERT_EQUAL_STRING("type the address of a host", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = ""}));
    static const char *const s_other[1] = {"--other"};
    TEST_ASSERT_FALSE(
        asked(cli_sessions_join, (CliSessionsCfg){.address = "local:/x", .request = s_other, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("a session does not accept --other", s_error);
    static const char *const s_git[1] = {"--git"};
    TEST_ASSERT_FALSE(asked(
        cli_sessions_join, (CliSessionsCfg){.address = "local:/x", .request = s_git, .count = 1u, .root = EMBED_NULL}));
    TEST_ASSERT_EQUAL_STRING("no project is open here to serve", s_error);
    static char s_long[PATH_MAX_LEN * 2u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = EMBED_SIZEOF(s_long) - 1u});
    static const char *const s_true[2] = {"true", EMBED_NULL};
    TEST_ASSERT_FALSE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = s_long, .words = s_true}));
    TEST_ASSERT_EQUAL_STRING("the address does not fit a session's", s_error);
    // a folder of quotes, each of which the far end's line quotes in four bytes, past the line's room
    static char s_quoted[PATH_MAX_LEN];
    VerbaLinea quotes = {s_quoted, EMBED_SIZEOF(s_quoted), 0ULL};
    mmgr_line_put(&quotes, "docker:web:");
    while (quotes.at < (PATH_MAX_LEN - 2u))
    {
        mmgr_line_ch(&quotes, '\'');
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&quotes));
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = s_quoted}));
    TEST_ASSERT_EQUAL_STRING("the address does not fit the relay's line", s_error);
    // a far end whose start the system refuses
    s_spawn_refused = 1;
    static const char *const s_nowhere[2] = {"orior-far-end", EMBED_NULL};
    TEST_ASSERT_FALSE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = "nowhere", .words = s_nowhere}));
    TEST_ASSERT_EQUAL_STRING("no process", s_error);
    s_spawn_refused = 0;
    TEST_ASSERT_FALSE(asked(cli_sessions_leave, (CliSessionsCfg){.address = EMBED_NULL}));
    TEST_ASSERT_EQUAL_STRING("type the address of a host", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_leave, (CliSessionsCfg){.address = "nowhere"}));
    TEST_ASSERT_EQUAL_STRING("no session is open on nowhere", s_error);
    // nothing waits, and the step gives nothing
    int done = 1;
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done));
}

void test_an_answer_that_waits_holds_back_each_other_ask(void)
{
    home_own();
    local_joined();
    // the join's answer waits until a step takes it
    char folder[PATH_MAX_LEN];
    cli_unity_folder("sessions_local_second", folder);
    char address[PATH_MAX_LEN + 8u];
    VerbaLinea line = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&line, "local:");
    mmgr_line_put(&line, folder);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(asked(cli_sessions_join, (CliSessionsCfg){.address = address}));
    TEST_ASSERT_TRUE(cli_sessions_pending());
    static const char *const s_true[2] = {"true", EMBED_NULL};
    TEST_ASSERT_FALSE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = "third", .words = s_true}));
    TEST_ASSERT_EQUAL_STRING("an answer is still gathered", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_leave, (CliSessionsCfg){.address = address}));
    TEST_ASSERT_EQUAL_STRING("an answer is still gathered", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_send, (CliSessionsCfg){.menu = "help", .command = "about"}));
    TEST_ASSERT_EQUAL_STRING("an answer is still gathered", s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    // a second join of an address open, a send of no command, and one too large for a frame
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = address}));
    CLI_TEST_ASSERT_CONTAINS("a session is open on local:", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_send, (CliSessionsCfg){.menu = EMBED_NULL, .command = "about"}));
    TEST_ASSERT_EQUAL_STRING("a menu and a command are needed", s_error);
    TEST_ASSERT_FALSE(asked(cli_sessions_send, (CliSessionsCfg){.menu = "help", .command = EMBED_NULL}));
    TEST_ASSERT_EQUAL_STRING("a menu and a command are needed", s_error);
    static char s_huge[CLI_SESSIONS_FRAME + 8u];
    memor.set(&(MemoriaCfg){.dst = s_huge, .val = 'w', .bytes = EMBED_SIZEOF(s_huge) - 1u});
    const char *const huge[1] = {s_huge};
    TEST_ASSERT_FALSE(
        asked(cli_sessions_send, (CliSessionsCfg){.menu = "help", .command = "about", .request = huge, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("the command does not fit a frame", s_error);
    // a listing as the answer, through a step, and a leave of the session on the other folder
    EMBED_CALL(cli_sessions.list, CliSessionsCfg, .out = EMBED_NULL);
    TEST_ASSERT_TRUE(stepped(&done));
    CLI_TEST_ASSERT_CONTAINS(address, s_text);
    TEST_ASSERT_TRUE(asked(cli_sessions_leave, (CliSessionsCfg){.address = address}));
    TEST_ASSERT_TRUE(stepped(&done));
    CLI_TEST_ASSERT_CONTAINS("left local:", s_text);
}

void test_a_refusal_is_the_answer_that_the_step_gives(void)
{
    char why[32];
    VerbaLinea reason = {why, EMBED_SIZEOF(why), 0ULL};
    mmgr_line_put(&reason, "no such host");
    cli_sessions_refused(&(CliSessionsCfg){.err_msg = &reason});
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING("no such host", s_text);
}

void test_this_machine_holds_so_many_sessions_and_no_more(void)
{
    home_own();
    char address[SESSIONS_LOCAL_MAX + 1u][PATH_MAX_LEN + 8u];
    for (unsigned int at = 0u; at <= SESSIONS_LOCAL_MAX; at += 1u)
    {
        char name[32];
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&named, "sessions_many_");
        mmgr_line_decimal(&named, at, 1u);
        (void)mmgr_line_finish(&named);
        char folder[PATH_MAX_LEN];
        cli_unity_folder(name, folder);
        VerbaLinea line = {address[at], EMBED_SIZEOF(address[at]), 0ULL};
        mmgr_line_put(&line, "local:");
        mmgr_line_put(&line, folder);
        (void)mmgr_line_finish(&line);
        const int joined = asked(cli_sessions_join, (CliSessionsCfg){.address = address[at]});
        if (at == SESSIONS_LOCAL_MAX)
        {
            TEST_ASSERT_FALSE(joined);
            TEST_ASSERT_EQUAL_STRING("this machine has no room for another session", s_error);
            continue;
        }
        TEST_ASSERT_TRUE_MESSAGE(joined, s_error);
        int done = 0;
        TEST_ASSERT_TRUE(stepped(&done));
    }
}

// ---- what far ends answer ----

// a far end of the shell that reads the request's first bytes, then writes `frame`, an argument of printf
static void far_end_joined(const char *address, const char *frame)
{
    char line[256];
    VerbaLinea script = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&script, "head -c 4 >/dev/null; printf '");
    mmgr_line_put(&script, frame);
    mmgr_line_ch(&script, '\'');
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&script));
    const char *const words[4] = {"sh", "-c", line, EMBED_NULL};
    TEST_ASSERT_TRUE_MESSAGE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = address, .words = words}),
                             s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
}

void test_each_far_ends_answer_reads_as_done_refused_or_none(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the far ends here are POSIX shells");
#else
    home_own();
    // the head counts the body, the low byte first. A body is an id, a 0, the mark and the text
    far_end_joined("done", "\\005\\000\\000\\0001\\0001hi");
    far_end_joined("refused", "\\005\\000\\000\\0001\\0000no");
    far_end_joined("large", "\\377\\377\\377\\177");
    far_end_joined("short", "\\001\\000\\000\\0001");
    // an answer in two pieces, the second a second after the first
    far_end_joined("slow", "\\005\\000\\000\\0001'; sleep 1; printf '\\0001ok");
    // an answer that fills the room while more waits
    far_end_joined("flood", "\\240\\017\\000\\000'; head -c 10000 /dev/zero | tr '\\000' a; printf '");
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING(
        "done: hi\nrefused refused: no\nlarge: no response\nshort: no response\nslow: ok\nflood: no response", s_text);
#endif
}

void test_the_last_bytes_of_a_far_end_that_ended_are_in_its_answer(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the far ends here are POSIX shells");
#else
    home_own();
    // the far end writes the rest of its answer and ends, all between a count of 0 and the next look at the far end
    far_end_joined("last", "\\005\\000\\000\\0001'; sleep 1; printf '\\0001ok");
    TEST_ASSERT_TRUE_MESSAGE(about_sent(), s_error);
    s_waiting_late_ms = 1500u;
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_EQUAL_STRING("last: ok", s_text);
    TEST_ASSERT_TRUE(done);
#endif
}

// ---- the far end's loop, in this process ----

// a frame of `size` bytes of `body` put in the far end's input
static void frame_given(const char *body, unsigned long long size)
{
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_relay_in[s_relay_in_size + at] = (unsigned char)((size >> (8u * at)) & 0xffULL);
    }
    memor.cpy(&(MemoriaCfg){.dst = s_relay_in + s_relay_in_size + 4u, .src = body, .bytes = size});
    s_relay_in_size += 4u + size;
}

// the far end run on the frames given, from `root` on `address`: what it gave
static int relayed(const char *address, const char *root)
{
    s_relay_in_at = 0ULL;
    s_relay_out_size = 0ULL;
    return asked(cli_sessions_relay, (CliSessionsCfg){.address = address, .root = root});
}

// the mark of the answer `which` that the far end wrote, and its text into s_text
static char answer_mark(unsigned int which)
{
    unsigned long long at = 0ULL;
    for (unsigned int skipped = 0u; skipped < which; skipped += 1u)
    {
        at += 4u + (s_relay_out[at] | ((unsigned long long)s_relay_out[at + 1u] << 8u));
    }
    const unsigned long long size = s_relay_out[at] | ((unsigned long long)s_relay_out[at + 1u] << 8u);
    const char *const body = (const char *)s_relay_out + at + 4u;
    const unsigned long long id = CLI_UNITY_LENGTH(body);
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put_n(&line, body + id + 2u, size - id - 2u);
    (void)mmgr_line_finish(&line);
    return body[id + 1u];
}

void test_the_relay_answers_each_request_until_its_input_ends(void)
{
    home_own();
    static const char s_about[] = "1\0help\0about";
    static const char s_short[] = "2\0x";
    frame_given(s_about, EMBED_SIZEOF(s_about));
    frame_given(s_short, EMBED_SIZEOF(s_short));
    TEST_ASSERT_TRUE(relayed(EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_CHAR(REACH_DONE, answer_mark(0u));
    CLI_TEST_ASSERT_CONTAINS("imp ", s_text);
    TEST_ASSERT_EQUAL_CHAR(REACH_REFUSED, answer_mark(1u));
    TEST_ASSERT_EQUAL_STRING("the request's fields are not whole", s_text);
    // a frame of nothing ends the far end, as does one past its room, and one cut short
    static const unsigned long long s_ends[3] = {0ULL, CLI_SESSIONS_FRAME + 1ULL, 64ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_relay_in_size = 0ULL;
        frame_given(s_about, EMBED_SIZEOF(s_about));
        for (unsigned int byte = 0u; byte < 4u; byte += 1u)
        {
            s_relay_in[s_relay_in_size + byte] = (unsigned char)((s_ends[at] >> (8u * byte)) & 0xffULL);
        }
        s_relay_in_size += 4u + ((at == 2u) ? 3u : 0u);
        TEST_ASSERT_TRUE(relayed(EMBED_NULL, EMBED_NULL));
        TEST_ASSERT_EQUAL_CHAR(REACH_DONE, answer_mark(0u));
    }
}

void test_a_relay_whose_cells_the_pool_refuses(void)
{
    home_own();
    static const char s_about[] = "1\0help\0about";
    frame_given(s_about, EMBED_SIZEOF(s_about));
    s_refused = 1u;
    TEST_ASSERT_FALSE(relayed(EMBED_NULL, EMBED_NULL));
    // the cell of an answer: the request gets none
    s_taken = 0u;
    s_refused = 2u;
    TEST_ASSERT_TRUE(relayed(EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_relay_out_size);
}

void test_a_relay_clones_the_served_tree_then_pulls_its_states(void)
{
    static char s_tree[PATH_MAX_LEN];
    static char s_clone[PATH_MAX_LEN];
    char first[NAME_MAX_LEN];
    cli_unity_folder("sessions_relay_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", first);
    cli_unity_folder("sessions_relay_clone", s_clone);
    VerbaLinea clone = {s_clone, EMBED_SIZEOF(s_clone), CLI_UNITY_LENGTH(s_clone)};
    mmgr_line_put(&clone, "/clone");
    (void)mmgr_line_finish(&clone);
    // the first far end clones the tree, and a second finds the clone and names its remote again
    TEST_ASSERT_TRUE_MESSAGE(relayed(s_tree, s_clone), s_error);
    TEST_ASSERT_TRUE_MESSAGE(relayed(s_tree, s_clone), s_error);
    char head[NAME_MAX_LEN];
    VerbaLinea out = {head, EMBED_SIZEOF(head), 0ULL};
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(cli_sessions_pull(&(CliSessionsCfg){.root = s_clone, .out = &out, .err_msg = &s_err_msg}),
                             s_error);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING(first, head);
    // a state named, then one that is not there, which git refuses with its errors
    const char *const named[1] = {first};
    out.at = 0ULL;
    TEST_ASSERT_TRUE(cli_sessions_pull(
        &(CliSessionsCfg){.root = s_clone, .request = named, .count = 1u, .out = &out, .err_msg = &s_err_msg}));
    const char *const missing[1] = {"no-such-state"};
    TEST_ASSERT_FALSE(cli_sessions_pull(
        &(CliSessionsCfg){.root = s_clone, .request = missing, .count = 1u, .out = &out, .err_msg = &s_err_msg}));
    // a tree that is not there clones nothing
    static char s_gone[PATH_MAX_LEN];
    cli_unity_folder("sessions_relay_gone", s_gone);
    VerbaLinea gone = {s_gone, EMBED_SIZEOF(s_gone), CLI_UNITY_LENGTH(s_gone)};
    mmgr_line_put(&gone, "/clone");
    (void)mmgr_line_finish(&gone);
    TEST_ASSERT_FALSE(relayed("/nonexistent/orior-tree", s_gone));
}

void test_a_window_serves_one_tree_at_a_time_and_names_a_containers_host(void)
{
    static char s_tree[PATH_MAX_LEN];
    static char s_other[PATH_MAX_LEN];
    char first[NAME_MAX_LEN];
    cli_unity_folder("sessions_served_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", first);
    cli_unity_folder("sessions_served_other", s_other);
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_sessions.served, CliSessionsCfg, .root = s_tree,
                                        .address = "docker:web:/srv", .out = &out, .err_msg = &s_err_msg),
                             s_error);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("git://host.docker.internal:", url);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sessions.served, CliSessionsCfg, .root = s_other, .address = EMBED_NULL,
                                 .out = &out, .err_msg = &s_err_msg));
    (void)mmgr_line_finish(&s_err_msg);
    CLI_TEST_ASSERT_CONTAINS("this window serves ", s_error);
}

void test_a_join_or_a_send_whose_cells_the_pool_refuses(void)
{
    home_own();
    // the join's cell, then the cell of the sessions grown by one on this machine and for a far end
    s_refused = 1u;
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = "local:/x"}));
    s_refused = 0u;
    s_movable_refused = 1;
    char folder[PATH_MAX_LEN];
    cli_unity_folder("sessions_refused", folder);
    char address[PATH_MAX_LEN + 8u];
    VerbaLinea line = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&line, "local:");
    mmgr_line_put(&line, folder);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_FALSE(asked(cli_sessions_join, (CliSessionsCfg){.address = address}));
    TEST_ASSERT_EQUAL_STRING("not enough memory for another session", s_error);
    static const char *const s_cat[2] = {"cat", EMBED_NULL};
    TEST_ASSERT_FALSE(asked(cli_sessions_join_words, (CliSessionsCfg){.address = "far", .words = s_cat}));
    TEST_ASSERT_EQUAL_STRING("not enough memory for another session", s_error);
    // the send's cell, then the request's cell of a session on this machine, which then gets no answer
    s_movable_refused = 0;
    local_joined();
    s_taken = 0u;
    s_refused = 1u;
    TEST_ASSERT_FALSE(about_sent());
    s_refused = 0u;
    s_movable_refused = 1;
    TEST_ASSERT_TRUE(about_sent());
    s_movable_refused = 0;
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    CLI_TEST_ASSERT_CONTAINS(": no response", s_text);
}

void test_a_request_to_this_machine_waits_for_the_job_before_it(void)
{
    home_own();
    local_joined();
    // the case keeps back the job of the first request, and the step gives up on it
    s_jobs_held = 1;
    TEST_ASSERT_TRUE(about_sent());
    s_sessions.until = 0ULL;
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    // a second request while the first job runs gets no answer
    TEST_ASSERT_TRUE(about_sent());
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    // once the job ends, the next request waits on it and lets its request go
    s_held->run(s_held->context);
    s_jobs_held = 0;
    TEST_ASSERT_TRUE(about_sent());
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE_MESSAGE(done, s_text);
}

void test_a_session_left_moves_the_ones_after_it_down(void)
{
    home_own();
    local_joined();
    char first[PATH_MAX_LEN + 8u];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = first, .src = s_local_address, .cap = EMBED_SIZEOF(first)});
    char folder[PATH_MAX_LEN];
    cli_unity_folder("sessions_after", folder);
    char second[PATH_MAX_LEN + 8u];
    VerbaLinea line = {second, EMBED_SIZEOF(second), 0ULL};
    mmgr_line_put(&line, "local:");
    mmgr_line_put(&line, folder);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(asked(cli_sessions_join, (CliSessionsCfg){.address = second}));
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE(asked(cli_sessions_leave, (CliSessionsCfg){.address = first}));
    TEST_ASSERT_TRUE(stepped(&done));
    listed();
    TEST_ASSERT_EQUAL_STRING(second, s_text);
    // the last session left gives back the cell of the sessions
    TEST_ASSERT_TRUE(asked(cli_sessions_leave, (CliSessionsCfg){.address = second}));
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_NULL(s_sessions.cell);
}

void test_a_session_that_takes_the_tree_with_it_serves_it(void)
{
    home_own();
    static char s_tree[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_git_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    static const char *const s_git[1] = {"--git"};
    // over a container, with the tree served first, the far end's start refused
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}), s_error);
    s_spawn_refused = 1;
    TEST_ASSERT_FALSE(
        asked(cli_sessions_join,
              (CliSessionsCfg){.address = "docker:web:/srv/clone", .request = s_git, .count = 1u, .root = s_tree}));
    TEST_ASSERT_EQUAL_STRING("no process", s_error);
    s_spawn_refused = 0;
    // on this machine, the code clones the served tree into the session's folder
    static char s_clone[PATH_MAX_LEN];
    cli_unity_folder("sessions_git_clone", s_clone);
    VerbaLinea clone = {s_clone, EMBED_SIZEOF(s_clone), CLI_UNITY_LENGTH(s_clone)};
    mmgr_line_put(&clone, "/clone");
    (void)mmgr_line_finish(&clone);
    char address[PATH_MAX_LEN + 8u];
    VerbaLinea line = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&line, "local:");
    mmgr_line_put(&line, s_clone);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE_MESSAGE(
        asked(cli_sessions_join, (CliSessionsCfg){.address = address, .request = s_git, .count = 1u, .root = s_tree}),
        s_error);
    int done = 0;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = s_clone));
}

void test_a_command_that_acts_in_a_window_is_refused_by_the_relay(void)
{
    home_own();
    static const char s_window[] = "1\0view\0side-bar";
    frame_given(s_window, EMBED_SIZEOF(s_window));
    TEST_ASSERT_TRUE(relayed(EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_CHAR(REACH_REFUSED, answer_mark(0u));
    TEST_ASSERT_EQUAL_STRING("the command acts in a window, and no window is open on the tree", s_text);
    // a text put on a reply loses the white at both of its ends
    char reply[32];
    VerbaLinea out = {reply, EMBED_SIZEOF(reply), 0ULL};
    static const char s_padded[] = " \t text \r\n";
    EMBED_CALL(relay_text_put, SessionsOpCtx, .out = &out, .bytes_read = (const unsigned char *)s_padded,
               .size = EMBED_SIZEOF(s_padded) - 1u);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("text", reply);
}

void test_a_server_that_cannot_start_or_ended_says_why_or_starts_again(void)
{
    static char s_tree[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_server_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    // no free port, a start the system refuses, then a server that ends before it serves
    s_ports_refused = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}));
    TEST_ASSERT_EQUAL_STRING("no free port", s_error);
    s_ports_refused = 0;
    s_spawn_refused = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}));
    s_spawn_refused = 0;
    s_daemon_dies = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}));
    CLI_TEST_ASSERT_CONTAINS("git daemon serves nothing: no daemon", s_error);
    s_daemon_dies = 0;
    // a server that ended since it served starts again
    TEST_ASSERT_TRUE_MESSAGE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}), s_error);
    EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &s_sessions.server);
    (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &s_sessions.server);
    out.at = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}), s_error);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("git://127.0.0.1:", url);
    // an address that reads as no address names this machine's loopback
    out.at = 0ULL;
    TEST_ASSERT_TRUE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .address = "::", .out = &out}));
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("git://127.0.0.1:", url);
}

void test_a_server_that_never_serves_is_ended_after_its_wait(void)
{
    static char s_tree[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_server_hangs", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    s_daemon_hangs = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}));
    CLI_TEST_ASSERT_CONTAINS("git daemon serves nothing: ", s_error);
}

void test_a_stranger_on_the_port_is_not_the_server(void)
{
    static char s_tree[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_server_stranger", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    // another program takes the port between the look for it and the start, and takes each connection
    Socket stranger = {0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea refused = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(err_msg_port_internal.socket_listening, ErrMsgPortCtx, .port_pointer = &s_port_held,
                                .listener = &stranger, .err_msg = &refused));
    s_daemon_hangs = 1;
    const int served = asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out});
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &stranger);
    TEST_ASSERT_FALSE(served);
    CLI_TEST_ASSERT_CONTAINS("git daemon serves nothing: ", s_error);
}

void test_a_tree_named_from_its_path(void)
{
    // the name after the last separator, and the folder before it, or none where there is no separator
    static const char *const s_roots[3] = {"tree", "/tree", "/top/tree"};
    static const char *const s_folders[3] = {"", "/", "/top"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char folder[PATH_MAX_LEN];
        VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
        const char *const name = EMBED_CALL(sessions_tree_name, SessionsOpCtx, .root = s_roots[at], .out = &line);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_STRING("tree", name);
        TEST_ASSERT_EQUAL_STRING(s_folders[at], folder);
    }
}

void test_a_text_on_a_reply_is_trimmed_and_cut_to_its_room(void)
{
    char reply[8];
    static const char *const s_texts[3] = {"   ", " \t text \r\n", "a longer text"};
    static const char *const s_put[3] = {"", "text", "a longe"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        VerbaLinea out = {reply, EMBED_SIZEOF(reply), 0ULL};
        EMBED_CALL(relay_text_put, SessionsOpCtx, .out = &out, .bytes_read = (const unsigned char *)s_texts[at],
                   .size = CLI_UNITY_LENGTH(s_texts[at]));
        (void)mmgr_line_finish(&out);
        TEST_ASSERT_EQUAL_STRING(s_put[at], reply);
    }
    // a reply already full takes nothing
    VerbaLinea full = {reply, EMBED_SIZEOF(reply), EMBED_SIZEOF(reply)};
    EMBED_CALL(relay_text_put, SessionsOpCtx, .out = &full, .bytes_read = (const unsigned char *)"x", .size = 1u);
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(reply), full.at);
}

void test_the_relay_reads_each_shape_of_request(void)
{
    home_own();
    // a request with no 0 at its end, one of more fields than a run takes, and one whose id passes a reply's room
    static const char s_open[] = "1\0help\0about";
    frame_given(s_open, EMBED_SIZEOF(s_open) - 1u);
    static char s_many[(WORDS_MAX + 8u) * 2u];
    unsigned long long many = 0ULL;
    for (unsigned int at = 0u; at < WORDS_MAX + 8u; at += 1u)
    {
        s_many[many] = 'w';
        s_many[many + 1u] = '\0';
        many += 2u;
    }
    frame_given(s_many, many);
    static char s_long_id[SESSIONS_ANSWER + 32u];
    memor.set(&(MemoriaCfg){.dst = s_long_id, .val = '7', .bytes = SESSIONS_ANSWER + 8u});
    memor.cpy(&(MemoriaCfg){.dst = s_long_id + SESSIONS_ANSWER + 8u, .src = "\0help\0about", .bytes = 12u});
    frame_given(s_long_id, SESSIONS_ANSWER + 20u);
    TEST_ASSERT_TRUE(relayed(EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_CHAR(REACH_REFUSED, answer_mark(0u));
    TEST_ASSERT_EQUAL_STRING("the request's fields are not whole", s_text);
    TEST_ASSERT_EQUAL_CHAR(REACH_REFUSED, answer_mark(1u));
    // the last answer is a frame of nothing, as its reply did not fit
    const unsigned long long first = 4u + (s_relay_out[0] | ((unsigned long long)s_relay_out[1] << 8u));
    const unsigned long long second =
        first + 4u + (s_relay_out[first] | ((unsigned long long)s_relay_out[first + 1u] << 8u));
    TEST_ASSERT_EQUAL_UINT64(second + 4u, s_relay_out_size);
    // a far end given an address and no tree takes no tree
    s_relay_in_size = 0ULL;
    TEST_ASSERT_TRUE(relayed("/nowhere", EMBED_NULL));
}

void test_the_runs_of_git_that_fail_say_why(void)
{
    static char s_tree[PATH_MAX_LEN];
    static char s_clone[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_runs_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    cli_unity_folder("sessions_runs_clone", s_clone);
    VerbaLinea clone = {s_clone, EMBED_SIZEOF(s_clone), CLI_UNITY_LENGTH(s_clone)};
    mmgr_line_put(&clone, "/clone");
    (void)mmgr_line_finish(&clone);
    TEST_ASSERT_TRUE_MESSAGE(relayed(s_tree, s_clone), s_error);
    char head[NAME_MAX_LEN];
    VerbaLinea out = {head, EMBED_SIZEOF(head), 0ULL};
    // a run that does not start, and one that fails with output and no errors
    s_run_refused = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_pull, (CliSessionsCfg){.root = s_clone, .out = &out}));
    TEST_ASSERT_EQUAL_STRING("no run", s_error);
    s_run_refused = 0;
    s_run_quiet = 1;
    TEST_ASSERT_FALSE(asked(cli_sessions_pull, (CliSessionsCfg){.root = s_clone, .out = &out}));
    TEST_ASSERT_EQUAL_STRING("quiet", s_error);
    s_run_quiet = 0;
    // a checkout that git refuses, as a lock of the index holds it
    char lock[PATH_MAX_LEN];
    VerbaLinea locked = {lock, EMBED_SIZEOF(lock), 0ULL};
    mmgr_line_put(&locked, s_clone);
    mmgr_line_put(&locked, "/.git");
    (void)mmgr_line_finish(&locked);
    cli_unity_file(lock, "index.lock", "");
    TEST_ASSERT_FALSE(asked(cli_sessions_pull, (CliSessionsCfg){.root = s_clone, .out = &out}));
    CLI_TEST_ASSERT_CONTAINS("index.lock", s_error);
}

void test_a_session_that_takes_the_tree_says_why_it_cannot(void)
{
    home_own();
    static char s_tree[PATH_MAX_LEN];
    char hash[NAME_MAX_LEN];
    cli_unity_folder("sessions_take_tree", s_tree);
    repository_made(s_tree, "one.txt", "one\n", hash);
    static const char *const s_git[1] = {"--git"};
    // no port to serve the tree on
    s_ports_refused = 1;
    TEST_ASSERT_FALSE(asked(
        cli_sessions_join, (CliSessionsCfg){.address = "me@web1:/srv", .request = s_git, .count = 1u, .root = s_tree}));
    TEST_ASSERT_EQUAL_STRING("no free port", s_error);
    s_ports_refused = 0;
    // over ssh, the code leads the server's port to the far host, and the stand-in refuses the far end's start here
    char url[PATH_MAX_LEN + 64u];
    VerbaLinea out = {url, EMBED_SIZEOF(url), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(asked(cli_sessions_served, (CliSessionsCfg){.root = s_tree, .out = &out}), s_error);
    s_spawn_refused = 1;
    TEST_ASSERT_FALSE(asked(
        cli_sessions_join, (CliSessionsCfg){.address = "me@web1:/srv", .request = s_git, .count = 1u, .root = s_tree}));
    s_spawn_refused = 0;
    // on this machine, a folder that is no repository and holds a file cannot take the clone. The folder must be
    // outside any repository, as one inside a repository would be its. The harness puts the temporary folder inside
    // the tree. The ceiling of git stops its search at that folder
    char temporary[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("GIT_CEILING_DIRECTORIES", temporary));
    char taken[PATH_MAX_LEN];
    VerbaLinea named = {taken, EMBED_SIZEOF(taken), 0ULL};
    mmgr_line_put(&named, temporary);
    mmgr_line_put(&named, "/orior-sessions-taken");
    (void)mmgr_line_finish(&named);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = taken));
    cli_unity_file(taken, "kept.txt", "kept\n");
    char address[PATH_MAX_LEN + 8u];
    VerbaLinea line = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&line, "local:");
    mmgr_line_put(&line, taken);
    (void)mmgr_line_finish(&line);
    const int joined =
        asked(cli_sessions_join, (CliSessionsCfg){.address = address, .request = s_git, .count = 1u, .root = s_tree});
    (void)platform_environment_set("GIT_CEILING_DIRECTORIES", "");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = taken);
    TEST_ASSERT_FALSE(joined);
}

void test_a_job_of_this_machine_whose_cell_the_pool_refuses_answers_nothing(void)
{
    home_own();
    local_joined();
    s_jobs_held = 1;
    TEST_ASSERT_TRUE(about_sent());
    s_taken = 0u;
    s_refused = 1u;
    s_held->run(s_held->context);
    s_refused = 0u;
    s_jobs_held = 0;
    int done = 1;
    TEST_ASSERT_TRUE(stepped(&done));
    TEST_ASSERT_FALSE(done);
    CLI_TEST_ASSERT_CONTAINS(": no response", s_text);
}
