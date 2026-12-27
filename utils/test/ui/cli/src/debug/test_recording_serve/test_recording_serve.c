// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_serve.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/recording_replay.c
//
// The run's process, its pipes, its threads, the Python that it takes and the messages to the client are stand-ins. A
// thread never starts, and so each reader runs on the case's own thread. The recordings are files of the case, read
// as the recorder writes them
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/debug/dap.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took, after a `|`:the messages to the client, the stops' reasons and the process's calls
static char s_sent[1u << 18u];

static void sent(const char *text, unsigned long long size)
{
    VerbaLinea line = {s_sent, EMBED_SIZEOF(s_sent), CLI_UNITY_LENGTH(s_sent)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

static void said(const char *word)
{
    sent(word, CLI_UNITY_LENGTH(word));
}

static int message_send_given(const DapMessageCfg *args)
{
    sent(args->message, args->size);
    return 1;
}

static int message_itself_given(const DapMessageCfg *args)
{
    said("itself");
    sent(args->message, args->size);
    return 1;
}

static void dap_ref_given(const DapCfg *args)
{
    (void)args;
    said("ref");
}

static void dap_unref_given(const DapCfg *args)
{
    (void)args;
    said("unref");
}

// whether the program starts, whether it takes the shim, and the code it ends with
static int s_starts;
static int s_takes_shim;
static long long s_code;

static int spawn_feed_given(const WordsErrMsgCtx *args)
{
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "refused");
        return 0;
    }
    args->spawned->in = 1ULL;
    args->spawned->out = 2ULL;
    args->spawned->err = 3ULL;
    return 1;
}

static int spawn_write_given(const PipeHandleCtx *args)
{
    said((args->size > 0ULL) ? "shim" : "no-shim");
    return s_takes_shim;
}

static void input_close_given(const SpawnedCtx *args)
{
    (void)args;
    said("input-closed");
}

static long long wait_given(const SpawnedCtx *args)
{
    (void)args;
    said("waited");
    return s_code;
}

static void close_given(const SpawnedCtx *args)
{
    (void)args;
    said("closed");
}

static void kill_given(const ColsCtx *args)
{
    (void)args;
    said("killed");
}

// Where threads start, the reader's thread is kept and runs on the case's thread when the run's end waits for it.
// Otherwise the start fails, and the run reads on the case's thread at once
static int s_threads_start;
static Thread *s_started[2];
static unsigned int s_started_count;

static int thread_start_given(const ThreadCtx *args)
{
    if (s_threads_start)
    {
        s_started[s_started_count] = args->thread;
        s_started_count += 1u;
    }
    return s_threads_start;
}

static unsigned int wake_read_given(const WakeCtx *args)
{
    return EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = args->wake);
}

static void wake_all_given(const WakeCtx *args)
{
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = args->wake);
}

static void wake_wait_seen_given(const WakeCtx *args)
{
    (void)args;
    said("waiting");
    for (unsigned int at = 0u; at < s_started_count; at += 1u)
    {
        s_started[at]->run(s_started[at]->context);
    }
    s_started_count = 0u;
}

// the count of the pool's passes the run takes before the one the pool refuses, none refused where it is 0
static unsigned int s_pass_refused;
static unsigned int s_passes;

static int pass_entered_given(PlatformPoolPass *pass)
{
    s_passes += 1u;
    if (s_passes == s_pass_refused)
    {
        return 0;
    }
    return platform_pool_pass_entered(pass);
}

// what the run writes to its output, the pipe 2, a piece at a time; its errors, the pipe 3, write nothing
static const char *s_run_text;
static unsigned long long s_run_size;
static unsigned long long s_run_at;

static unsigned long long spawn_read_given(const CapacityPipeHandleCtx *args)
{
    if ((args->pipe_handle != 2ULL) || (s_run_at >= s_run_size))
    {
        return 0ULL;
    }
    const unsigned long long left = s_run_size - s_run_at;
    const unsigned long long count = (left < args->capacity) ? left : args->capacity;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_run_text + s_run_at, .bytes = count});
    s_run_at += count;
    return count;
}

// whether the search finds a Python where the replay names none
static int s_python_found;

