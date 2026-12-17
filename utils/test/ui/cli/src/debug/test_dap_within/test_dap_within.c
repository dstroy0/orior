// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_dap_within.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/dap_within.c
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/debug/dap_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether the serve's thread starts, and how many times the readers of an adapter started
static int s_thread_runs;
static unsigned int s_readers;
// whether the pool refuses the serve's pass
static int s_pass_refused;

static int thread_given(const CliThreadCtx *args)
{
    (void)args;
    return s_thread_runs;
}

static void readers_given(const CliDapCtx *args)
{
    (void)args;
    s_readers += 1u;
}

static int pass_given(PlatformPoolPass *pass)
{
    return s_pass_refused ? 0 : platform_pool_pass_entered(pass);
}

static const CliThreadNs s_test_threads = {.thread_start = thread_given};
static const CliDapNs s_test_dap = {
    .readers_start = readers_given, .end = cli_dap_end, .within_let_go = cli_dap_within_let_go};

// the source compiled here, with the test's thread, readers and pool
#define cli_thread_internal s_test_threads
#define cli_dap_internal s_test_dap
#define platform_pool_pass_entered pass_given
#include "ui/cli/src/debug/dap_within.c"
#undef cli_thread_internal
#undef cli_dap_internal
#undef platform_pool_pass_entered

// the requests that the adapter served, each after a bar, how many, and whether the serve goes on after each
static char s_served[512];
static VerbaLinea s_served_line = {s_served, sizeof(s_served), 0ULL};
static unsigned int s_serves;
static int s_goes_on;
// what a call says of why it failed
static char s_why[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};

static int serve_given(const CliDapServeCfg *args)
{
    mmgr_line_ch(&s_served_line, '|');
    mmgr_line_put_n(&s_served_line, args->request, args->size);
    s_serves += 1u;
    return s_goes_on;
}

// the adapter in impero started, its thread taken as started
static CliDap *started(void)
{
    s_thread_runs = 1;
    CliDap *const dap = EMBED_CALL(cli_dap_within, CliDapEmitCfg, .emit = NULL, .context = NULL, .err_msg = &s_err,
                                   .serve = serve_given, .serve_context = NULL);
    TEST_ASSERT_NOT_NULL(dap);
    return dap;
}

// `text` written by the client to the adapter: what the frame's call answers
static int written(const char *text)
{
    return within_frame(&(CliSinkBytesSizeCfg){.sink = NULL, .bytes = text, .size = CLI_UNITY_LENGTH(text)});
}

// every frame that the adapter sent read by the client, `capacity` bytes at a time, into `out`, after no more come
static void read_all(unsigned long long capacity, char *out, unsigned long long out_size)
{
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_outgoing);
    VerbaLinea line = {out, out_size, 0ULL};
    char piece[64];
    unsigned long long count = 0ULL;
    while ((count = within_unframed(&(CliSourcePieceCapacityCfg){
                .source = NULL, .piece = piece, .capacity = capacity})) != 0ULL)
    {
        mmgr_line_put_n(&line, piece, count);
    }
    (void)mmgr_line_finish(&line);
}

// the requests that wait to the adapter served on the case's thread, after no more come
static void served_through(CliDap *dap)
{
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_incoming);
    within_serve(dap);
    (void)mmgr_line_finish(&s_served_line);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = g_cli_daps, .val = 0, .bytes = sizeof(g_cli_daps)});
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    s_thread_runs = 1;
    s_readers = 0u;
    s_pass_refused = 0;
    s_served_line.at = 0ULL;
    s_served[0] = '\0';
    s_serves = 0u;
    s_goes_on = 1;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    cli_unity_pool_emptied();
}

void test_an_adapter_in_impero_starts_its_serve_and_its_reader(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_EQUAL_UINT(CLI_DAP_WITHIN, dap->type);
    TEST_ASSERT_TRUE(dap->ends_program);
    TEST_ASSERT_EQUAL_UINT(1u, s_readers);
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_serving));
    TEST_ASSERT_EQUAL_PTR(within_frame, dap->input.write);
    TEST_ASSERT_EQUAL_PTR(within_unframed, dap->reader.read);
}

void test_no_adapter_starts_where_every_place_is_in_use(void)
{
    for (unsigned int at = 0u; at < CLI_DAPS_MAX; at += 1u)
    {
        g_cli_daps[at].reserved = 1;
    }
    TEST_ASSERT_NULL(EMBED_CALL(cli_dap_within, CliDapEmitCfg, .err_msg = &s_err, .serve = serve_given));
    (void)mmgr_line_finish(&s_err);
    TEST_ASSERT_EQUAL_STRING(cli_message("dap-start.no-more-debug-adapters"), s_why);
}

