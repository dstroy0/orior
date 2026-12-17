// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_dap.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/dap.c
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/debug/dap_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The messages that the test's adapter writes, read one at a time. The read gives the reason at their end, NULL for
// an end with none
static const char *s_messages[8];
static unsigned int s_message_count;
static unsigned int s_message_at;
static const char *s_refusal;
// what the test's writer sent last, how many sends it took, and whether it refuses the next one
static char s_sent[1024];
static unsigned int s_sends;
static int s_send_fails;
// a call that runs after each send, which a case sets to answer what it sent
static void (*s_after_send)(void);
// whether a reader's thread starts, and how many starts the call asked for
static int s_thread_runs;
static unsigned int s_threads;
// the lines that the test's adapter writes to its errors
static const char *s_lines[4];
static unsigned int s_line_count;
// How many times each end ran: a group killed, a socket ended, a wait, and a close of the program and of the socket.
// Also the let-go of an adapter in impero, and the bounded wait of the program's end
static unsigned int s_group_kills;
static unsigned int s_socket_ends;
static unsigned int s_waits;
static unsigned int s_spawn_closes;
static unsigned int s_socket_closes;
static unsigned int s_let_gos;
static unsigned int s_ended_within;
// whether the pool refuses a reader's pass
static int s_pass_refused;
// the hook that the first place taken added to the close of the pool, and how many it added
static void (*s_hook)(void);
static unsigned int s_hooks;
// the test's clock, in milliseconds, and how far each read moves it
static unsigned long long s_now;
static unsigned long long s_step;
// the events that the adapter gave: their count, the last one's name, and the first one's name and body
static unsigned int s_emits;
static char s_event[256];
static char s_first_event[256];
static char s_first_body[256];

static char *message_given(const CliLspReaderSizeCfg *args)
{
    if (s_message_at >= s_message_count)
    {
        if (s_refusal != NULL)
        {
            mmgr_line_put(args->err_msg, s_refusal);
        }
        return NULL;
    }
    const char *const text = s_messages[s_message_at];
    s_message_at += 1u;
    const unsigned long long size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->persistent_buf_alloc(size + 1ULL, args->owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size + 1ULL});
    *args->size = size;
    return cell;
}

static int send_given(const CliLspWriterLockCfg *args)
{
    if (s_send_fails)
    {
        mmgr_line_put(args->err_msg, "the pipe closed");
        return 0;
    }
    VerbaLinea line = {s_sent, sizeof(s_sent), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put_n(&line, args->parts[at].bytes, args->parts[at].size);
    }
    (void)mmgr_line_finish(&line);
    s_sends += 1u;
    if (s_after_send != NULL)
    {
        s_after_send();
    }
    return 1;
}

static int thread_given(const CliThreadCtx *args)
{
    (void)args;
    s_threads += 1u;
    return s_thread_runs;
}

static void lines_given(const CliSpawnLinesCtx *args)
{
    for (unsigned int at = 0u; at < s_line_count; at += 1u)
    {
        args->each(args->context, s_lines[at], CLI_UNITY_LENGTH(s_lines[at]));
    }
}

static void group_kill_given(const CliColsCtx *args)
{
    (void)args;
    s_group_kills += 1u;
}

static void socket_end_given(const CliSockCtx *args)
{
    (void)args;
    s_socket_ends += 1u;
}

static long long spawn_wait_given(const CliSpawnedCtx *args)
{
    (void)args;
    s_waits += 1u;
    return 0LL;
}

static void spawn_close_given(const CliSpawnedCtx *args)
{
    (void)args;
    s_spawn_closes += 1u;
}

static void socket_close_given(const CliErrMsgCtx *args)
{
    (void)args;
    s_socket_closes += 1u;
}

static void let_go_given(const CliDapCtx *args)
{
    (void)args;
    s_let_gos += 1u;
}

static int at_close_given(void (*hook)(void))
{
    s_hook = hook;
    s_hooks += 1u;
    return 1;
}

static int ended_within_given(const PlatformProgram *program, unsigned long long microseconds)
{
    (void)program;
    (void)microseconds;
    s_ended_within += 1u;
    return 1;
}

static int pass_given(PlatformPoolPass *pass)
{
    return s_pass_refused ? 0 : platform_pool_pass_entered(pass);
}

static unsigned long long clock_given(void)
{
    s_now += s_step;
    return s_now;
}