static int test_python_given(const CliTestRunsCfg *args)
{
    if (s_python_found)
    {
        mmgr_line_put(&(VerbaLinea){args->python, PATH_MAX_LEN, 0ULL}, "/found/python3");
    }
    return s_python_found;
}

static const DapMessageNs s_test_message = {.send = message_send_given, .itself = message_itself_given};
static const DapNsTable s_test_dap = {.ref = dap_ref_given, .unref = dap_unref_given};
static const WordsErrMsgNs s_test_words = {.spawn_feed = spawn_feed_given};
static const PipeHandleNs s_test_pipe = {.spawn_write = spawn_write_given};
static const SpawnedNs s_test_spawned = {
    .spawn_input_close = input_close_given, .spawn_wait = wait_given, .spawn_close = close_given};
static const ColsNs s_test_cols = {.spawn_kill = kill_given};
static const ThreadNs s_test_thread = {.thread_start = thread_start_given};
static const CapacityPipeHandleNs s_test_read = {.spawn_read = spawn_read_given};
static const CliTestRunsNs s_test_runs = {.test_python = test_python_given};
static const WakeNs s_test_wake = {
    .wake_all = wake_all_given, .wake_read = wake_read_given, .wake_wait_seen = wake_wait_seen_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
typedef struct CliRecordingDapReasonCtx CliRecordingDapReasonCtx;
static void(cli_replay_stopped_send)(const CliRecordingDapReasonCtx *args);

#define platform_pool_pass_entered pass_entered_given
#define wake_internal s_test_wake
#define dap_message s_test_message
#define debug_dap s_test_dap
#define words_err_msg_internal s_test_words
#define pipe_handle_internal s_test_pipe
#define spawned_internal s_test_spawned
#define cols_internal s_test_cols
#define thread_internal s_test_thread
#define capacity_pipe_handle_internal s_test_read
#define cli_test_runs s_test_runs
#define cli_replay_stopped_send(args_) cli_replay_stopped_send_source(args_)
#include "ui/cli/src/debug/recording_replay.c"
#include "ui/cli/src/debug/recording_replay_read.c"
#undef cli_replay_stopped_send
#undef platform_pool_pass_entered
#undef wake_internal
#undef dap_message
#undef debug_dap
#undef words_err_msg_internal
#undef pipe_handle_internal
#undef spawned_internal
#undef cols_internal
#undef thread_internal
#undef capacity_pipe_handle_internal
#undef cli_test_runs

static void cli_replay_stopped_send(const CliRecordingDapReasonCtx *args)
{
    said(args->reason);
}

// ---- the fixture ----

// the recorder's lines for a function `grow` called twice from the module. The second call raises, and no end follows
static const char s_lines[] =
    "[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n"
    "[\"line\",1,1,{},[]]\n[\"line\",1,5,{},[]]\n[\"call\",2,1,0,\"grow\",1]\n[\"line\",2,2,{\"n\":\"1\"},[]]\n"
    "[\"line\",2,3,{\"n\":\"2\"},[]]\n[\"return\",2,\"2\"]\n[\"line\",1,6,{\"a\":\"2\"},[]]\n"
    "[\"call\",3,1,0,\"grow\",1]\n[\"line\",3,2,{\"n\":\"2\"},[]]\n[\"line\",3,3,{\"n\":\"3\"},[]]\n"
    "[\"raise\",3,3,\"ValueError\",\"too big\"]\n[\"return\",3,\"None\"]\n[\"line\",1,7,{\"b\":\"3\"},[]]\n";

static char s_dir[PATH_MAX_LEN];

static Dap *const s_no_dap = EMBED_NULL;

// the file `name` of the case written with `text`, its path into `path`
static void recording_written(const char *name, const char *text, char *path)
{
    cli_unity_file(s_dir, name, text);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = name, .joined = path);
}

