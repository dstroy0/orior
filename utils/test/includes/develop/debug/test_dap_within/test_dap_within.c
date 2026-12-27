// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_dap_within.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/debug/dap.c
#include "includes/base/pool/pool.h"
#include "includes/develop/debug/dap_internal.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether the serve's thread starts, and how many times the readers of an adapter started
static int s_thread_runs;
static unsigned int s_readers;
// whether the pool refuses the serve's pass
static int s_pass_refused;

static int thread_given(const ThreadCtx *args)
{
    (void)args;
    return s_thread_runs;
}

static void readers_given(const DebugDapCtx *args)
{
    (void)args;
    s_readers += 1u;
}

static int pass_given(PlatformPoolPass *pass)
{
    return s_pass_refused ? 0 : platform_pool_pass_entered(pass);
}

static const ThreadNs s_test_threads = {.thread_start = thread_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static void(dap_readers_start)(const DebugDapCtx *args);

// the source compiled here, with the test's thread, readers and pool
#define thread_internal s_test_threads
#define platform_pool_pass_entered pass_given
#define dap_readers_start(args_) dap_readers_start_source(args_)
#include "includes/develop/debug/dap.c"
#undef dap_readers_start
#undef thread_internal
#undef platform_pool_pass_entered

static void dap_readers_start(const DebugDapCtx *args)
{
    readers_given(args);
}

// the requests that the adapter served, each after a bar, how many, and whether the serve goes on after each
static char s_served[512];
static VerbaLinea s_served_line = {s_served, EMBED_SIZEOF(s_served), 0ULL};
static unsigned int s_serves;
static int s_goes_on;
// what a call says of why it failed
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static int serve_given(const DapServeCfg *args)
{
    mmgr_line_ch(&s_served_line, '|');
    mmgr_line_put_n(&s_served_line, args->request, args->size);
    s_serves += 1u;
    return s_goes_on;
}

// the adapter in impero started, its thread taken as started
static Dap *started(void)
{
    s_thread_runs = 1;
    Dap *const dap = EMBED_CALL(dap_within, DapEmitCfg, .emit = EMBED_NULL, .context = EMBED_NULL, .err_msg = &s_err,
                                .serve = serve_given, .serve_context = EMBED_NULL);
    TEST_ASSERT_NOT_NULL(dap);
    return dap;
}

// `text` written by the client to the adapter: what the frame's call answers
static int written(const char *text)
{
    return within_frame(&(SinkBytesSizeCfg){.sink = EMBED_NULL, .bytes = text, .size = CLI_UNITY_LENGTH(text)});
}

// every frame that the adapter sent read by the client, `capacity` bytes at a time, into `out`, after no more come
static void read_all(unsigned long long capacity, char *out, unsigned long long out_size)
{
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_outgoing);
    VerbaLinea line = {out, out_size, 0ULL};
    char piece[64];
    unsigned long long count = 0ULL;
    while ((count = within_unframed(
                &(SourcePieceCapacityCfg){.source = EMBED_NULL, .piece = piece, .capacity = capacity})) != 0ULL)
    {
        mmgr_line_put_n(&line, piece, count);
    }
    (void)mmgr_line_finish(&line);
}

// the requests that wait to the adapter served on the case's thread, after no more come
static void served_through(Dap *dap)
{
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_incoming);
    within_serve(dap);
    (void)mmgr_line_finish(&s_served_line);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_daps, .val = 0, .bytes = EMBED_SIZEOF(s_daps)});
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
    Dap *const dap = started();
    TEST_ASSERT_EQUAL_UINT(DAP_WITHIN, dap->type);
    TEST_ASSERT_TRUE(dap->ends_program);
    TEST_ASSERT_EQUAL_UINT(1u, s_readers);
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_serving));
    TEST_ASSERT_EQUAL_PTR(within_frame, dap->input.write);
    TEST_ASSERT_EQUAL_PTR(within_unframed, dap->reader.read);
}