static void emit_given(void *context, const char *event, const char *body, unsigned long long size)
{
    (void)context;
    s_emits += 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_event, .src = event, .cap = sizeof(s_event)});
    if (s_emits == 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_first_event, .src = event, .cap = sizeof(s_first_event)});
        VerbaLinea line = {s_first_body, sizeof(s_first_body), 0ULL};
        mmgr_line_put_n(&line, body, size);
        (void)mmgr_line_finish(&line);
    }
}

static const CliLspReaderSizeNs s_test_reader = {.message_alloc = message_given};
static const CliLspWriterLockNs s_test_writer = {.send_parts = send_given};
static const CliThreadNs s_test_threads = {.thread_start = thread_given};
static const CliSpawnLinesNs s_test_lines = {.read = lines_given};
static const CliColsNs s_test_cols = {.spawn_group_kill = group_kill_given};
static const CliSockNs s_test_sock = {.socket_end = socket_end_given};
static const CliSpawnedNs s_test_spawned = {.spawn_wait = spawn_wait_given, .spawn_close = spawn_close_given};
static const CliErrMsgNs s_test_err_msg = {.socket_close = socket_close_given};
static const CliDapNs s_test_dap = {
    .readers_start = cli_dap_readers_start, .end = cli_dap_end, .within_let_go = let_go_given};

// the source compiled here, with the test's reader, writer, threads, lines, ends, pool, hook and clock
#define cli_lsp_reader_size s_test_reader
#define cli_lsp_writer_lock s_test_writer
#define cli_thread_internal s_test_threads
#define cli_spawn_lines_internal s_test_lines
#define cli_cols_internal s_test_cols
#define cli_sock_internal s_test_sock
#define cli_spawned_internal s_test_spawned
#define cli_err_msg_internal s_test_err_msg
#define cli_dap_internal s_test_dap
#define platform_at_close at_close_given
#define platform_program_ended_within ended_within_given
#define platform_pool_pass_entered pass_given
#define cli_clock_milliseconds clock_given
#include "ui/cli/src/debug/dap.c"
#undef cli_lsp_reader_size
#undef cli_lsp_writer_lock
#undef cli_thread_internal
#undef cli_spawn_lines_internal
#undef cli_cols_internal
#undef cli_sock_internal
#undef cli_spawned_internal
#undef cli_err_msg_internal
#undef cli_dap_internal
#undef platform_at_close
#undef platform_program_ended_within
#undef platform_pool_pass_entered
#undef cli_clock_milliseconds

// what a call says of why it failed
static char s_why[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};
// the adapter that the case's answer goes to, and the answer that a send gets, NULL for none
static CliDap *s_dap;
static const char *s_answer;

// the messages that the test's adapter writes, in turn
static void messages_given(const char *const *messages, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_messages[at] = messages[at];
    }
    s_message_count = count;
    s_message_at = 0u;
}

// an adapter of `type` in a place of its own, whose events the test takes
static CliDap *dap_made(unsigned int type)
{
    CliDap *const dap = cli_dap_position_alloc();
    TEST_ASSERT_NOT_NULL(dap);
    dap->type = type;
    dap->emit = emit_given;
    dap->context = NULL;
    s_dap = dap;
    return dap;
}

// what the adapter wrote, read to its end on the caller's thread, with what it wrote to its errors where `complaints`
static void read_through(CliDap *dap, int complaints)
{
    EMBED_CALL(cli_dap_readers_start, CliDapCtx, .dap = dap, .complaints = complaints);
}

// the text of what `err` holds, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// a request of `command` sent with no arguments: its sequence number
static unsigned long long sent(CliDap *dap, const char *command)
{
    unsigned long long seq = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_on_send, CliDapErrMsgCommandCfg, .dap = dap, .command = command,
                                .arguments = NULL, .length = 0ULL, .seq_pointer = &seq, .err_msg = &s_err));
    return seq;
}

// the answer to the request of `seq` waited for: whether it succeeded, its answer into `answer`
static int waited(CliDap *dap, unsigned long long seq, CliLspAnswer *answer)
{
    return EMBED_CALL(cli_dap_wait, CliDapErrMsgCommandSeqCfg, .dap = dap, .command = "threads", .seq = seq,
                      .wait = 0ULL, .answer = answer, .err_msg = &s_err);
}

