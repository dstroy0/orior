// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_events.c: an adapter's events as a session receives them: its readiness, the process that it debugs, and a
// stop, which ends a step across. Also a stop at a breakpoint that the reader did not place, reported as the stop of a
// data breakpoint, which it is. Then each event passed on with the session's number
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "debug_internal.h"

// The start of the clear of a step across: the session, and whether a clear starts
typedef struct
{
    CliDebugSession *session;
    int clears;
} CliDebugClearing;

// The end of the clear of a step across, as a job of the sessions. The clear's use goes back, and the place goes
// free where nothing else holds it
static void across_cleared_job(void *context)
{
    // Explicit cast reads the context as the session that the clear is of
    CliDebugSession *const session = (CliDebugSession *)context;
    session->clearing = 0;
    session->users -= 1u;
    if (!session->list_entries && session->adapter_ended && (session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = session);
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &session->start});
        session->reserved = 0;
    }
}

// The start of the clear of a step across, as a job of the sessions: 1 where a clear starts, its use taken
static void across_clearing_job(void *context)
{
    // Explicit cast reads the context as the session and whether its clear starts
    CliDebugClearing *const clearing = (CliDebugClearing *)context;
    CliDebugSession *const session = clearing->session;
    clearing->clears = session->has_across && !session->clearing;
    if (clearing->clears)
    {
        session->has_across = 0;
        session->cleared = session->across;
        session->clearing = 1;
        session->users += 1u;
    }
}

// The last event of an adapter, as a job of the sessions: the place goes free once nothing else uses it
static void adapter_ended_job(void *context)
{
    // Explicit cast reads the context as the session whose adapter ended
    CliDebugSession *const session = (CliDebugSession *)context;
    session->adapter_ended = 1;
    if (!session->list_entries && (session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = session);
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &session->start});
        session->reserved = 0;
    }
}

// The breakpoints a step across set on the native session taken away, on a thread of their own. No caller waits for
// the thread, and the request works in cells of the pool. Thus it holds a pass of the pool, and
// CLI_DEBUG_REQUEST_TIMEOUT_MS bounds the wait of a close. Where the pool closed first, the process ends
static void step_across_clear(void *context)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    CliDebugSession *const session = (CliDebugSession *)context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliDebugSession *const native = EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx,
                                               .id = session->cleared, .err_msg = &err_msg);
    if (native != NULL)
    {
        CliDebugAnswer *const answer = cli_debug_answer_alloc();
        mmgr_line_put(&answer->args.line,
                      "{\"expression\":\"`breakpoint delete --force " CLI_DEBUG_ACROSS "\",\"context\":\"repl\"}");
        (void)EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = native,
                         .command = "evaluate", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                         .err_msg = &err_msg);
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = native);
    }
    cli_debug_run(across_cleared_job, session);
    platform_pool_pass_left(&pass);
}

typedef struct
{
    CliDebugSession *session;
    CliJson *json;
    unsigned int root;
    VerbaLinea *out;
    const char *body;
    unsigned long long size;
} DebugEventsCtx;
// a stop read into `json` at `root`, reported as a data breakpoint's stop. That is where the session's data breakpoints
// are lldb's watchpoints, and the stop is at a breakpoint none of whose numbers the reader placed. 1 with it written
// into `out`, or 0 where the call reports it as it came
EMBED_INLINE int stop_rewritten_run(const DebugEventsCtx *args)
{
    CliJson *json = args->json;
    VerbaLinea *out = args->out;
    const char *const reason =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->root, .name = "reason"),
                   .length_pointer = NULL);
    const int watching = (int)EMBED_ATOMIC_LOAD(&args->session->watching);
    if ((args->root == CLI_JSON_NONE) || (reason == NULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "breakpoint", .cap = CLI_POOL_BYTES})) || !watching)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = args->root, .name = "hitBreakpointIds");
    int any = 0;
    int positioned = 0;
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = hit, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        long long number = 0LL;
        if (!EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = json,
                        .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = json, .array = hit, .index = at),
                        .value = &number))
        {
            continue;
        }
        any = 1;
        for (unsigned int one = 0u; !positioned && (one < args->session->positioned_count); one += 1u)
        {
            long long placed = 0LL;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->session->positioned_cell,
                                    .offset = (unsigned long long)one * sizeof(placed),
                                    .dst = &placed,
                                    .bytes = sizeof(placed)});
            positioned = placed == number;
        }
    }
    if (!any || positioned)
    {
        return 0;
    }
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = json, .object = args->root,
               .name = "reason",
               .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                   .json = json, .text = "data breakpoint", .length = 15ULL));
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = json, .object = args->root,
               .name = "description",
               .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                   .json = json, .text = cli_message("debug-events.data-changed"),
                                   .length = cellul.len(&(CatenaFinitaCfg){
                                       .src = cli_message("debug-events.data-changed"), .cap = CLI_ERR_MSG_MAX_LEN})));
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = args->root,
               .out = out, .indent = 0u, .sorted = 0);
    // The members written again add `data breakpoint` and the catalog's description, 12 bytes in en.json. The tree and
    // the line have CLI_DEBUG_EVENT_MORE_TEXT bytes and CLI_DEBUG_EVENT_MORE_NODES nodes over the body for them. The
    // compact write grows past the body by those members alone
    return !json->full && mmgr_line_ok(out); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
}