void test_no_adapter_starts_where_every_place_is_in_use(void)
{
    for (unsigned int at = 0u; at < DAPS_MAX; at += 1u)
    {
        s_daps[at].reserved = 1;
    }
    TEST_ASSERT_NULL(EMBED_CALL(dap_within, DapEmitCfg, .err_msg = &s_err, .serve = serve_given));
    (void)mmgr_line_finish(&s_err);
    TEST_ASSERT_EQUAL_STRING(command_line_message("dap-start.no-more-debug-adapters"), s_why);
}

void test_an_adapter_whose_thread_does_not_start_gives_its_place_back(void)
{
    s_thread_runs = 0;
    TEST_ASSERT_NULL(EMBED_CALL(dap_within, DapEmitCfg, .err_msg = &s_err, .serve = serve_given));
    (void)mmgr_line_finish(&s_err);
    TEST_ASSERT_EQUAL_STRING(command_line_message("dap-within.adapter-s-thread-did"), s_why);
    TEST_ASSERT_FALSE(s_daps[0].reserved);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
    TEST_ASSERT_EQUAL_UINT(0u, s_readers);
}

void test_a_framed_request_and_one_the_adapter_passes_itself_are_served_in_turn(void)
{
    Dap *const dap = started();
    TEST_ASSERT_TRUE(written("Content-Length: 9\r\n\r\n{\"seq\":1}"));
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{\"x\":2}", .size = 7ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{\"seq\":1}|{\"x\":2}", s_served);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
    // the serve's end closes both queues, and no message goes either way after it
    TEST_ASSERT_FALSE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
}

void test_a_request_written_a_byte_at_a_time_with_other_head_lines_is_served_whole(void)
{
    Dap *const dap = started();
    const char frames[] = "Content-Type: x\r\nContent-Length:\t 9 \r\n\r\n{\"seq\":1}"
                          "Content-Length: 2\r\n\r\n{}";
    for (unsigned int at = 0u; at < EMBED_SIZEOF(frames) - 1u; at += 1u)
    {
        TEST_ASSERT_TRUE(within_frame(&(SinkBytesSizeCfg){.bytes = frames + at, .size = 1ULL}));
    }
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{\"seq\":1}|{}", s_served);
}

void test_two_requests_in_one_write_are_each_served(void)
{
    Dap *const dap = started();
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
    Dap *const dap = started();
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
    Dap *const dap = started();
    TEST_ASSERT_FALSE(written("Content-Length: 3\r\n\r\nabc"));
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
}

void test_a_request_whose_cell_the_pool_cannot_meet_is_refused(void)
{
    (void)started();
    // a length past the whole pool: no movable cell meets it
    TEST_ASSERT_FALSE(written("Content-Length: 1099511627776\r\n\r\n"));
    TEST_ASSERT_FALSE(EMBED_CALL(dap_send, DapMessageCfg, .message = "{}", .size = 1099511627776ULL));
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
    cli_unity_pool_filled(g_debug_owner);
    TEST_ASSERT_FALSE(written("{}"));
}

void test_each_message_the_adapter_sends_is_read_framed_in_pieces(void)
{
    Dap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "{\"a\":1}", .size = 7ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    char read[256];
    read_all(5ULL, read, EMBED_SIZEOF(read));
    TEST_ASSERT_EQUAL_STRING("Content-Length: 7\r\n\r\n{\"a\":1}Content-Length: 2\r\n\r\n{}", read);
    // a read after the end reads nothing again
    char piece[8];
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, within_unframed(&(SourcePieceCapacityCfg){.piece = piece, .capacity = EMBED_SIZEOF(piece)}));
}

void test_the_let_go_of_the_adapter_closes_both_ways(void)
{
    Dap *const dap = started();
    EMBED_CALL(dap_within_let_go, DebugDapCtx, .dap = dap);
    TEST_ASSERT_FALSE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
}

void test_a_new_adapter_gives_back_what_the_one_before_left(void)
{
    Dap *const first = started();
    TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = first, .message = "{}", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = first, .message = "[]", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = first, .message = "{}", .size = 2ULL));
    // a request begun and not whole, and a message the client began to read
    TEST_ASSERT_TRUE(written("Content-Length: 5\r\n\r\n{"));
    char piece[4];
    TEST_ASSERT_EQUAL_UINT64(
        4ULL, within_unframed(&(SourcePieceCapacityCfg){.piece = piece, .capacity = EMBED_SIZEOF(piece)}));
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    first->reserved = 0;
    Dap *const second = started();
    TEST_ASSERT_NOT_NULL(second);
    TEST_ASSERT_NULL(s_coming);
    TEST_ASSERT_NULL(s_pending);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT64(0ULL, (unsigned long long)mmgr_owner_in_use(g_debug_owner));
}