// the answer that s_answer names, read as the adapter's response to the request just sent
static void answered_now(void)
{
    if (s_answer == NULL)
    {
        return;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_answer);
    char *const cell = g_platform_guard->persistent_buf_alloc(size + 1ULL, g_cli_debug_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_answer, .bytes = size + 1ULL});
    if (!EMBED_CALL(dap_response, DapCtx, .dap = s_dap, .message = cell, .size = size))
    {
        g_platform_guard->buf_release(cell, g_cli_debug_owner);
    }
}

// whether what the writer sent last holds `part`
static int sent_holds(const char *part)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_sent, .cap = sizeof(s_sent), .other = part,
                                          .other_cap = CLI_POOL_BYTES}) != NULL;
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = g_cli_daps, .val = 0, .bytes = sizeof(g_cli_daps)});
    s_message_count = 0u;
    s_message_at = 0u;
    s_refusal = NULL;
    s_sent[0] = '\0';
    s_sends = 0u;
    s_send_fails = 0;
    s_after_send = NULL;
    s_thread_runs = 0;
    s_threads = 0u;
    s_line_count = 0u;
    s_group_kills = 0u;
    s_socket_ends = 0u;
    s_waits = 0u;
    s_spawn_closes = 0u;
    s_socket_closes = 0u;
    s_let_gos = 0u;
    s_ended_within = 0u;
    s_pass_refused = 0;
    s_now = 1000ULL;
    s_step = 0ULL;
    s_emits = 0u;
    s_event[0] = '\0';
    s_first_event[0] = '\0';
    s_first_body[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
    s_dap = NULL;
    s_answer = NULL;
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_place_is_taken_referenced_once_and_empty_until_every_place_is_in_use(void)
{
    CliDap *taken[CLI_DAPS_MAX];
    for (unsigned int at = 0u; at < CLI_DAPS_MAX; at += 1u)
    {
        taken[at] = cli_dap_position_alloc();
        TEST_ASSERT_NOT_NULL(taken[at]);
        TEST_ASSERT_EQUAL_UINT(1u, taken[at]->refs);
        TEST_ASSERT_EQUAL_UINT64(1ULL, taken[at]->next);
        TEST_ASSERT_FALSE(taken[at]->ended);
    }
    TEST_ASSERT_NULL(cli_dap_position_alloc());
    // the hook that ends each adapter at the close of the pool goes in once, for the first place taken
    TEST_ASSERT_EQUAL_UINT(1u, s_hooks);
    TEST_ASSERT_NOT_NULL(s_hook);
}

void test_the_close_of_the_pool_ends_each_adapter_that_runs(void)
{
    (void)cli_dap_position_alloc();
    CliDap *const program = &g_cli_daps[0];
    program->type = CLI_DAP_PROGRAM;
    program->socket.handle = 3ULL;
    program->spawned.process = 7ULL;
    CliDap *const ended = cli_dap_position_alloc();
    ended->type = CLI_DAP_PROGRAM;
    ended->ended = 1;
    ended->spawned.process = 8ULL;
    CliDap *const connected = cli_dap_position_alloc();
    connected->type = CLI_DAP_SOCKET;
    s_hook();
    TEST_ASSERT_EQUAL_UINT(1u, s_socket_ends);
    TEST_ASSERT_EQUAL_UINT(1u, s_group_kills);
}

void test_an_event_goes_to_the_adapters_receiver_with_its_body(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    messages_given((const char *const[]){"{\"type\":\"event\",\"event\":\"stopped\",\"body\":{\"reason\":\"step\"}}",
                                         "{\"type\":\"event\",\"event\":\"initialized\"}"},
                   2u);
    read_through(dap, 0);
    // the two events, then the adapter's stop at the end of what it wrote
    TEST_ASSERT_EQUAL_UINT(3u, s_emits);
    TEST_ASSERT_EQUAL_STRING("stopped", s_first_event);
    TEST_ASSERT_EQUAL_STRING("{\"reason\":\"step\"}", s_first_body);
    TEST_ASSERT_EQUAL_STRING("adapterStopped", s_event);
    TEST_ASSERT_EQUAL_UINT(1u, s_threads);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&dap->read_state));
}

void test_an_event_with_no_name_or_body_goes_with_an_empty_name_and_null(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    messages_given((const char *const[]){"{\"type\":\"event\"}"}, 1u);
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(2u, s_emits);
    TEST_ASSERT_EQUAL_STRING("", s_first_event);
    TEST_ASSERT_EQUAL_STRING("null", s_first_body);
}

