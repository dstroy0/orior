// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_readers.c: a kernel's readers, each on a thread of its own. That is its sockets' messages, each a reply
// passed to the request that waits on it, or received by whoever started the kernel. Also the lines that its process
// writes of itself
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/jupyter/jupyter_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

typedef struct
{
    CliKernel *kernel;
    const CliKernelReader *reader;
    const char *message;
    unsigned long long size;
    const char *parent;
    const unsigned char *line;
} JupyterReadersCtx;

// a reader's end notified, the kernel's waiters woken
EMBED_INLINE void jupyter_reader_end(const JupyterReadersCtx *args)
{
    (void)EMBED_ATOMIC_ADD_32(&args->kernel->read_state, 0xffffffffu);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &args->kernel->wake);
}

// A reply to a request: the kernel, the id of the request that it answers, the reply, and whether a waiter took it
typedef struct
{
    CliKernel *kernel;
    const char *parent;
    const char *message;
    unsigned long long size;
    int answered;
} CliKernelAnswer;

// the reply written into the waiter of its request, where one waits, as a job of the kernels
static void jupyter_answered_job(void *context)
{
    // Explicit cast reads the context as the reply
    CliKernelAnswer *const answer = (CliKernelAnswer *)context;
    for (unsigned int at = 0u; !answer->answered && (at < CLI_KERNEL_WAITERS); at += 1u)
    {
        CliKernelWaiter *const waiter = &answer->kernel->waiters[at];
        if (waiter->waiting &&
            (cellul.eq(&(CatenaFinitaCfg){.src = waiter->id, .other = answer->parent, .cap = CLI_POOL_BYTES})))
        {
            mmgr_line_put_n(waiter->reply, answer->message, answer->size);
            waiter->waiting = 0;
            EMBED_ATOMIC_STORE(&waiter->answered, 1u);
            answer->answered = 1;
        }
    }
}

// a message received. A reply on the shell ends the request in flight there. A reply goes to the request that waits on
// it, where one waits. Any other goes to whoever started the kernel
EMBED_INLINE void jupyter_recv(const JupyterReadersCtx *args)
{
    const char *parent = args->parent;
    CliKernel *const kernel = args->reader->kernel;
    if ((args->reader->socket == &kernel->shell) && (parent[0] != '\0'))
    {
        EMBED_CALL(cli_jupyter_kernel_parent_internal.kernel_shell_answer, CliJupyterKernelParentCtx, .kernel = kernel,
                   .parent = parent);
    }
    if (args->reader->replies && (parent[0] != '\0'))
    {
        CliKernelAnswer answer = {kernel, parent, args->message, args->size, 0};
        cli_kernel_run(jupyter_answered_job, &answer);
        if (answer.answered)
        {
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &kernel->wake);
            return;
        }
    }
    EMBED_CALL(kernel->recv, CliKernelRecvCfg, .context = kernel->context, .message = args->message,
               .size = args->size);
}

// A socket's messages read until it closes, each received; half the reader's capacity stores the frames read and half
// the message written.
//
// No caller waits for a reader, and a receive blocks. The capacity lies in the kernel's static place, outside the
// pool, and so the reader holds no pass while it blocks. The work on each message takes a pass. Where the pool refuses
// it, the process ends, and the reader ends with its static end signal alone
static void jupyter_socket_read(void *context)
{
    CliKernelReader *const reader = (CliKernelReader *)context;
    const unsigned long long half = reader->capacity_bytes / 2ULL;
    CliZmtpFrame frames[CLI_KERNEL_FRAMES];
    PlatformPoolPass pass;
    for (;;)
    {
        const unsigned int count = EMBED_CALL(cli_zmtp_socket.receive, CliZmtpSocketCfg, .socket = reader->socket,
                                              .capacity = reader->capacity, .capacity_bytes = half,
                                              .frames_out = frames, .max = CLI_KERNEL_FRAMES);
        if ((count == 0u) || !platform_pool_pass_entered(&pass))
        {
            break;
        }
        VerbaLinea out = {(char *)reader->capacity + half, half, 0ULL};
        char parent[CLI_KERNEL_ID];
        parent[0] = '\0';
        if (EMBED_CALL(cli_jupyter_out_internal.kernel_message_write, CliJupyterOutCtx, .reader = reader,
                       .frames = frames, .count = count, .out = &out, .parent_out = parent))
        {
            EMBED_CALL(jupyter_recv, JupyterReadersCtx, .reader = reader, .message = out.out, .size = out.at,
                       .parent = parent);
        }
        platform_pool_pass_left(&pass);
    }
    EMBED_CALL(jupyter_reader_end, JupyterReadersCtx, .kernel = reader->kernel);
}

