// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_requests.c: what impero requests of a running kernel. That is requests sent and their replies waited for, and
// code run. Also what it runs, interrupted, and whether it still runs. Last, the kernel stopped, with its process ended
// where it does not stop
#include "../../../../includes/develop/jupyter/jupyter_internal.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"

void jupyter_kernel_end(const JupyterAtCtx *args)
{
    if (!args->kernel->ended && (args->kernel->spawned.process != 0ULL))
    {
        EMBED_CALL(jupyter_system.children_end, JupyterSystemCtx, .kernel = args->kernel);
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &args->kernel->spawned);
        args->kernel->code = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &args->kernel->spawned);
        args->kernel->ended = 1;
    }
}

void jupyter_kernel_forgotten(const JupyterAtCtx *args)
{
    if (args->kernel->connection[0] != '\0')
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->kernel->connection);
        args->kernel->connection[0] = '\0';
    }
    EMBED_CALL(event_internal.event_close, EventCtx, .event = args->kernel->interrupt_event);
    args->kernel->interrupt_event = 0ULL;
}

typedef struct
{
    JupyterKernel *kernel;
    const char *channel;
} JupyterRequestsCtx;
// the socket of the named channel: the control socket for "control", and the shell socket for any other
EMBED_INLINE const Socket *jupyter_socket_get(const JupyterRequestsCtx *args)
{
    const int control = (cellul.eq(&(CatenaFinitaCfg){.src = args->channel, .other = "control", .cap = POOL_BYTES}));
    return control ? &args->kernel->control : &args->kernel->shell;
}

int jupyter_send(const JupyterErrMsgKernelCfg *args)
{
    EMBED_CALL(jupyter_session_internal.kernel_id_init, JupyterSessionCtx, .session = args->kernel->session,
               .id = args->id);
    const Socket *const socket =
        EMBED_CALL(jupyter_socket_get, JupyterRequestsCtx, .kernel = args->kernel, .channel = args->channel);
    if (!EMBED_CALL(jupyter_kernel_internal.kernel_frames_send, JupyterKernelCtx, .kernel = args->kernel,
                    .socket = socket, .id_read = args->id, .msg_type = args->msg_type, .content = args->content,
                    .length = args->length))
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter-requests.cannot-write-socket-kernel"));
        return 0;
    }
    return 1;
}

// A request's wait for its reply: the kernel, the request's id, where its reply goes, and the waiter it takes
typedef struct
{
    JupyterKernel *kernel;
    const char *id;
    VerbaLinea *reply;
    KernelWaiter *waiter;
} CliKernelWaiting;

// a free waiter of the kernel taken for the request, as a job of the kernels: none where every one waits
static void jupyter_waiter_job(void *context)
{
    // Explicit cast reads the context as the request's wait
    CliKernelWaiting *const waiting = (CliKernelWaiting *)context;
    for (unsigned int at = 0u; (waiting->waiter == EMBED_NULL) && (at < KERNEL_WAITERS); at += 1u)
    {
        KernelWaiter *const waiter = &waiting->kernel->waiters[at];
        if (!waiter->waiting)
        {
            waiter->waiting = 1;
            EMBED_ATOMIC_STORE(&waiter->answered, 0u);
            waiter->reply = waiting->reply;
            memor.cpy(&(MemoriaCfg){.dst = waiter->id, .src = waiting->id, .bytes = KERNEL_ID});
            waiting->waiter = waiter;
        }
    }
}

// the waiter `context` given back, as a job of the kernels
static void jupyter_waited_job(void *context)
{
    // Explicit cast reads the context as the waiter that the request gives back
    KernelWaiter *const waiter = (KernelWaiter *)context;
    waiter->waiting = 0;
}