void test_a_successful_response_passes_its_body_to_the_request_that_waits(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "threads");
    TEST_ASSERT_EQUAL_UINT64(1ULL, seq);
    TEST_ASSERT_TRUE(sent_holds("\"command\":\"threads\",\"arguments\":{}"));
    messages_given(
        (const char *const[]){
            "{\"type\":\"response\",\"request_seq\":1,\"success\":true,\"body\":{\"threads\":[]}}"},
        1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_TRUE(waited(dap, seq, &answer));
    TEST_ASSERT_NOT_NULL(answer.message);
    TEST_ASSERT_EQUAL_UINT64(14ULL, answer.size);
    TEST_ASSERT_EQUAL_STRING("{\"threads\":[]}", answer.text);
    g_platform_guard->buf_release(answer.message, g_cli_debug_owner);
}

void test_a_successful_response_with_no_body_answers_null(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "next");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":true}"}, 1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_TRUE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_UINT64(4ULL, answer.size);
    TEST_ASSERT_EQUAL_STRING("null", answer.text);
    g_platform_guard->buf_release(answer.message, g_cli_debug_owner);
}

void test_a_failed_response_gives_the_format_of_its_bodys_error(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "launch");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":false,\"body\":{"
                                         "\"error\":{\"format\":\"no such program\"}}}"},
                   1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_NULL(answer.message);
    TEST_ASSERT_EQUAL_STRING("no such program", why_read());
}

void test_a_failed_response_with_no_format_gives_its_message(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "launch");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":false,\"message\":"
                                         "\"not now\",\"body\":{}}"},
                   1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING("not now", why_read());
}

void test_a_failed_response_that_says_nothing_is_a_refusal(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "launch");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":false}"}, 1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING(cli_message("dap.adapter-refused"), why_read());
}

void test_a_response_whose_request_number_is_not_whole_answers_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "threads");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":\"x\",\"success\":true}",
                                         "{\"type\":\"response\",\"request_seq\":99999999999999999999999,\"success\":true}",
                                         "{\"type\":\"response\",\"success\":true}",
                                         "{\"type\":\"response\",\"request_seq\":5,\"success\":true}"},
                   4u);
    read_through(dap, 0);
    // none answered the request, and the end of the adapter's output then told it that the adapter stopped
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING(cli_message("dap.adapter-stopped"), why_read());
}

void test_a_request_of_the_adapters_own_is_refused(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    messages_given((const char *const[]){"{\"seq\":7,\"type\":\"request\",\"command\":\"runInTerminal\"}"}, 1u);
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(1u, s_sends);
    TEST_ASSERT_TRUE(sent_holds("{\"seq\":1000001,\"type\":\"response\",\"request_seq\":7,\"success\":false,"
                                "\"command\":\"runInTerminal\",\"message\":\"impero runs the program through the "
                                "adapter\"}"));
}

void test_a_refused_request_with_no_number_or_command_names_null(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    messages_given((const char *const[]){"{\"type\":\"request\"}", "{\"type\":\"request\"}"}, 2u);
    read_through(dap, 0);
    // each refusal takes the next number past the client's own
    TEST_ASSERT_EQUAL_UINT(2u, s_sends);
    TEST_ASSERT_TRUE(sent_holds("{\"seq\":1000002,\"type\":\"response\",\"request_seq\":null,\"success\":false,"
                                "\"command\":null,"));
}

void test_a_message_of_no_type_that_the_call_knows_is_let_go(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    messages_given((const char *const[]){"{\"seq\":1}", "{\"type\":\"a type longer than thirty-two bytes, read as none\"}",
                                         "{\"type\":\"other\"}"},
                   3u);
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(1u, s_emits);
    TEST_ASSERT_EQUAL_UINT(0u, s_sends);
}

void test_a_refused_read_ends_the_adapters_group_and_tells_each_request_why(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    dap->spawned.process = 9ULL;
    const unsigned long long seq = sent(dap, "threads");
    s_refusal = "the frame was too long";
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(1u, s_group_kills);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING("the frame was too long", why_read());
}

void test_a_refused_read_of_an_adapter_with_no_process_kills_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    s_refusal = "the frame was too long";
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
}

void test_a_reader_that_the_pool_refuses_a_pass_counts_its_end_alone(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    s_pass_refused = 1;
    messages_given((const char *const[]){"{\"type\":\"event\",\"event\":\"stopped\"}"}, 1u);
    read_through(dap, 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    TEST_ASSERT_EQUAL_UINT(0u, s_message_at);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&dap->read_state));
}