// the recorder's message that its run recorded `lines`, with `code` as its JSON: the recording read and served. The
// replay owns a recording's file once read, and a read removes the file of the recording before it. Thus each message
// writes a file of its own name
static void recorded(const char *lines, const char *code)
{
    static unsigned long long s_written;
    char name[32];
    VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&name_line, "out-");
    mmgr_line_decimal(&name_line, s_written, 1u);
    mmgr_line_put(&name_line, ".jsonl");
    (void)mmgr_line_finish(&name_line);
    s_written += 1ULL;
    char path[PATH_MAX_LEN];
    recording_written(name, lines, path);
    static char s_message[2u * PATH_MAX_LEN];
    VerbaLinea line = {s_message, EMBED_SIZEOF(s_message), 0ULL};
    // the path as JSON quotes it, a backslash of a Windows path written twice
    mmgr_line_put(&line, "{\"type\":\"orior\",\"event\":\"recorded\",\"out\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &line,
               .text_bytes = (const unsigned char *)path, .length = CLI_UNITY_LENGTH(path));
    mmgr_line_put(&line, ",\"code\":");
    mmgr_line_put(&line, code);
    mmgr_line_ch(&line, '}');
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_message, mmgr_line_finish(&line), &root);
    cli_recording_on_record(&(CliRecordingDapJsonCtx){.dap = s_no_dap, .json = json, .message = root});
}

// the message `id` with its code and count, as the console line shows it
static const char *message_of(const char *id, const char *code, unsigned long long count)
{
    static char s_text[512];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"code"},
                                           .values = (const char *const[]){code},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){count},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&line);
    return s_text;
}

// a breakpoint set on line 2 of the recorded file
static void breakpoint_set(void)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(cli_recording_path_internal.replay_key, CliRecordingPathCtx, .path = "/tree/a.py", .key = key);
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->break_files[0], .src = key, .bytes = CLI_UNITY_LENGTH(key) + 1ULL});
    s_cli_replay->break_lines[0][0] = 2u;
    s_cli_replay->break_count[0] = 1u;
    s_cli_replay->break_file_count = 1u;
}

// the program of the replay run under the recorder: what the call answers, why into `why`
static int run_started(char *why, unsigned long long capacity)
{
    VerbaLinea err_msg = {why, capacity, 0ULL};
    const int started = cli_recording_run(&(CliRecordingDapCtx){.dap = s_no_dap, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return started;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("recording_serve", s_dir);
    s_sent[0] = '\0';
    s_starts = 1;
    s_takes_shim = 1;
    s_code = 0LL;
    s_run_text = "";
    s_run_size = 0ULL;
    s_run_at = 0ULL;
    s_python_found = 1;
    s_threads_start = 0;
    s_started_count = 0u;
    s_pass_refused = 0u;
    s_passes = 0u;
    s_has_running = 0;
    // the replay's tree and program, and its Python
    char path[PATH_MAX_LEN];
    recording_written("r.jsonl", s_lines, path);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = path);
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->root, .src = "/tree", .bytes = 6u});
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->program, .src = "a.py", .bytes = 5u});
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->python, .src = "/usr/bin/python3", .bytes = 17u});
    s_cli_replay->break_file_count = 0u;
    s_cli_replay->on_raised = 0;
}

void tearDown(void)
{
    cli_recording_let_go();
}

// ---- cli_recording_run ----

void test_a_run_sends_its_output_a_line_at_a_time_then_its_recording_and_code(void)
{
    static const char s_written[] = "one\ntwo";
    s_run_text = s_written;
    s_run_size = EMBED_SIZEOF(s_written) - 1u;
    s_code = 3LL;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    CLI_TEST_ASSERT_CONTAINS("|shim|input-closed|ref|", s_sent);
    CLI_TEST_ASSERT_CONTAINS("\"category\":\"stdout\",\"output\":\"one\\n\"", s_sent);
    CLI_TEST_ASSERT_CONTAINS("\"category\":\"stdout\",\"output\":\"two\"", s_sent);
    CLI_TEST_ASSERT_CONTAINS("|waited|closed|itself|{\"type\":\"orior\",\"event\":\"recorded\",\"out\":", s_sent);
    CLI_TEST_ASSERT_CONTAINS(".jsonl\",\"code\":3}|unref", s_sent);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_going));
}

void test_a_run_that_a_signal_ended_has_no_code(void)
{
    s_code = -1LL;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    CLI_TEST_ASSERT_CONTAINS(",\"code\":null}", s_sent);
}

void test_a_line_past_its_room_goes_in_pieces(void)
{
    static char s_long[CLI_RECORDING_OUTPUT_LINE + 10u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = EMBED_SIZEOF(s_long)});
    s_run_text = s_long;
    s_run_size = EMBED_SIZEOF(s_long);
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    CLI_TEST_ASSERT_CONTAINS("\"output\":\"xxxxxxxxxx\"}}", s_sent);
}

