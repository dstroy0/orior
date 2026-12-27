// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_readers.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/jupyter/jupyter_readers.c
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/jupyter/jupyter_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take a socket's receive and a message's write, and the end of a request in flight on the shell. They also
// take the read of the process's pipe, the pool's passes and the start of a thread. Each socket's message is a run of
// the script, and each read of the pipe a piece of it

// One message of the script: whether its write gives it, its parent's id, and its text
typedef struct
{
    int written;
    const char *parent;
    const char *text;
} ScriptMessage;
#define SCRIPT_MAX 8u
static ScriptMessage s_messages[SCRIPT_MAX];
static unsigned int s_message_count;
static unsigned int s_message_at;
// the pieces of the pipe, each its bytes and their count
static const char *s_pieces[SCRIPT_MAX];
static unsigned long long s_piece_sizes[SCRIPT_MAX];
static unsigned int s_piece_count;
static unsigned int s_piece_at;
static unsigned long long s_piece_from;
// the passes that the pool gives before it refuses one, the requests in flight ended, and whether a thread starts
static unsigned int s_passes;
static unsigned int s_shell_answers;
static int s_thread_refused;

static unsigned int receive_given(const ZmtpSocketCfg *args)
{
    (void)args;
    if (s_message_at >= s_message_count)
    {
        return 0u;
    }
    return 1u;
}

static const ZmtpSocketNs s_test_receive = {.receive = receive_given};

static int message_write_given(const JupyterOutCtx *args)
{
    const ScriptMessage *const message = &s_messages[s_message_at];
    s_message_at += 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->parent_out, .src = message->parent, .cap = KERNEL_ID});
    mmgr_line_put(args->out, message->text);
    return message->written;
}

static const JupyterOutNsTable s_test_write = {.kernel_now_write = jupyter_kernel_now_write,
                                               .kernel_message_write = message_write_given};

static void shell_answer_given(const JupyterKernelParentCtx *args)
{
    (void)args;
    s_shell_answers += 1u;
}

static const JupyterKernelParentNs s_test_parent = {.kernel_shell_answer = shell_answer_given};

static unsigned long long spawn_read_given(const CapacityPipeHandleCtx *args)
{
    if (s_piece_at >= s_piece_count)
    {
        return 0ULL;
    }
    // a read gives the piece's bytes up to its capacity, and the rest at the next read
    const unsigned long long left = s_piece_sizes[s_piece_at] - s_piece_from;
    const unsigned long long size = (left < args->capacity) ? left : args->capacity;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_pieces[s_piece_at] + s_piece_from, .bytes = size});
    s_piece_from += size;
    if (s_piece_from == s_piece_sizes[s_piece_at])
    {
        s_piece_at += 1u;
        s_piece_from = 0ULL;
    }
    return size;
}

static const CapacityPipeHandleNs s_test_pipe = {.spawn_read = spawn_read_given,
                                                 .spawn_waiting = command_line_spawn_waiting};

static int pass_given(PlatformPoolPass *pass)
{
    if (s_passes == 0u)
    {
        return 0;
    }
    s_passes -= 1u;
    return platform_pool_pass_entered(pass);
}

static int thread_given(const ThreadCtx *args)
{
    (void)args;
    return !s_thread_refused;
}

static const ThreadNs s_test_thread = {
    .thread_start = thread_given, .job_start = thread_job_start, .job_waited = thread_job_waited};

// the source compiled here, with the test's socket, pipe, passes and threads
#define zmtp_socket s_test_receive
#define jupyter_out_internal s_test_write
#define jupyter_kernel_parent_internal s_test_parent
#define capacity_pipe_handle_internal s_test_pipe
#define platform_pool_pass_entered pass_given
#define thread_internal s_test_thread
#include "includes/develop/jupyter/jupyter_readers.c"
#undef zmtp_socket
#undef jupyter_out_internal
#undef jupyter_kernel_parent_internal
#undef capacity_pipe_handle_internal
#undef platform_pool_pass_entered
#undef thread_internal

// the kernel of the cases, its readers' capacity, and the messages that whoever started it received
static JupyterKernel s_kernel;
static unsigned char s_capacity[(KERNEL_LINE * 8u) + 64u];
static char s_received[4096];
static unsigned int s_receipts;

static void received(const KernelRecvCfg *args)
{
    VerbaLinea line = {s_received, EMBED_SIZEOF(s_received), CLI_UNITY_LENGTH(s_received)};
    mmgr_line_put_n(&line, args->message, (args->size < 200ULL) ? args->size : 200ULL);
    mmgr_line_ch(&line, '|');
    (void)mmgr_line_finish(&line);
    s_receipts += 1u;
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_kernel, .val = 0, .bytes = EMBED_SIZEOF(s_kernel)});
    s_kernel.wake = (Wake)WAKE_INIT;
    s_kernel.recv = received;
    s_message_count = 0u;
    s_message_at = 0u;
    s_piece_count = 0u;
    s_piece_at = 0u;
    s_piece_from = 0ULL;
    s_passes = 1000u;
    s_shell_answers = 0u;
    s_thread_refused = 0;
    s_received[0] = '\0';
    s_receipts = 0u;
}

void tearDown(void)
{
}

// ---- the readers of a socket and of the process's own output ----

// the reader at `at` of the kernel, on the socket `socket`, which passes replies to their waiters where `replies`
static KernelReader *reader_at(unsigned int at, const Socket *socket, int replies, unsigned long long capacity)
{
    KernelReader *const reader = &s_kernel.readers[at];
    reader->kernel = &s_kernel;
    reader->socket = socket;
    reader->replies = replies;
    reader->capacity = s_capacity;
    reader->capacity_bytes = capacity;
    return reader;
}