void test_a_reader_whose_thread_starts_reads_there_and_counts_as_reading(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    s_thread_runs = 1;
    read_through(dap, 1);
    // both readers started on threads of their own, and neither ended yet
    TEST_ASSERT_EQUAL_UINT(2u, s_threads);
    TEST_ASSERT_EQUAL_UINT32(2u, EMBED_ATOMIC_LOAD(&dap->read_state));
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
}

void test_the_adapters_errors_are_kept_trimmed_and_the_last_line_reports_why(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    s_lines[0] = "  warming up  ";
    s_lines[1] = "fatal: no gdb\r";
    s_line_count = 2u;
    read_through(dap, 1);
    TEST_ASSERT_EQUAL_UINT64(25ULL, dap->complaint_size);
    char last[64];
    VerbaLinea out = {last, sizeof(last), 0ULL};
    EMBED_CALL(cli_dap_complaint, CliDapCfg, .dap = dap, .out = &out);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("fatal: no gdb", last);
}

void test_an_adapter_that_wrote_no_errors_reports_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    char last[64];
    VerbaLinea out = {last, sizeof(last), 0ULL};
    EMBED_CALL(cli_dap_complaint, CliDapCfg, .dap = dap, .out = &out);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("", last);
}

void test_the_kept_errors_are_cut_to_their_last_bytes_at_a_characters_start(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    // 2000 two-byte characters, then 199 bytes of one: past the capacity by 105, which lands inside a character
    static char wide[4001];
    for (unsigned int at = 0u; at < 4000u; at += 2u)
    {
        wide[at] = (char)0xc3;
        wide[at + 1u] = (char)0xa9;
    }
    wide[4000] = '\0';
    static char narrow[200];
    memor.set(&(MemoriaCfg){.dst = narrow, .val = 'b', .bytes = 199u});
    narrow[199] = '\0';
    s_lines[0] = wide;
    s_lines[1] = narrow;
    s_line_count = 2u;
    read_through(dap, 1);
    TEST_ASSERT_EQUAL_UINT64(4095ULL, dap->complaint_size);
    TEST_ASSERT_EQUAL_HEX8(0xc3u, (unsigned char)dap->complaint[0]);
}

void test_a_request_with_null_arguments_sends_an_empty_object_and_given_ones_as_they_are(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    unsigned long long seq = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_on_send, CliDapErrMsgCommandCfg, .dap = dap, .command = "pause",
                                .arguments = "null", .length = 4ULL, .seq_pointer = &seq, .err_msg = &s_err));
    TEST_ASSERT_TRUE(sent_holds("{\"seq\":1,\"type\":\"request\",\"command\":\"pause\",\"arguments\":{}}"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_on_send, CliDapErrMsgCommandCfg, .dap = dap, .command = "pause",
                                .arguments = "nul!", .length = 4ULL, .seq_pointer = &seq, .err_msg = &s_err));
    TEST_ASSERT_TRUE(sent_holds("\"arguments\":nul!}"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_on_send, CliDapErrMsgCommandCfg, .dap = dap, .command = "pause",
                                .arguments = "{\"threadId\":1}", .length = 14ULL, .seq_pointer = &seq,
                                .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT64(3ULL, seq);
    TEST_ASSERT_TRUE(sent_holds("\"arguments\":{\"threadId\":1}}"));
}

void test_a_request_past_the_waiters_is_refused(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        dap->waiters[at].state = CLI_DAP_WAIT_ASKED;
    }
    unsigned long long seq = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_on_send, CliDapErrMsgCommandCfg, .dap = dap, .command = "pause",
                                 .arguments = NULL, .length = 0ULL, .seq_pointer = &seq, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(cli_message("dap.no-more-requests-wait"), why_read());
    TEST_ASSERT_EQUAL_UINT(0u, s_sends);
}

void test_a_request_that_does_not_send_waits_on_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    s_send_fails = 1;
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_request, CliDapErrMsgCfg, .dap = dap, .command = "pause", .arguments = NULL,
                                 .length = 0ULL, .wait = 1000ULL, .answer = &answer, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("the pipe closed", why_read());
    TEST_ASSERT_EQUAL_UINT(CLI_DAP_WAIT_NONE, dap->waiters[0].state);
}

