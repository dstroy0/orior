// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_zmtp.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/zmtp.c
//
// Its cases come from the first suite test_notebook_kernel.
//
// test_notebook_kernel.c: the kernel of an open notebook. With no kernel, the checks read the tools of the bar and the
// text of the kernel box. Each kernel of the machine has a row.
//
// A code cell runs on a kernel that starts for it, and the step gives back its outputs and its run count. Every code
// cell runs in order. The kernel restarts and stops, and no cell continues to run. The checks skip the cases on a live
// kernel where the machine has no Python kernel
//
// The socket is a stand-in. Its reads give the bytes that a case lays out, and fail past them or at the read that a
// case names. Its writes record what goes out, and fail at the write that a case names. Its connection goes or fails
// as a case names. The pool's temporary cells refuse the one that a case names
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/cli_internal_calls.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/notebooks/zmtp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the bytes the socket gives, where its reads are, and the read at which they fail, none where 0
static unsigned char s_in[8192];
static unsigned long long s_in_size;
static unsigned long long s_in_at;
static unsigned int s_reads;
static unsigned int s_read_fails;
// the bytes written, and the write at which writes fail, none where 0
static unsigned char s_out[8192];
static unsigned long long s_out_size;
static unsigned int s_writes;
static unsigned int s_write_fails;
// whether the connection goes, and whether the socket closed
static int s_connects;
static int s_closed;

static int read_given(const CliSizeBytesCtx *args)
{
    s_reads += 1u;
    if ((s_reads == s_read_fails) || ((s_in_at + args->size) > s_in_size))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->bytes_out, .src = s_in + s_in_at, .bytes = (embed_word)args->size});
    s_in_at += args->size;
    return 1;
}

static int write_given(const CliBytesSizeCtx *args)
{
    s_writes += 1u;
    if (s_writes == s_write_fails)
    {
        return 0;
    }
    TEST_ASSERT_TRUE((s_out_size + args->size) <= sizeof(s_out));
    memor.cpy(&(MemoriaCfg){.dst = s_out + s_out_size, .src = args->bytes, .bytes = (embed_word)args->size});
    s_out_size += args->size;
    return 1;
}

static int connect_given(const CliErrMsgCtx *args)
{
    if (!s_connects)
    {
        mmgr_line_put(args->err_msg, "refused");
    }
    return s_connects;
}

static void close_given(const CliErrMsgCtx *args)
{
    (void)args;
    s_closed = 1;
}

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliSizeBytesNs s_test_read = {.socket_read = read_given};
static const CliBytesSizeNs s_test_write = {.socket_write = write_given};
static const CliErrMsgNs s_test_connect = {.socket_connect = connect_given, .socket_close = close_given};

#define cli_size_bytes_internal s_test_read
#define cli_bytes_size_internal s_test_write
#define cli_err_msg_internal s_test_connect
#define g_platform_guard s_test_guard
#include "ui/cli/src/notebooks/zmtp.c"
#undef cli_size_bytes_internal
#undef cli_bytes_size_internal
#undef cli_err_msg_internal
#undef g_platform_guard

// ---- the wire ----

static char s_why[512];
static VerbaLinea s_err_msg;
static CliSocket s_socket;

// `size` bytes put after the bytes the socket gives
static void in_put(const void *bytes, unsigned long long size)
{
    TEST_ASSERT_TRUE((s_in_size + size) <= sizeof(s_in));
    memor.cpy(&(MemoriaCfg){.dst = s_in + s_in_size, .src = bytes, .bytes = (embed_word)size});
    s_in_size += size;
}

// a frame the socket gives: its flags, its size in one byte or eight, and `size` bytes of `body`
static void frame_in(unsigned int flags, const void *body, unsigned long long size, int long_size)
{
    unsigned char head[9];
    unsigned int length = 0u;
    if (long_size)
    {
        head[0] = (unsigned char)(flags | CLI_ZMTP_LONG);
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            head[1u + at] = (unsigned char)((size >> (56u - (8u * at))) & 0xffULL);
        }
        length = 9u;
    }
    else
    {
        head[0] = (unsigned char)flags;
        head[1] = (unsigned char)size;
        length = 2u;
    }
    in_put(head, length);
    in_put(body, size);
}

