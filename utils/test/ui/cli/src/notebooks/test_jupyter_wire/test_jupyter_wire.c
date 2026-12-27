// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_wire.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/jupyter_wire.c
//
// Its cases come from the first suite test_jupyter.
//
// test_jupyter.c: a message is signed and read back, a Python kernel runs cells and stops when interrupted, and a run
// prepared to debug is named by its file. The cases on a live kernel are ignored on a machine with no Python kernel
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/job_ring/job_ring.h"
#include "includes/develop/jupyter/jupyter_internal.h"
#include "includes/develop/jupyter/zmtp.h"
#include "includes/program/command_line/command_line_base.h"
#include "ui/cli/src/text/digest.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the system's randomness, the sockets' writes, the build of a message from its frames, and the wall
// clock

// Whether the system gives randomness, the write that a socket refuses counted from 1, 0 for none, and whether the
// message build refuses the frames. Then the wall clock in milliseconds
static int s_random_refused;
static unsigned int s_write_refused;
static int s_message_refused;
static unsigned long long s_wall;
// the writes made: their count, and the socket and the bytes of the last
static unsigned int s_writes;
static const Socket *s_written_to;
static unsigned long long s_written_size;

static int random_given(const SizeBytesCtx *args)
{
    return !s_random_refused && platform_random_bytes(args);
}

static int write_given(const BytesSizeCtx *args)
{
    if ((s_write_refused != 0u) && (--s_write_refused == 0u))
    {
        return 0;
    }
    s_writes += 1u;
    s_written_to = args->sock;
    s_written_size = args->size;
    return 1;
}

static unsigned char *message_given(const ZmtpCfg *args)
{
    return s_message_refused ? EMBED_NULL : zmtp_message_init(args);
}

static unsigned long long wall_given(void)
{
    return s_wall;
}

static const SizeBytesNs s_test_random = {.socket_read = platform_socket_read, .random_bytes = random_given};
static const BytesSizeNs s_test_write = {.socket_write = write_given};
static const ZmtpNs s_test_message = {.message_init = message_given};

// the source compiled here, with the test's randomness, writes, frames and clock
#define size_bytes_internal s_test_random
#define bytes_size_internal s_test_write
#define zmtp s_test_message
#define wall_milliseconds wall_given
#include "ui/cli/src/notebooks/jupyter_wire.c"
#undef size_bytes_internal
#undef bytes_size_internal
#undef zmtp
#undef wall_milliseconds

static const char s_header[] = "{\"msg_id\":\"m1\",\"msg_type\":\"execute_request\"}";

static const char s_content[] = "{\"code\":\"1\"}";

static const char s_forged[] = "{\"code\":\"2\"}";

static JupyterKernel s_kernel;

static KernelReader s_reader;

static char s_signature[72];

static unsigned long long s_signature_size;

static ZmtpFrame s_frames[7];

// a signed message of seven frames set up, its content the signed one
static void frames_signed(void)
{
    char signed_text[256];
    VerbaLinea signed_parts = {signed_text, EMBED_SIZEOF(signed_text), 0ULL};
    mmgr_line_put(&signed_parts, s_header);
    mmgr_line_put(&signed_parts, "{}{}");
    mmgr_line_put(&signed_parts, s_content);
    VerbaLinea hex = {s_signature, EMBED_SIZEOF(s_signature), 0ULL};
    EMBED_CALL(cli_digest_text.hmac_sha256_text, CliDigestTextCfg, .key = "secret", .key_size = 6ULL,
               .message = signed_text, .message_size = signed_parts.at, .text = &hex);
    s_signature_size = hex.at;
    memor.cpy(&(MemoriaCfg){.dst = s_kernel.key, .src = "secret", .bytes = 7ULL});
    s_reader.kernel = &s_kernel;
    s_reader.channel = "shell";
    s_frames[0] = (ZmtpFrame){(const unsigned char *)"route", 5ULL};
    s_frames[1] = (ZmtpFrame){(const unsigned char *)"<IDS|MSG>", 9ULL};
    s_frames[2] = (ZmtpFrame){(const unsigned char *)s_signature, s_signature_size};
    s_frames[3] = (ZmtpFrame){(const unsigned char *)s_header, EMBED_SIZEOF(s_header) - 1u};
    s_frames[4] = (ZmtpFrame){(const unsigned char *)"{}", 2ULL};
    s_frames[5] = (ZmtpFrame){(const unsigned char *)"{}", 2ULL};
    s_frames[6] = (ZmtpFrame){(const unsigned char *)s_content, EMBED_SIZEOF(s_content) - 1u};
}