void test_a_request_answered_as_it_is_sent_gives_its_answer(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    s_answer = "{\"type\":\"response\",\"request_seq\":1,\"success\":true,\"body\":{\"ok\":1}}";
    s_after_send = answered_now;
    CliLspAnswer answer;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_request, CliDapErrMsgCfg, .dap = dap, .command = "pause", .arguments = NULL,
                                .length = 0ULL, .wait = 1000ULL, .answer = &answer, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("{\"ok\":1}", answer.text);
    g_platform_guard->buf_release(answer.message, g_cli_debug_owner);
    // a second response to the same request finds no request that waits
    s_after_send = NULL;
    answered_now();
}

void test_a_request_that_no_answer_reaches_in_time_says_so(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    (void)sent(dap, "threads");
    s_step = 5000ULL;
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_wait, CliDapErrMsgCommandSeqCfg, .dap = dap, .command = "threads", .seq = 1ULL,
                                 .wait = 2000ULL, .answer = &answer, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("threads did not answer in 2 s", why_read());
    TEST_ASSERT_EQUAL_UINT(CLI_DAP_WAIT_NONE, dap->waiters[0].state);
}

void test_a_wait_on_a_request_never_sent_says_it_did_not_answer(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, 42ULL, &answer));
    TEST_ASSERT_EQUAL_STRING("threads did not answer in 0 s", why_read());
}

void test_a_stop_ends_the_program_that_the_session_ends(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    dap->ends_program = 1;
    dap->spawned.process = 5ULL;
    s_step = 5000ULL;
    EMBED_CALL(cli_dap_stop, CliDapCfg, .dap = dap);
    TEST_ASSERT_TRUE(sent_holds("\"command\":\"disconnect\",\"arguments\":{\"terminateDebuggee\":true}"));
    TEST_ASSERT_EQUAL_UINT(1u, s_ended_within);
    TEST_ASSERT_EQUAL_UINT(1u, s_group_kills);
    TEST_ASSERT_EQUAL_UINT(1u, s_waits);
    TEST_ASSERT_TRUE(dap->ended);
}

void test_a_stop_of_a_connection_lets_the_program_go_and_ends_the_socket(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    dap->socket.handle = 4ULL;
    s_step = 5000ULL;
    EMBED_CALL(cli_dap_stop, CliDapCfg, .dap = dap);
    TEST_ASSERT_TRUE(sent_holds("{\"terminateDebuggee\":false}"));
    TEST_ASSERT_EQUAL_UINT(0u, s_ended_within);
    TEST_ASSERT_EQUAL_UINT(1u, s_socket_ends);
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
}

void test_the_end_of_an_adapter_in_impero_lets_its_queues_go(void)
{
    CliDap *const dap = dap_made(CLI_DAP_WITHIN);
    EMBED_CALL(cli_dap_end, CliDapCtx, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(1u, s_let_gos);
}

void test_the_end_of_a_program_already_ended_waits_on_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    dap->spawned.process = 5ULL;
    dap->ended = 1;
    EMBED_CALL(cli_dap_end, CliDapCtx, .dap = dap);
    CliDap *const none = dap_made(CLI_DAP_PROGRAM);
    EMBED_CALL(cli_dap_end, CliDapCtx, .dap = none);
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
    TEST_ASSERT_EQUAL_UINT(0u, s_waits);
}

void test_the_last_reference_ends_the_adapter_and_frees_its_place(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    dap->socket.handle = 4ULL;
    EMBED_CALL(cli_dap_ref, CliDapCfg, .dap = dap);
    EMBED_CALL(cli_dap_unref, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_socket_ends);
    TEST_ASSERT_TRUE(dap->reserved);
    // an answer that no request took goes back as the place frees
    dap->waiters[3].answer.message = g_platform_guard->persistent_buf_alloc(16ULL, g_cli_debug_owner);
    TEST_ASSERT_NOT_NULL(dap->waiters[3].answer.message);
    EMBED_CALL(cli_dap_unref, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(1u, s_socket_ends);
    TEST_ASSERT_EQUAL_UINT(1u, s_socket_closes);
    TEST_ASSERT_EQUAL_UINT(1u, s_spawn_closes);
    TEST_ASSERT_NULL(dap->waiters[3].answer.message);
    TEST_ASSERT_FALSE(dap->reserved);
}

void test_the_last_reference_of_a_connection_closes_no_program(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    EMBED_CALL(cli_dap_unref, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(1u, s_socket_closes);
    TEST_ASSERT_EQUAL_UINT(0u, s_spawn_closes);
    TEST_ASSERT_FALSE(dap->reserved);
}

void test_the_last_reference_keeps_the_place_of_an_adapter_whose_reader_still_reads(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    EMBED_ATOMIC_STORE(&dap->read_state, 1u);
    s_step = 10000ULL;
    EMBED_CALL(cli_dap_unref, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_socket_closes);
    TEST_ASSERT_TRUE(dap->reserved);
}

void test_the_close_of_the_pool_kills_no_program_that_has_no_process(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    (void)dap;
    s_hook();
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
}

void test_a_second_response_to_an_answered_request_answers_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "threads");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":true,\"body\":1}",
                                         "{\"type\":\"response\",\"request_seq\":1,\"success\":true,\"body\":2}"},
                   2u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_TRUE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING("1", answer.text);
    g_platform_guard->buf_release(answer.message, g_cli_debug_owner);
}