// a line the kernel's process wrote of itself received as a message of the log channel, read as cli_lossy reads it
EMBED_INLINE void jupyter_line_recv(const JupyterReadersCtx *args)
{
    VerbaLinea out = {(char *)args->reader->capacity + CLI_KERNEL_LINE, args->reader->capacity_bytes - CLI_KERNEL_LINE,
                      0ULL};
    mmgr_line_put(&out, "{\"channel\":\"log\",\"msg_type\":\"log\",\"msg_id\":\"\",\"parent\":\"\",\"content\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = args->line, .length = args->size);
    mmgr_line_ch(&out, '}');
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(args->reader->kernel->recv, CliKernelRecvCfg, .context = args->reader->kernel->context,
                   .message = out.out, .size = out.at);
    }
}

// What the kernel's process writes of itself, read until the pipe closes, each line received. The call receives a line
// longer than CLI_KERNEL_LINE in pieces of that length. The read blocks onto the reader's own stack with no pass of
// the pool, and the work on each piece takes a pass. Where the pool refuses it, the process ends, and the reader ends
// with its static end signal alone
static void jupyter_log_read(void *context)
{
    CliKernelReader *const reader = (CliKernelReader *)context;
    unsigned char *const line = reader->capacity;
    unsigned long long line_start = 0ULL;
    char piece[4096];
    PlatformPoolPass pass;
    int open = 1;
    unsigned long long count = 1ULL;
    while ((count != 0ULL) && open)
    {
        count = EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                           .pipe_handle = reader->pipe, .piece = piece, .capacity = sizeof(piece));
        // a piece read takes a pass of the pool, and a pass refused ends the read
        open = (count == 0ULL) || platform_pool_pass_entered(&pass);
        if ((count == 0ULL) || !open)
        {
            continue;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            if (piece[at] == '\n')
            {
                const unsigned long long size =
                    ((line_start > 0ULL) && (line[line_start - 1ULL] == '\r')) ? line_start - 1ULL : line_start;
                EMBED_CALL(jupyter_line_recv, JupyterReadersCtx, .reader = reader, .line = line, .size = size);
                line_start = 0ULL;
                continue;
            }
            if (line_start == CLI_KERNEL_LINE)
            {
                EMBED_CALL(jupyter_line_recv, JupyterReadersCtx, .reader = reader, .line = line, .size = line_start);
                line_start = 0ULL;
            }
            line[line_start] = (unsigned char)piece[at];
            line_start += 1ULL;
        }
        platform_pool_pass_left(&pass);
    }
    if (open && (line_start > 0ULL) && platform_pool_pass_entered(&pass))
    {
        EMBED_CALL(jupyter_line_recv, JupyterReadersCtx, .reader = reader, .line = line, .size = line_start);
        platform_pool_pass_left(&pass);
    }
    EMBED_CALL(jupyter_reader_end, JupyterReadersCtx, .kernel = reader->kernel);
}

void cli_kernel_reader_start(const CliJupyterAtCtx *args)
{
    CliKernel *kernel = args->kernel;
    CliKernelReader *const reader = &kernel->readers[args->at];
    reader->kernel = kernel;
    reader->thread = (CliThread){(args->at < 3u) ? &jupyter_socket_read : &jupyter_log_read, reader};
    (void)EMBED_ATOMIC_ADD_32(&kernel->read_state, 1u);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &reader->thread))
    {
        EMBED_CALL(jupyter_reader_end, JupyterReadersCtx, .kernel = kernel);
    }
}