void setUp(void)
{
    cli_unity_begun();
    s_random_refused = 0;
    s_write_refused = 0u;
    s_message_refused = 0;
    s_wall = 0ULL;
    s_writes = 0u;
    s_written_to = EMBED_NULL;
    s_written_size = 0ULL;
}

void tearDown(void)
{
}

void test_a_signed_message_reads_back_with_its_type(void)
{
    char out[512];
    char parent[KERNEL_ID];
    VerbaLinea message = {out, EMBED_SIZEOF(out), 0ULL};
    frames_signed();
    TEST_ASSERT_TRUE(EMBED_CALL(jupyter_out_internal.kernel_message_write, JupyterOutCtx, .reader = &s_reader,
                                .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
    unsigned int root = JSON_NONE;
    (void)cli_unity_parsed(out, message.at, &root);
    TEST_ASSERT_EQUAL_STRING("execute_request", cli_unity_member_text(root, "msg_type"));
}

void test_a_signed_message_reads_back_with_its_content(void)
{
    char out[512];
    char parent[KERNEL_ID];
    VerbaLinea message = {out, EMBED_SIZEOF(out), 0ULL};
    frames_signed();
    TEST_ASSERT_TRUE(EMBED_CALL(jupyter_out_internal.kernel_message_write, JupyterOutCtx, .reader = &s_reader,
                                .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(out, message.at, &root);
    TEST_ASSERT_EQUAL_STRING("1",
                             cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = root, .name = "content"),
                                                   "code"));
}

void test_a_forged_message_does_not_read_back(void)
{
    char out[512];
    char parent[KERNEL_ID];
    VerbaLinea message = {out, EMBED_SIZEOF(out), 0ULL};
    frames_signed();
    s_frames[6].bytes = (const unsigned char *)s_forged;
    s_frames[6].size = EMBED_SIZEOF(s_forged) - 1u;
    TEST_ASSERT_FALSE(EMBED_CALL(jupyter_out_internal.kernel_message_write, JupyterOutCtx, .reader = &s_reader,
                                 .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
}

// ---- the key, the ids, the time, the frames sent and the shell's queue ----

// whether every byte of `text` is a lowercase hex digit, and how many
static unsigned long long hex_length(const char *text)
{
    unsigned long long at = 0ULL;
    while (((text[at] >= '0') && (text[at] <= '9')) || ((text[at] >= 'a') && (text[at] <= 'f')))
    {
        at += 1ULL;
    }
    return (text[at] == '\0') ? at : 0ULL;
}

void test_a_key_is_64_hex_digits_with_randomness_or_without(void)
{
    char key[72];
    jupyter_kernel_key_init(&(JupyterKeyCtx){.key = key});
    TEST_ASSERT_EQUAL_UINT64(64ULL, hex_length(key));
    s_random_refused = 1;
    char other[72];
    jupyter_kernel_key_init(&(JupyterKeyCtx){.key = other});
    TEST_ASSERT_EQUAL_UINT64(64ULL, hex_length(other));
    TEST_ASSERT_NOT_EQUAL(0, memor.cmp(&(MemoriaCfg){.src = key, .other = other, .bytes = 64u}));
}

void test_an_id_is_the_session_and_a_number_that_steps(void)
{
    char id[KERNEL_ID];
    char next[KERNEL_ID];
    jupyter_kernel_id_init(&(JupyterSessionCtx){.session = "s", .id = id});
    jupyter_kernel_id_init(&(JupyterSessionCtx){.session = "s", .id = next});
    TEST_ASSERT_EQUAL_CHAR('_', id[1]);
    TEST_ASSERT_NOT_EQUAL(0, memor.cmp(&(MemoriaCfg){.src = id, .other = next, .bytes = 8u}));
}

// the time that the header writes at `milliseconds` of the wall clock
static const char *time_at(unsigned long long milliseconds)
{
    static char s_time[64];
    VerbaLinea line = {s_time, EMBED_SIZEOF(s_time), 0ULL};
    s_wall = milliseconds;
    jupyter_kernel_now_write(&(JupyterOutCtx){.out = &line});
    (void)mmgr_line_finish(&line);
    return s_time;
}

void test_a_headers_time_is_the_utc_date_to_the_microsecond(void)
{
    TEST_ASSERT_EQUAL_STRING("1970-01-01T00:00:00.000000Z", time_at(0ULL));
    TEST_ASSERT_EQUAL_STRING("2024-03-05T13:07:09.123000Z", time_at(1709644029123ULL));
    // January and February count in the year after the shifted year that holds them
    TEST_ASSERT_EQUAL_STRING("2023-02-14T01:02:03.004000Z", time_at(1676336523004ULL));
}

// the kernel of the case, its shell queue in a room of `room` bytes, signed with `key`
static JupyterKernel s_sender;
static char s_queue[4096];

static void sender_set(const char *key, unsigned long long room)
{
    memor.set(&(MemoriaCfg){.dst = &s_sender, .val = 0, .bytes = EMBED_SIZEOF(s_sender)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_sender.key, .src = key, .cap = EMBED_SIZEOF(s_sender.key)});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_sender.session, .src = "sess", .cap = EMBED_SIZEOF(s_sender.session)});
    s_sender.shell_queue = (VerbaLinea){s_queue, room, 0ULL};
}

// a request `id` of `type` sent on `socket`: whether it went or waits
static int sent(const Socket *socket, const char *id, const char *type)
{
    return jupyter_kernel_frames_send(&(JupyterKernelCtx){
        .kernel = &s_sender, .socket = socket, .id_read = id, .msg_type = type, .content = "{}", .length = 2ULL});
}

static void answered(const char *parent)
{
    jupyter_kernel_shell_answer(&(JupyterKernelParentCtx){.kernel = &s_sender, .parent = parent});
}

void test_a_request_goes_at_once_off_the_shell_and_on_a_free_shell(void)
{
    sender_set("secret", EMBED_SIZEOF(s_queue));
    TEST_ASSERT_TRUE(sent(&s_sender.control, "c1", "interrupt_request"));
    TEST_ASSERT_EQUAL_PTR(&s_sender.control, s_written_to);
    TEST_ASSERT_EQUAL_STRING("", s_sender.shell_flight);
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "r1", "execute_request"));
    TEST_ASSERT_EQUAL_STRING("r1", s_sender.shell_flight);
    TEST_ASSERT_EQUAL_UINT(2u, s_writes);
}