void test_an_adapter_whose_thread_does_not_start_gives_its_place_back(void)
{
    s_thread_runs = 0;
    TEST_ASSERT_NULL(EMBED_CALL(cli_dap_within, CliDapEmitCfg, .err_msg = &s_err, .serve = serve_given));
    (void)mmgr_line_finish(&s_err);
    TEST_ASSERT_EQUAL_STRING(cli_message("dap-within.adapter-s-thread-did"), s_why);
    TEST_ASSERT_FALSE(g_cli_daps[0].reserved);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
    TEST_ASSERT_EQUAL_UINT(0u, s_readers);
}

void test_a_framed_request_and_one_the_adapter_passes_itself_are_served_in_turn(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(written("Content-Length: 9\r\n\r\n{\"seq\":1}"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{\"x\":2}", .size = 7ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{\"seq\":1}|{\"x\":2}", s_served);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
    // the serve's end closes both queues, and no message goes either way after it
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
}

void test_a_request_written_a_byte_at_a_time_with_other_head_lines_is_served_whole(void)
{
    CliDap *const dap = started();
    const char frames[] = "Content-Type: x\r\nContent-Length:\t 9 \r\n\r\n{\"seq\":1}"
                          "Content-Length: 2\r\n\r\n{}";
    for (unsigned int at = 0u; at < sizeof(frames) - 1u; at += 1u)
    {
        TEST_ASSERT_TRUE(within_frame(&(CliSinkBytesSizeCfg){.bytes = frames + at, .size = 1ULL}));
    }
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{\"seq\":1}|{}", s_served);
}

void test_two_requests_in_one_write_are_each_served(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(written("Content-Length: 2\r\n\r\n[]Content-Length: 1\r\n\r\n7"));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|[]|7", s_served);
}

void test_a_head_with_no_length_is_refused(void)
{
    (void)started();
    TEST_ASSERT_FALSE(written("Content-Type: x\r\n\r\n"));
}

void test_a_length_that_is_not_a_number_is_refused(void)
{
    (void)started();
    TEST_ASSERT_FALSE(written("Content-Length: 9x\r\n\r\n"));
}

void test_an_empty_length_is_refused(void)
{
    (void)started();
    TEST_ASSERT_FALSE(written("Content-Length: \r\n\r\n"));
}

void test_a_line_shorter_than_the_lengths_name_is_passed(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(written("X: 1\r\nContent-Length: 2\r\n\r\n{}"));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{}", s_served);
}

void test_a_head_past_its_room_is_refused(void)
{
    (void)started();
    static char head[1025];
    memor.set(&(MemoriaCfg){.dst = head, .val = 'a', .bytes = 1024u});
    head[1024] = '\0';
    TEST_ASSERT_TRUE(written(head));
    TEST_ASSERT_FALSE(written("a"));
}

void test_a_body_that_is_no_json_is_refused(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_FALSE(written("Content-Length: 3\r\n\r\nabc"));
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
}

void test_a_request_whose_cell_the_pool_cannot_meet_is_refused(void)
{
    (void)started();
    // a length past the whole pool: no movable cell meets it
    TEST_ASSERT_FALSE(written("Content-Length: 1099511627776\r\n\r\n"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .message = "{}", .size = 1099511627776ULL));
}

void test_a_request_of_no_bytes_is_no_json_and_is_refused(void)
{
    (void)started();
    TEST_ASSERT_FALSE(written("Content-Length: 0\r\n\r\n"));
}

void test_a_request_whose_check_the_pool_cannot_meet_is_refused(void)
{
    (void)started();
    TEST_ASSERT_TRUE(written("Content-Length: 2\r\n\r\n"));
    cli_unity_pool_filled(g_cli_debug_owner);
    TEST_ASSERT_FALSE(written("{}"));
}

void test_each_message_the_adapter_sends_is_read_framed_in_pieces(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "{\"a\":1}", .size = 7ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    char read[256];
    read_all(5ULL, read, sizeof(read));
    TEST_ASSERT_EQUAL_STRING("Content-Length: 7\r\n\r\n{\"a\":1}Content-Length: 2\r\n\r\n{}", read);
    // a read after the end reads nothing again
    char piece[8];
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, within_unframed(&(CliSourcePieceCapacityCfg){.piece = piece, .capacity = sizeof(piece)}));
}

void test_the_let_go_of_the_adapter_closes_both_ways(void)
{
    CliDap *const dap = started();
    EMBED_CALL(cli_dap_within_let_go, CliDapCtx, .dap = dap);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
}

void test_a_new_adapter_gives_back_what_the_one_before_left(void)
{
    CliDap *const first = started();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = first, .message = "{}", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = first, .message = "[]", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = first, .message = "{}", .size = 2ULL));
    // a request begun and not whole, and a message the client began to read
    TEST_ASSERT_TRUE(written("Content-Length: 5\r\n\r\n{"));
    char piece[4];
    TEST_ASSERT_EQUAL_UINT64(4ULL,
                             within_unframed(&(CliSourcePieceCapacityCfg){.piece = piece, .capacity = sizeof(piece)}));
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    first->reserved = 0;
    CliDap *const second = started();
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NULL(s_coming);
    TEST_ASSERT_NULL(s_pending);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT64(0ULL, (unsigned long long)mmgr_owner_in_use(g_cli_debug_owner));
}