// the first 64 bytes the peer sends, of `version` and `mechanism`, with its first byte and its tenth as a case names
static void greeting_in(unsigned char first, unsigned char tenth, unsigned char version, const char *mechanism)
{
    unsigned char greeting[64];
    memor.set(&(MemoriaCfg){.dst = greeting, .val = 0, .bytes = sizeof(greeting)});
    greeting[0] = first;
    greeting[9] = tenth;
    greeting[10] = version;
    memor.cpy(&(MemoriaCfg){.dst = &greeting[12], .src = mechanism, .bytes = CLI_UNITY_LENGTH(mechanism)});
    in_put(greeting, sizeof(greeting));
}

static int connected(const char *type)
{
    return EMBED_CALL(cli_zmtp_connect, CliZmtpSocketHostCfg, .socket_out = &s_socket, .host = "127.0.0.1",
                      .port = 5555u, .type = type, .err_msg = &s_err_msg);
}

static const char *said(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    s_why[0] = '\0';
    s_in_size = 0ULL;
    s_in_at = 0ULL;
    s_reads = 0u;
    s_read_fails = 0u;
    s_out_size = 0ULL;
    s_writes = 0u;
    s_write_fails = 0u;
    s_connects = 1;
    s_closed = 0;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- cli_zmtp_message_init and cli_zmtp_send ----

void test_a_message_is_written_whole_as_the_wire_carries_it(void)
{
    const CliZmtpFrame frames[2] = {{(const unsigned char *)"ab", 2ULL}, {(const unsigned char *)"c", 1ULL}};
    unsigned long long size = 0ULL;
    unsigned char *const message =
        EMBED_CALL(cli_zmtp.message_init, CliZmtpCfg, .frames = frames, .count = 2u, .size = &size);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    // each frame's head is its flags, MORE on every frame but the last, and its size; its body after it
    TEST_ASSERT_EQUAL_UINT8(0x01u, message[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02u, message[1]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'a', message[2]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'b', message[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00u, message[4]);
    TEST_ASSERT_EQUAL_UINT8(0x01u, message[5]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'c', message[6]);
    g_platform_guard->buf_release(message, mmgr_owner_of_buf(platform_pool_series(), message));
}

void test_a_frame_past_255_bytes_takes_a_size_of_eight_bytes(void)
{
    static unsigned char s_body[300];
    memor.set(&(MemoriaCfg){.dst = s_body, .val = 'x', .bytes = sizeof(s_body)});
    const CliZmtpFrame frame = {s_body, sizeof(s_body)};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_zmtp_frames_count.send, CliZmtpFramesCountCfg, .socket = &s_socket,
                                .frames = &frame, .count = 1u));
    TEST_ASSERT_EQUAL_UINT64(309ULL, s_out_size);
    static const unsigned char s_head[9] = {0x02u, 0u, 0u, 0u, 0u, 0u, 0u, 0x01u, 0x2cu};
    TEST_ASSERT_EQUAL_MEMORY(s_head, s_out, 9u);
}

void test_a_message_with_no_cell_or_whose_write_fails_is_not_sent(void)
{
    const CliZmtpFrame frame = {(const unsigned char *)"a", 1ULL};
    s_refused = 1u;
    TEST_ASSERT_NULL(EMBED_CALL(cli_zmtp.message_init, CliZmtpCfg, .frames = &frame, .count = 1u, .size = &s_in_at));
    s_taken = 0u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_zmtp_frames_count.send, CliZmtpFramesCountCfg, .socket = &s_socket,
                                 .frames = &frame, .count = 1u));
    s_refused = 0u;
    s_write_fails = 1u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_zmtp_frames_count.send, CliZmtpFramesCountCfg, .socket = &s_socket,
                                 .frames = &frame, .count = 1u));
}