void test_a_run_whose_program_does_not_start_names_its_python(void)
{
    s_starts = 0;
    char why[256];
    TEST_ASSERT_FALSE(run_started(why, EMBED_SIZEOF(why)));
    TEST_ASSERT_EQUAL_STRING("refused: /usr/bin/python3", why);
    CLI_TEST_ASSERT_NOT_CONTAINS("ref", s_sent);
}

void test_a_run_that_does_not_take_the_shim_is_killed_and_says_so(void)
{
    s_takes_shim = 0;
    char why[256];
    TEST_ASSERT_FALSE(run_started(why, EMBED_SIZEOF(why)));
    TEST_ASSERT_EQUAL_STRING("|shim|input-closed|killed|waited|closed", s_sent);
    char expected[256];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "recording-serve.cannot-give-shim",
                                           .out = &line,
                                           .names = (const char *const[]){"python"},
                                           .values = (const char *const[]){"/usr/bin/python3"},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, why);
}

void test_a_replay_with_no_python_takes_the_one_found_or_says_none_is(void)
{
    s_cli_replay->python[0] = '\0';
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    s_python_found = 0;
    s_sent[0] = '\0';
    TEST_ASSERT_FALSE(run_started(why, EMBED_SIZEOF(why)));
    TEST_ASSERT_EQUAL_STRING(command_line_message("profile.cannot-find-python-set"), why);
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}

// The errors' reader runs first and takes the pool's first pass, as its pipe ends at once. The output's reader takes
// the second, in its read where the run wrote a line and after it otherwise. The last reader's end takes the third
void test_a_pass_the_pool_refuses_in_a_read_sends_no_line_and_ends_the_run(void)
{
    static const char s_written[] = "one\n";
    s_run_text = s_written;
    s_run_size = EMBED_SIZEOF(s_written) - 1u;
    s_pass_refused = 2u;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    CLI_TEST_ASSERT_NOT_CONTAINS("stdout", s_sent);
    CLI_TEST_ASSERT_NOT_CONTAINS("waited", s_sent);
    CLI_TEST_ASSERT_NOT_CONTAINS("itself", s_sent);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_going));
}

void test_a_pass_the_pool_refuses_as_a_read_ends_ends_the_run(void)
{
    s_pass_refused = 2u;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    CLI_TEST_ASSERT_NOT_CONTAINS("waited", s_sent);
    CLI_TEST_ASSERT_NOT_CONTAINS("itself", s_sent);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_going));
}

void test_a_pass_the_pool_refuses_to_the_last_reader_ends_the_run_unwaited(void)
{
    s_pass_refused = 3u;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    TEST_ASSERT_EQUAL_STRING("|shim|input-closed|ref", s_sent);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_going));
}

// ---- cli_recording_run_kill and cli_recording_run_end ----

void test_the_end_of_a_run_on_its_threads_kills_it_and_waits_for_its_readers(void)
{
    s_threads_start = 1;
    s_code = 5LL;
    char why[256];
    TEST_ASSERT_TRUE(run_started(why, EMBED_SIZEOF(why)));
    TEST_ASSERT_EQUAL_STRING("|shim|input-closed|ref", s_sent);
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_going));
    cli_recording_run_end();
    CLI_TEST_ASSERT_CONTAINS("|shim|input-closed|ref|killed|waiting|waited|closed|itself|", s_sent);
    // the kill ended the run, and so its code is none
    CLI_TEST_ASSERT_CONTAINS(",\"code\":null}|unref", s_sent);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_going));
}

void test_a_run_that_goes_on_is_killed_and_one_that_ended_is_not(void)
{
    s_has_running = 1;
    cli_recording_run_kill();
    TEST_ASSERT_EQUAL_STRING("|killed", s_sent);
    TEST_ASSERT_FALSE(s_has_running);
    cli_recording_run_end();
    TEST_ASSERT_EQUAL_STRING("|killed", s_sent);
}

// ---- cli_recording_on_record ----