void test_a_serve_that_goes_no_further_ends_the_adapter(void)
{
    CliDap *const dap = started();
    s_goes_on = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "[]", .size = 2ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{}", s_served);
}

void test_a_serve_whose_pass_the_pool_refuses_ends_unserved(void)
{
    CliDap *const dap = started();
    s_pass_refused = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
}

void test_a_request_whose_bytes_the_pool_cannot_meet_ends_the_serve(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    cli_unity_pool_filled(g_cli_debug_owner);
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
}

void test_an_empty_request_is_served_empty(void)
{
    CliDap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_itself, CliDapMessageCfg, .dap = dap, .message = "", .size = 0ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|", s_served);
}

// The helpers of the cases that wait on another thread. Each pauses first, and so the case's own thread waits by then
static void helper_sends(void *context)
{
    platform_paused(50ULL);
    (void)EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = (CliDap *)context, .message = "{}", .size = 2ULL);
}

static void helper_ends_the_serve(void *context)
{
    (void)context;
    platform_paused(50ULL);
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_queue_wake);
}

static void helper_reads_one(void *context)
{
    (void)context;
    platform_paused(50ULL);
    char piece[32];
    // the head of one message and its two bytes, which frees its place in the ring
    (void)within_unframed(&(CliSourcePieceCapacityCfg){.piece = piece, .capacity = sizeof(piece)});
    (void)within_unframed(&(CliSourcePieceCapacityCfg){.piece = piece, .capacity = sizeof(piece)});
}

// the helper `run` started on a thread of its own with `context`, into `thread`
static void helper_started(CliThread *thread, void (*run)(void *context), void *context)
{
    *thread = (CliThread){run, context};
    TEST_ASSERT_TRUE(cli_thread_job_start(&(CliThreadCtx){.thread = thread}));
}

void test_the_client_waits_on_an_empty_queue_until_the_adapter_sends(void)
{
    CliDap *const dap = started();
    CliThread helper;
    helper_started(&helper, helper_sends, dap);
    char piece[64];
    const unsigned long long count =
        within_unframed(&(CliSourcePieceCapacityCfg){.piece = piece, .capacity = sizeof(piece)});
    cli_thread_job_waited(&(CliThreadCtx){.thread = &helper});
    TEST_ASSERT_EQUAL_UINT64(21ULL, count);
    TEST_ASSERT_EQUAL_MEMORY("Content-Length: 2\r\n\r\n", piece, 21u);
}

void test_a_new_adapter_waits_while_the_one_before_still_serves(void)
{
    EMBED_ATOMIC_STORE(&s_serving, 1u);
    CliThread helper;
    helper_started(&helper, helper_ends_the_serve, NULL);
    CliDap *const dap = started();
    cli_thread_job_waited(&(CliThreadCtx){.thread = &helper});
    TEST_ASSERT_EQUAL_UINT(CLI_DAP_WITHIN, dap->type);
}

void test_a_message_past_every_slot_waits_until_the_client_reads_one(void)
{
    CliDap *const dap = started();
    for (unsigned int at = 0u; at < CLI_DAP_RING_SLOTS; at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    }
    CliThread helper;
    helper_started(&helper, helper_reads_one, NULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_dap_send, CliDapMessageCfg, .dap = dap, .message = "[]", .size = 2ULL));
    cli_thread_job_waited(&(CliThreadCtx){.thread = &helper});
    // the rest given back as the next adapter positions the rings
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    dap->reserved = 0;
    (void)started();
}