void test_a_serve_that_goes_no_further_ends_the_adapter(void)
{
    Dap *const dap = started();
    s_goes_on = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "[]", .size = 2ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|{}", s_served);
}

void test_a_serve_whose_pass_the_pool_refuses_ends_unserved(void)
{
    Dap *const dap = started();
    s_pass_refused = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_serving));
}

void test_a_request_whose_bytes_the_pool_cannot_meet_ends_the_serve(void)
{
    Dap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    cli_unity_pool_filled(g_debug_owner);
    served_through(dap);
    TEST_ASSERT_EQUAL_UINT(0u, s_serves);
}

void test_an_empty_request_is_served_empty(void)
{
    Dap *const dap = started();
    TEST_ASSERT_TRUE(EMBED_CALL(dap_itself, DapMessageCfg, .dap = dap, .message = "", .size = 0ULL));
    served_through(dap);
    TEST_ASSERT_EQUAL_STRING("|", s_served);
}

// The helpers of the cases that wait on another thread. Each pauses first, and so the case's own thread waits by then
static void helper_sends(void *context)
{
    platform_paused(50ULL);
    (void)EMBED_CALL(dap_send, DapMessageCfg, .dap = (Dap *)context, .message = "{}", .size = 2ULL);
}

static void helper_ends_the_serve(void *context)
{
    (void)context;
    platform_paused(50ULL);
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
}

static void helper_reads_one(void *context)
{
    (void)context;
    platform_paused(50ULL);
    char piece[32];
    // the head of one message and its two bytes, which frees its place in the ring
    (void)within_unframed(&(SourcePieceCapacityCfg){.piece = piece, .capacity = EMBED_SIZEOF(piece)});
    (void)within_unframed(&(SourcePieceCapacityCfg){.piece = piece, .capacity = EMBED_SIZEOF(piece)});
}

// the helper `run` started on a thread of its own with `context`, into `thread`
static void helper_started(Thread *thread, void (*run)(void *context), void *context)
{
    *thread = (Thread){run, context};
    TEST_ASSERT_TRUE(thread_job_start(&(ThreadCtx){.thread = thread}));
}

void test_the_client_waits_on_an_empty_queue_until_the_adapter_sends(void)
{
    Dap *const dap = started();
    Thread helper;
    helper_started(&helper, helper_sends, dap);
    char piece[64];
    const unsigned long long count =
        within_unframed(&(SourcePieceCapacityCfg){.piece = piece, .capacity = EMBED_SIZEOF(piece)});
    thread_job_waited(&(ThreadCtx){.thread = &helper});
    TEST_ASSERT_EQUAL_UINT64(21ULL, count);
    TEST_ASSERT_EQUAL_MEMORY("Content-Length: 2\r\n\r\n", piece, 21u);
}

void test_a_new_adapter_waits_while_the_one_before_still_serves(void)
{
    EMBED_ATOMIC_STORE(&s_serving, 1u);
    Thread helper;
    helper_started(&helper, helper_ends_the_serve, EMBED_NULL);
    Dap *const dap = started();
    thread_job_waited(&(ThreadCtx){.thread = &helper});
    TEST_ASSERT_EQUAL_UINT(DAP_WITHIN, dap->type);
}

void test_a_message_past_every_slot_waits_until_the_client_reads_one(void)
{
    Dap *const dap = started();
    for (unsigned int at = 0u; at < DAP_RING_SLOTS; at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "{}", .size = 2ULL));
    }
    Thread helper;
    helper_started(&helper, helper_reads_one, EMBED_NULL);
    TEST_ASSERT_TRUE(EMBED_CALL(dap_send, DapMessageCfg, .dap = dap, .message = "[]", .size = 2ULL));
    thread_job_waited(&(ThreadCtx){.thread = &helper});
    // the rest given back as the next adapter positions the rings
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    dap->reserved = 0;
    (void)started();
}