void test_requests_wait_behind_the_one_in_flight_and_go_as_each_reply_comes(void)
{
    sender_set("secret", EMBED_SIZEOF(s_queue));
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "r1", "execute_request"));
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "r2", "execute_request"));
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "r3", "execute_request"));
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
    // a reply to another, and a reply with none in flight, send nothing
    answered("r9");
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
    answered("r1");
    TEST_ASSERT_EQUAL_STRING("r2", s_sender.shell_flight);
    TEST_ASSERT_EQUAL_UINT(2u, s_writes);
    // the answer passes over a queued request that the connection refuses, for the one after it
    s_write_refused = 1u;
    sender_set("secret", EMBED_SIZEOF(s_queue));
    s_write_refused = 0u;
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "a1", "execute_request"));
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "a2", "execute_request"));
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "a3", "execute_request"));
    s_write_refused = 1u;
    answered("a1");
    TEST_ASSERT_EQUAL_STRING("a3", s_sender.shell_flight);
    // the queue drained starts again at its front
    answered("a3");
    TEST_ASSERT_EQUAL_STRING("", s_sender.shell_flight);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_sender.shell_queue.at);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_sender.shell_queue_from);
    answered("a3");
    TEST_ASSERT_EQUAL_STRING("", s_sender.shell_flight);
}

void test_a_request_that_cannot_go_or_wait_is_not_sent(void)
{
    sender_set("secret", EMBED_SIZEOF(s_queue));
    s_write_refused = 1u;
    TEST_ASSERT_FALSE(sent(&s_sender.shell, "r1", "execute_request"));
    TEST_ASSERT_EQUAL_STRING("", s_sender.shell_flight);
    // a queue with no room for the request
    sender_set("secret", 64ULL);
    TEST_ASSERT_TRUE(sent(&s_sender.shell, "r1", "execute_request"));
    TEST_ASSERT_FALSE(sent(&s_sender.shell, "r2", "execute_request"));
    // frames that the message build refuses, and a header past its room
    s_message_refused = 1;
    TEST_ASSERT_FALSE(sent(&s_sender.control, "c1", "interrupt_request"));
    s_message_refused = 0;
    static char s_type[2100];
    memor.set(&(MemoriaCfg){.dst = s_type, .val = 't', .bytes = EMBED_SIZEOF(s_type) - 1u});
    s_type[EMBED_SIZEOF(s_type) - 1u] = '\0';
    TEST_ASSERT_FALSE(sent(&s_sender.control, "c1", s_type));
}