// ---- cli_zmtp_receive ----

static unsigned char s_capacity[64];
static CliZmtpFrame s_frames[4];

static unsigned int received(unsigned int max)
{
    return EMBED_CALL(cli_zmtp_socket.receive, CliZmtpSocketCfg, .socket = &s_socket, .capacity = s_capacity,
                      .capacity_bytes = sizeof(s_capacity), .frames_out = s_frames, .max = max);
}

void test_a_message_of_frames_reads_each_and_passes_over_commands(void)
{
    frame_in(CLI_ZMTP_COMMAND, "\x04PING", 5ULL, 0);
    frame_in(CLI_ZMTP_MORE, "ab", 2ULL, 0);
    frame_in(CLI_ZMTP_MORE, "cde", 3ULL, 1);
    frame_in(0u, "f", 1ULL, 0);
    TEST_ASSERT_EQUAL_UINT(3u, received(4u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_frames[0].size);
    TEST_ASSERT_EQUAL_MEMORY("cde", s_frames[1].bytes, 3u);
    TEST_ASSERT_EQUAL_MEMORY("f", s_frames[2].bytes, 1u);
}

void test_frames_past_the_max_are_read_and_not_kept(void)
{
    frame_in(CLI_ZMTP_MORE, "a", 1ULL, 0);
    frame_in(CLI_ZMTP_MORE, "b", 1ULL, 0);
    frame_in(0u, "c", 1ULL, 0);
    TEST_ASSERT_EQUAL_UINT(2u, received(2u));
    TEST_ASSERT_EQUAL_UINT64(s_in_size, s_in_at);
}

void test_a_message_past_the_capacity_is_passed_over_for_the_next(void)
{
    static unsigned char s_big[5000];
    memor.set(&(MemoriaCfg){.dst = s_big, .val = 'b', .bytes = sizeof(s_big)});
    frame_in(CLI_ZMTP_MORE, "a", 1ULL, 0);
    frame_in(CLI_ZMTP_MORE, s_big, sizeof(s_big), 1);
    frame_in(0u, "c", 1ULL, 0);
    frame_in(0u, "next", 4ULL, 0);
    TEST_ASSERT_EQUAL_UINT(1u, received(4u));
    TEST_ASSERT_EQUAL_MEMORY("next", s_frames[0].bytes, 4u);
}

void test_a_read_that_fails_reads_no_message(void)
{
    static unsigned char s_big[5000];
    // no byte, no size, no long size, no body, and a body passed over cut short
    TEST_ASSERT_EQUAL_UINT(0u, received(4u));
    in_put("\x00", 1ULL);
    TEST_ASSERT_EQUAL_UINT(0u, received(4u));
    s_in_size = 0ULL;
    s_in_at = 0ULL;
    in_put("\x02\x00\x00", 3ULL);
    TEST_ASSERT_EQUAL_UINT(0u, received(4u));
    s_in_size = 0ULL;
    s_in_at = 0ULL;
    in_put("\x00\x05"
           "ab",
           4ULL);
    TEST_ASSERT_EQUAL_UINT(0u, received(4u));
    s_in_size = 0ULL;
    s_in_at = 0ULL;
    frame_in(0u, s_big, sizeof(s_big), 1);
    s_in_size -= 10ULL;
    TEST_ASSERT_EQUAL_UINT(0u, received(4u));
}

// ---- cli_zmtp_connect ----

// a READY the peer answers with, as a command of `size` bytes
static void ready_in(unsigned int flags, const char *body, unsigned long long size)
{
    frame_in(flags, body, size, 0);
}

void test_a_dealer_greets_its_peer_and_names_its_type(void)
{
    greeting_in(0xffu, 0x7fu, 3u, "NULL");
    ready_in(CLI_ZMTP_COMMAND, "\x05READY\x0bSocket-Type\x00\x00\x00\x06ROUTER", 28ULL);
    TEST_ASSERT_TRUE(connected("DEALER"));
    // the 64 bytes that open the wire, then a READY command of 28 bytes that names the type
    TEST_ASSERT_EQUAL_UINT64(64ULL + 2ULL + 28ULL, s_out_size);
    TEST_ASSERT_EQUAL_UINT8(0x04u, s_out[64]);
    TEST_ASSERT_EQUAL_MEMORY("\x05READY\x0bSocket-Type\x00\x00\x00\x06"
                             "DEALER",
                             s_out + 66, 28u);
}

void test_a_sub_subscribes_to_everything(void)
{
    greeting_in(0xffu, 0x7fu, 3u, "NULL");
    ready_in(CLI_ZMTP_COMMAND, "\x05READY", 6ULL);
    TEST_ASSERT_TRUE(connected("SUB"));
    TEST_ASSERT_EQUAL_MEMORY("\x00\x01\x01", s_out + s_out_size - 3u, 3u);
}

void test_a_connection_refused_says_why(void)
{
    s_connects = 0;
    TEST_ASSERT_FALSE(connected("REQ"));
    TEST_ASSERT_EQUAL_STRING("refused", said());
    TEST_ASSERT_FALSE(s_closed);
}

void test_a_greeting_not_written_or_read_says_so(void)
{
    s_write_fails = 1u;
    TEST_ASSERT_FALSE(connected("REQ"));
    TEST_ASSERT_EQUAL_STRING("the kernel's greeting was not read", said());
    TEST_ASSERT_TRUE(s_closed);
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    s_write_fails = 0u;
    TEST_ASSERT_FALSE(connected("REQ"));
    TEST_ASSERT_EQUAL_STRING("the kernel's greeting was not read", said());
}

void test_a_peer_of_no_zmtp_three_is_refused(void)
{
    static const unsigned char s_firsts[3][3] = {{0x00u, 0x7fu, 3u}, {0xffu, 0x00u, 3u}, {0xffu, 0x7fu, 2u}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_in_size = 0ULL;
        s_in_at = 0ULL;
        s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
        greeting_in(s_firsts[at][0], s_firsts[at][1], s_firsts[at][2], "NULL");
        TEST_ASSERT_FALSE(connected("REQ"));
        TEST_ASSERT_EQUAL_STRING("the peer uses no ZMTP 3", said());
    }
}

void test_a_peer_of_another_mechanism_is_refused_by_its_name(void)
{
    greeting_in(0xffu, 0x7fu, 3u, "CURVE");
    TEST_ASSERT_FALSE(connected("REQ"));
    TEST_ASSERT_EQUAL_STRING("The peer requested the CURVE security mechanism. impero supports only NULL", said());
    s_in_size = 0ULL;
    s_in_at = 0ULL;
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    greeting_in(0xffu, 0x7fu, 3u, "MECHANISMNAMEOFTWENTY");
    TEST_ASSERT_FALSE(connected("REQ"));
    TEST_ASSERT_EQUAL_STRING(
        "The peer requested the MECHANISMNAMEOFTWENT security mechanism. impero supports only NULL", said());
}

void test_a_peer_that_answers_with_no_ready_is_refused(void)
{
    // the READY not written, its head or its body; no answer; an answer that is no command, too short, or no READY
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_in_size = 0ULL;
        s_in_at = 0ULL;
        s_writes = 0u;
        s_write_fails = (at < 2u) ? (at + 2u) : 0u;
        s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
        greeting_in(0xffu, 0x7fu, 3u, "NULL");
        if (at == 3u)
        {
            ready_in(0u, "\x05READY", 6ULL);
        }
        if (at == 4u)
        {
            ready_in(CLI_ZMTP_COMMAND, "\x05REA", 4ULL);
        }
        if (at == 5u)
        {
            ready_in(CLI_ZMTP_COMMAND,
                     "\x05"
                     "ERROR",
                     6ULL);
        }
        TEST_ASSERT_FALSE(connected("REQ"));
        TEST_ASSERT_EQUAL_STRING("the peer answered the greeting with no READY", said());
    }
}