void test_a_shells_messages_end_its_request_and_go_to_their_waiter_or_to_whoever_started_the_kernel(void)
{
    // a waiter on the request p1, which takes its reply
    char reply_text[256];
    VerbaLinea reply = {reply_text, EMBED_SIZEOF(reply_text), 0ULL};
    s_kernel.waiters[3].waiting = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_kernel.waiters[3].id, .src = "p1", .cap = KERNEL_ID});
    s_kernel.waiters[3].reply = &reply;
    s_kernel.waiters[5].waiting = 0;
    // a waiter on another request, which takes no reply
    s_kernel.waiters[7].waiting = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_kernel.waiters[7].id, .src = "p9", .cap = KERNEL_ID});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_kernel.waiters[5].id, .src = "p2", .cap = KERNEL_ID});
    s_messages[0] = (ScriptMessage){1, "p1", "reply one"};
    s_messages[1] = (ScriptMessage){1, "p2", "reply two"};
    s_messages[2] = (ScriptMessage){0, "", "unwritten"};
    s_messages[3] = (ScriptMessage){1, "", "no parent"};
    s_message_count = 4u;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_kernel.read_state, 1u);
    jupyter_socket_read(reader_at(0u, &s_kernel.shell, 1, EMBED_SIZEOF(s_capacity)));
    (void)mmgr_line_finish(&reply);
    TEST_ASSERT_EQUAL_STRING("reply one", reply_text);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_kernel.waiters[3].answered, 0u));
    TEST_ASSERT_EQUAL_UINT(2u, s_shell_answers);
    TEST_ASSERT_EQUAL_STRING("reply two|no parent|", s_received);
    // the reader's end counts it out
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_ADD_32(&s_kernel.read_state, 0u));
}

void test_another_sockets_messages_go_to_whoever_started_the_kernel_and_a_refused_pass_ends_the_reader(void)
{
    s_messages[0] = (ScriptMessage){1, "p1", "iopub one"};
    s_messages[1] = (ScriptMessage){1, "p1", "never read"};
    s_message_count = 2u;
    s_passes = 1u;
    jupyter_socket_read(reader_at(1u, &s_kernel.iopub, 0, EMBED_SIZEOF(s_capacity)));
    TEST_ASSERT_EQUAL_STRING("iopub one|", s_received);
    TEST_ASSERT_EQUAL_UINT(0u, s_shell_answers);
}

// a piece of the pipe of `size` bytes of `bytes`
static void piece_put(const char *bytes, unsigned long long size)
{
    s_pieces[s_piece_count] = bytes;
    s_piece_sizes[s_piece_count] = size;
    s_piece_count += 1u;
}

// more bytes than a line holds, then the end of that line
static char s_long[KERNEL_LINE + 8u];

void test_the_process_lines_go_to_the_log_whole_and_a_long_one_in_pieces(void)
{
    // An empty line, a line ended with a return and a line feed, and a plain one. Then a line longer than a line
    // holds, and a last with no end
    piece_put("\na\r\nb\n", 6u);
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = EMBED_SIZEOF(s_long)});
    piece_put(s_long, EMBED_SIZEOF(s_long));
    piece_put("\ntail", 5u);
    jupyter_log_read(reader_at(3u, EMBED_NULL, 0, EMBED_SIZEOF(s_capacity)));
    TEST_ASSERT_EQUAL_UINT(6u, s_receipts);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_received, .cap = EMBED_SIZEOF(s_received), .other = "\"content\":\"a\"}", .other_cap = POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_received,
                                                        .cap = EMBED_SIZEOF(s_received),
                                                        .other = "\"content\":\"tail\"}",
                                                        .other_cap = POOL_BYTES}));
}

void test_a_line_past_the_logs_room_or_a_refused_pass_gives_nothing_more(void)
{
    // a reader whose room past its line holds no line's message
    piece_put("a line of more bytes than the room past the line\n", 49u);
    jupyter_log_read(reader_at(3u, EMBED_NULL, 0, KERNEL_LINE + 32u));
    TEST_ASSERT_EQUAL_UINT(0u, s_receipts);
    // the pass refused in the read: the part of a line that waits goes nowhere
    s_piece_at = 0u;
    s_piece_from = 0ULL;
    s_piece_count = 0u;
    piece_put("part", 4u);
    s_passes = 0u;
    jupyter_log_read(reader_at(3u, EMBED_NULL, 0, EMBED_SIZEOF(s_capacity)));
    TEST_ASSERT_EQUAL_UINT(0u, s_receipts);
    // the pass refused for the last line alone
    s_piece_at = 0u;
    s_piece_from = 0ULL;
    s_passes = 1u;
    jupyter_log_read(reader_at(3u, EMBED_NULL, 0, EMBED_SIZEOF(s_capacity)));
    TEST_ASSERT_EQUAL_UINT(0u, s_receipts);
}

void test_a_reader_starts_on_its_thread_and_one_that_cannot_ends_at_once(void)
{
    jupyter_kernel_reader_start(&(JupyterAtCtx){.kernel = &s_kernel, .at = 0u});
    TEST_ASSERT_EQUAL_PTR(&jupyter_socket_read, s_kernel.readers[0].thread.run);
    jupyter_kernel_reader_start(&(JupyterAtCtx){.kernel = &s_kernel, .at = 4u});
    TEST_ASSERT_EQUAL_PTR(&jupyter_log_read, s_kernel.readers[4].thread.run);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_ATOMIC_ADD_32(&s_kernel.read_state, 0u));
    s_thread_refused = 1;
    jupyter_kernel_reader_start(&(JupyterAtCtx){.kernel = &s_kernel, .at = 1u});
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_ATOMIC_ADD_32(&s_kernel.read_state, 0u));
}