// One call of stop_rewritten as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const DebugEventsCtx *args;
    int result;
} CliSessionsJobStopRewritten;

// the job of stop_rewritten, run by the thread that holds the claim of the sessions
static void stop_rewritten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobStopRewritten *const call = (CliSessionsJobStopRewritten *)context;
    call->result = stop_rewritten_run(call->args);
}

EMBED_INLINE int stop_rewritten(const DebugEventsCtx *args)
{
    CliSessionsJobStopRewritten call = {args, 0};
    cli_debug_run(stop_rewritten_job, &call);
    return call.result;
}

// a stop's body reported as a data breakpoint's stop, as stop_rewritten reports it. The call reads the body into a tree
// taken to its size and given back. 1 with the body written into `out`, or 0 where the call reports it as it came
EMBED_INLINE int data_stop_rewritten(const DebugEventsCtx *args)
{
    unsigned long long size = args->size;
    CliJson json = {0};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = args->body, .size = size, .nodes_more = CLI_DEBUG_EVENT_MORE_NODES,
                   .text_more = CLI_DEBUG_EVENT_MORE_TEXT, .err_msg = &err_msg, .owner = g_cli_debug_owner);
    const int written = EMBED_CALL(stop_rewritten, DebugEventsCtx, .session = args->session, .json = &json,
                                   .root = root, .out = args->out);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return written;
}

void cli_debug_event(void *context, const char *event, const char *body, unsigned long long size)
{
    CliDebugSession *const session = (CliDebugSession *)context;
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "initialized", .cap = CLI_POOL_BYTES}))
    {
        EMBED_ATOMIC_STORE(&session->initialized, 1u);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &g_cli_debug.wake);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "process", .cap = CLI_POOL_BYTES}))
    {
        CliJson json = {0};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        unsigned long long pid = 0ULL;
        const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                             .json = &json, .text = body, .size = size, .nodes_more = 0u,
                                             .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_debug_owner);
        if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                       .json = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "systemProcessId"),
                       .value_u64s = &pid))
        {
            EMBED_ATOMIC_STORE(&session->pid, pid);
        }
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = CLI_POOL_BYTES}))
    {
        // a stop ends a step across, and its breakpoints go
        CliDebugClearing clearing = {session, 0};
        cli_debug_run(across_clearing_job, &clearing);
        const int clears = clearing.clears;
        if (clears)
        {
            session->clearer = (CliThread){step_across_clear, session};
        }
        if (clears && !EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &session->clearer))
        {
            step_across_clear(session);
        }
    }
    // a stop rewritten is the body with two members written again, in a cell of the body's size and some over
    const int stopped = cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = CLI_POOL_BYTES});
    const unsigned long long rewritten_capacity = stopped ? (size + CLI_DEBUG_EVENT_MORE_TEXT) : 0ULL;
    char *const rewritten_cell =
        stopped ? g_platform_guard->temporary_buf_alloc(rewritten_capacity, g_cli_debug_owner) : NULL;
    VerbaLinea rewritten_body = mmgr_line_over(rewritten_cell, rewritten_capacity);
    const int rewritten = stopped && EMBED_CALL(data_stop_rewritten, DebugEventsCtx, .session = session, .body = body,
                                                .size = size, .out = &rewritten_body);
    EMBED_CALL(session->sink.emit, CliDebugEventCfg, .context = session->sink.context, .session = session->info.id,
               .event = event, .body = rewritten ? rewritten_body.out : body,
               .size = rewritten ? rewritten_body.at : size);
    g_platform_guard->buf_release(rewritten_body.out, g_cli_debug_owner);
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "adapterStopped", .cap = CLI_POOL_BYTES}))
    {
        // the adapter's last event: the call can free its place once nothing else uses it
        cli_debug_run(adapter_ended_job, session);
    }
}