void test_a_recording_with_its_end_stops_at_its_start_and_says_its_code(void)
{
    recorded("[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n"
             "[\"line\",1,1,{},[]]\n[\"end\",4]\n",
             "9");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-code", "4", 1ULL), s_sent);
    CLI_TEST_ASSERT_CONTAINS("|start", s_sent);
    TEST_ASSERT_EQUAL_UINT(0u, s_cli_replay->at);
}

void test_a_recording_with_no_end_takes_the_code_of_the_message(void)
{
    recorded(s_lines, "-2");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-code", "-2", 8ULL), s_sent);
    s_sent[0] = '\0';
    recorded(s_lines, "7");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-code", "7", 8ULL), s_sent);
}

void test_a_code_that_is_not_a_whole_number_of_19_digits_or_fewer_is_unknown(void)
{
    recorded(s_lines, "null");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-unknown", "0", 8ULL), s_sent);
    s_sent[0] = '\0';
    recorded(s_lines, "\"3\"");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-unknown", "0", 8ULL), s_sent);
    s_sent[0] = '\0';
    recorded(s_lines, "12345678901234567890");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-unknown", "0", 8ULL), s_sent);
    s_sent[0] = '\0';
    recorded(s_lines, "1.5");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-exit-unknown", "0", 8ULL), s_sent);
}

void test_a_recording_cut_short_says_it_holds_the_first_lines(void)
{
    static char s_cut[EMBED_SIZEOF(s_lines) + 16u];
    VerbaLinea line = {s_cut, EMBED_SIZEOF(s_cut), 0ULL};
    mmgr_line_put(&line, s_lines);
    mmgr_line_put(&line, "[\"cut\"]\n");
    (void)mmgr_line_finish(&line);
    recorded(s_cut, "0");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.recorded-first", "0", 8ULL), s_sent);
}

void test_an_empty_recording_says_nothing_ran_and_ends_the_session(void)
{
    recorded("[\"end\",0]\n", "0");
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.nothing-recorded", "0", 0ULL), s_sent);
    CLI_TEST_ASSERT_CONTAINS("|{\"type\":\"event\",\"event\":\"terminated\",\"body\":{}}", s_sent);
    CLI_TEST_ASSERT_NOT_CONTAINS("|start", s_sent);
}

void test_a_recording_stops_at_its_first_breakpoint(void)
{
    breakpoint_set();
    recorded(s_lines, "0");
    CLI_TEST_ASSERT_CONTAINS("|breakpoint", s_sent);
    TEST_ASSERT_EQUAL_UINT(2u, s_cli_replay->at);
}

void test_a_recording_stops_at_its_first_raise_where_raises_stop_it(void)
{
    s_cli_replay->on_raised = 1;
    recorded(s_lines, "0");
    CLI_TEST_ASSERT_CONTAINS("|exception", s_sent);
    TEST_ASSERT_EQUAL_UINT(6u, s_cli_replay->at);
}

void test_a_raise_on_a_breakpoints_line_stops_there_as_the_breakpoint(void)
{
    breakpoint_set();
    s_cli_replay->on_raised = 1;
    recorded("[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n"
             "[\"line\",1,1,{},[]]\n[\"call\",2,1,0,\"grow\",1]\n[\"line\",2,2,{},[]]\n"
             "[\"raise\",2,2,\"ValueError\",\"too big\"]\n[\"return\",2,\"None\"]\n[\"line\",1,7,{},[]]\n",
             "0");
    CLI_TEST_ASSERT_CONTAINS("|breakpoint", s_sent);
    TEST_ASSERT_EQUAL_UINT(1u, s_cli_replay->at);
}

void test_a_message_that_names_no_recording_says_nothing_ran(void)
{
    static const char s_message[] = "{\"type\":\"orior\",\"event\":\"recorded\",\"code\":0}";
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_message, EMBED_SIZEOF(s_message) - 1u, &root);
    cli_recording_on_record(&(CliRecordingDapJsonCtx){.dap = s_no_dap, .json = json, .message = root});
    CLI_TEST_ASSERT_CONTAINS(message_of("recording-serve.nothing-recorded", "0", 0ULL), s_sent);
    CLI_TEST_ASSERT_CONTAINS("|{\"type\":\"event\",\"event\":\"terminated\",\"body\":{}}", s_sent);
}