int jupyter_request(const JupyterErrMsgCfg *args)
{
    VerbaLinea *reply = args->reply;
    char id[KERNEL_ID];
    EMBED_CALL(jupyter_session_internal.kernel_id_init, JupyterSessionCtx, .session = args->kernel->session, .id = id);
    CliKernelWaiting waiting = {args->kernel, id, reply, EMBED_NULL};
    kernel_run(jupyter_waiter_job, &waiting);
    KernelWaiter *const waiter = waiting.waiter;
    if (waiter == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter-requests.no-more-requests-wait"));
        return 0;
    }
    const Socket *const socket =
        EMBED_CALL(jupyter_socket_get, JupyterRequestsCtx, .kernel = args->kernel, .channel = args->channel);
    const int sent = EMBED_CALL(jupyter_kernel_internal.kernel_frames_send, JupyterKernelCtx, .kernel = args->kernel,
                                .socket = socket, .id_read = id, .msg_type = args->msg_type, .content = args->content,
                                .length = args->length);
    const unsigned long long until = clock_milliseconds() + args->wait;
    // the call reads the wake before the test. Thus an answer that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &args->kernel->wake);
        const unsigned long long now = clock_milliseconds();
        if (!sent || EMBED_ATOMIC_LOAD(&waiter->answered) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &args->kernel->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    // the waiter given back in a job, after which no reply writes into it
    kernel_run(jupyter_waited_job, waiter);
    const int answered = (int)EMBED_ATOMIC_LOAD(&waiter->answered);
    if (!sent)
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter-requests.cannot-write-socket-kernel"));
        return 0;
    }
    if (!answered)
    {
        command_line_message_put(&(MessageCfg){.id = "jupyter-requests.kernel-did-not-answer",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"msg_type"},
                                               .values = (const char *const[]){args->msg_type},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int jupyter_execute(const JupyterErrMsgKernelLengthCfg *args)
{
    VerbaLinea content = {args->kernel->content, KERNEL_CONTENT, 0ULL};
    mmgr_line_put(&content, "{\"code\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &content, .text = args->code,
               .length = args->length);
    mmgr_line_put(&content, ",\"silent\":false,\"store_history\":true,\"user_expressions\":{},\"allow_stdin\":false,"
                            "\"stop_on_error\":true}");
    int sent = 0;
    if (!mmgr_line_ok(&content))
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter-requests.code-larger-than-impero"));
    }
    else
    {
        sent = EMBED_CALL(jupyter_err_msg_kernel.send, JupyterErrMsgKernelCfg, .kernel = args->kernel,
                          .channel = "shell", .msg_type = "execute_request", .content = content.out,
                          .length = content.at, .id = args->id, .err_msg = args->err_msg);
    }
    return sent;
}

int jupyter_interrupt(const JupyterErrMsgKernelFileCfg *args)
{
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx,
                                                 .spec = &args->kernel->spec, .at = args->kernel->spec.interrupt_mode),
                               .other = "message",
                               .cap = POOL_BYTES}))
    {
        char answer[65536];
        VerbaLinea reply = {answer, EMBED_SIZEOF(answer), 0ULL};
        return EMBED_CALL(jupyter_err_msg.request, JupyterErrMsgCfg, .kernel = args->kernel, .channel = "control",
                          .msg_type = "interrupt_request", .content = "{}", .length = 2ULL, .wait = 5000ULL,
                          .reply = &reply, .err_msg = args->err_msg);
    }
    return EMBED_CALL(jupyter_system.interrupt, JupyterSystemCtx, .kernel = args->kernel, .err_msg = args->err_msg);
}

int jupyter_alive(const JupyterErrMsgCfg *args)
{
    long long code = 0LL;
    if (!args->kernel->ended &&
        EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &args->kernel->spawned, .code = &code))
    {
        args->kernel->ended = 1;
        args->kernel->code = code;
    }
    const int alive = !args->kernel->ended;
    return alive;
}

int jupyter_stop(const JupyterErrMsgCfg *args)
{
    char id[KERNEL_ID];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(jupyter_err_msg_kernel.send, JupyterErrMsgKernelCfg, .kernel = args->kernel, .channel = "control",
                     .msg_type = "shutdown_request", .content = "{\"restart\":false}", .length = 17ULL, .id = id,
                     .err_msg = &unsent);
    // the system's wait on the kernel ends at its end or after the wait. The look after it reads the kernel's code
    const int ended =
        args->kernel->ended || platform_program_ended_within(&args->kernel->spawned, args->wait * 1000ULL);
    if (ended && !jupyter_err_msg.alive(args))
    {
        EMBED_CALL(jupyter_at_internal.kernel_forgotten, JupyterAtCtx, .kernel = args->kernel);
        return 0;
    }
    EMBED_CALL(jupyter_at_internal.kernel_end, JupyterAtCtx, .kernel = args->kernel);
    EMBED_CALL(jupyter_at_internal.kernel_forgotten, JupyterAtCtx, .kernel = args->kernel);
    return 1;
}