void test_a_key_past_a_blocks_room_signs_by_its_digest(void)
{
    // a key of 70 bytes: the signing hashes it to its 32 first
    static const char s_long_key[] = "0123456789012345678901234567890123456789012345678901234567890123456789";
    sender_set(s_long_key, EMBED_SIZEOF(s_queue));
    TEST_ASSERT_TRUE(sent(&s_sender.control, "c1", "interrupt_request"));
    TEST_ASSERT_TRUE(s_written_size > 0ULL);
}

// the message of `count` frames read back into `out` of `room` bytes: whether it read
static char s_read[512];
static char s_parent[KERNEL_ID];

static int read_back(unsigned int count, unsigned long long room)
{
    VerbaLinea out = {s_read, room, 0ULL};
    s_parent[0] = 'x';
    const int read = EMBED_CALL(jupyter_out_internal.kernel_message_write, JupyterOutCtx, .reader = &s_reader,
                                .frames = s_frames, .count = count, .out = &out, .parent_out = s_parent);
    TEST_ASSERT_TRUE(read || (out.at == 0ULL));
    return read;
}

void test_a_message_with_no_mark_too_few_frames_or_a_wrong_signature_does_not_read(void)
{
    frames_signed();
    // the route alone, then the mark with too few frames after it
    TEST_ASSERT_FALSE(read_back(1u, EMBED_SIZEOF(s_read)));
    TEST_ASSERT_FALSE(read_back(5u, EMBED_SIZEOF(s_read)));
    s_frames[2].size = 10ULL;
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
    // a message past the room written into does not read
    frames_signed();
    TEST_ASSERT_FALSE(read_back(7u, 32ULL));
}

void test_a_kernel_with_no_key_reads_its_messages_unsigned(void)
{
    frames_signed();
    s_kernel.key[0] = '\0';
    s_frames[2].size = 3ULL;
    TEST_ASSERT_TRUE(read_back(7u, EMBED_SIZEOF(s_read)));
    // the parent's header names no msg_id: the parent is ""
    TEST_ASSERT_EQUAL_STRING("", s_parent);
}

void test_a_header_or_content_that_is_no_json_does_not_read(void)
{
    frames_signed();
    s_kernel.key[0] = '\0';
    static const unsigned char s_bad[2] = {0xffu, 0xfeu};
    s_frames[3] = (ZmtpFrame){s_bad, 2ULL};
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
    s_frames[3] = (ZmtpFrame){(const unsigned char *)"not json", 8ULL};
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
    frames_signed();
    s_kernel.key[0] = '\0';
    s_frames[6] = (ZmtpFrame){s_bad, 2ULL};
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
    frames_signed();
    s_kernel.key[0] = '\0';
    s_frames[4] = (ZmtpFrame){(const unsigned char *)"[", 1ULL};
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
}

void test_a_parent_id_past_its_room_reads_as_none(void)
{
    static const char s_with_nul[] = "{\"msg_id\":\"a\\u0000b\"}";
    static char s_long_parent[KERNEL_ID + 32u];
    VerbaLinea line = {s_long_parent, EMBED_SIZEOF(s_long_parent), 0ULL};
    mmgr_line_put(&line, "{\"msg_id\":\"");
    for (unsigned int at = 0u; at < KERNEL_ID; at += 1u)
    {
        mmgr_line_ch(&line, 'p');
    }
    mmgr_line_put(&line, "\"}");
    (void)mmgr_line_finish(&line);
    frames_signed();
    s_kernel.key[0] = '\0';
    // the reader refuses a NUL in a string: a parent's header that holds one reads as no message
    s_frames[4] = (ZmtpFrame){(const unsigned char *)s_with_nul, EMBED_SIZEOF(s_with_nul) - 1u};
    TEST_ASSERT_FALSE(read_back(7u, EMBED_SIZEOF(s_read)));
    s_frames[4] = (ZmtpFrame){(const unsigned char *)s_long_parent, line.at};
    TEST_ASSERT_TRUE(read_back(7u, EMBED_SIZEOF(s_read)));
    TEST_ASSERT_EQUAL_STRING("", s_parent);
    s_frames[4] = (ZmtpFrame){(const unsigned char *)"{\"msg_id\":\"m0\"}", 15ULL};
    TEST_ASSERT_TRUE(read_back(7u, EMBED_SIZEOF(s_read)));
    TEST_ASSERT_EQUAL_STRING("m0", s_parent);
}