void test_a_success_of_four_bytes_that_is_not_true_is_a_failure(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "threads");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"success\":null}"}, 1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING(cli_message("dap.adapter-refused"), why_read());
}

void test_a_line_of_spaces_alone_is_kept_as_an_empty_line(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    s_lines[0] = " \t ";
    s_line_count = 1u;
    read_through(dap, 1);
    TEST_ASSERT_EQUAL_UINT64(1ULL, dap->complaint_size);
    TEST_ASSERT_EQUAL_CHAR('\n', dap->complaint[0]);
}

void test_kept_errors_cut_inside_one_character_keep_the_line_end_after_it(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    // bytes that each continue a character, past the capacity: the cut passes each of them to the line's end
    static char tails[4101];
    memor.set(&(MemoriaCfg){.dst = tails, .val = 0xa9, .bytes = 4100u});
    tails[4100] = '\0';
    s_lines[0] = tails;
    s_line_count = 1u;
    read_through(dap, 1);
    TEST_ASSERT_EQUAL_UINT64(1ULL, dap->complaint_size);
    TEST_ASSERT_EQUAL_CHAR('\n', dap->complaint[0]);
}

void test_a_wait_passes_the_waiters_of_other_requests(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    (void)sent(dap, "threads");
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, 42ULL, &answer));
    TEST_ASSERT_EQUAL_UINT(CLI_DAP_WAIT_ASKED, dap->waiters[0].state);
}

void test_a_wait_sleeps_on_the_wake_until_its_time_ends(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    (void)sent(dap, "threads");
    // the first read of the clock leaves a millisecond of the wait, and the next is past it
    s_step = 1999ULL;
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_wait, CliDapErrMsgCommandSeqCfg, .dap = dap, .command = "threads", .seq = 1ULL,
                                 .wait = 2000ULL, .answer = &answer, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("threads did not answer in 2 s", why_read());
}

void test_a_stop_of_a_program_with_no_process_waits_on_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    s_step = 5000ULL;
    EMBED_CALL(cli_dap_stop, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_ended_within);
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
}

void test_the_last_reference_sleeps_on_the_wake_while_its_reader_reads(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    EMBED_ATOMIC_STORE(&dap->read_state, 1u);
    // the first read of the clock leaves a millisecond of the wait, and the next is past it
    s_step = 4999ULL;
    EMBED_CALL(cli_dap_unref, CliDapCfg, .dap = dap);
    TEST_ASSERT_TRUE(dap->reserved);
}

void test_a_response_with_no_success_is_a_failure(void)
{
    CliDap *const dap = dap_made(CLI_DAP_SOCKET);
    const unsigned long long seq = sent(dap, "threads");
    messages_given((const char *const[]){"{\"type\":\"response\",\"request_seq\":1,\"message\":\"busy\"}"}, 1u);
    read_through(dap, 0);
    CliLspAnswer answer;
    TEST_ASSERT_FALSE(waited(dap, seq, &answer));
    TEST_ASSERT_EQUAL_STRING("busy", why_read());
}

void test_a_stop_of_a_program_that_ended_waits_on_nothing(void)
{
    CliDap *const dap = dap_made(CLI_DAP_PROGRAM);
    dap->spawned.process = 5ULL;
    dap->ended = 1;
    s_step = 5000ULL;
    EMBED_CALL(cli_dap_stop, CliDapCfg, .dap = dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_ended_within);
    TEST_ASSERT_EQUAL_UINT(0u, s_group_kills);
}
