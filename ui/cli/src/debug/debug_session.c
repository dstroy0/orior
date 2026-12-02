// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session.c: the sessions in their places. That is a session taken for a request and let go. Also a place freed
// once its session is off the list, its adapter ended, and no request uses it. Then the requests sent to an adapter in
// work states of their own, and the sessions listed. Last, a file's breakpoints set in each session that debugs it, and
// sessions ended
#include "../command_line/job_ring.h"
#include "debug_internal.h"

CliDebugWorkState g_cli_debug = {.wake = CLI_WAKE_INIT};

// The jobs of the sessions, on a claim and job ring of their own
static CliJobRing s_debug_jobs = CLI_JOB_RING_INIT(s_debug_jobs);

void cli_debug_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_debug_jobs, run, context);
}

// The requests in their places, whether the code took each place, and the wake that each give of a place moves. Only a
// job of the places' ring reads and writes the marks
static CliDebugAnswer s_answers[CLI_DEBUG_ANSWERS];
static unsigned char s_answers_taken[CLI_DEBUG_ANSWERS];
static CliWake s_answers_wake = CLI_WAKE_INIT;

// the jobs of the places of the requests, on a claim and job ring of their own
static CliJobRing s_answer_jobs = CLI_JOB_RING_INIT(s_answer_jobs);

// One take or one give of a place as a job: the place, CLI_DEBUG_ANSWERS where the take finds none free
typedef struct
{
    unsigned int at;
} DebugAnswerPlaceJob;

// the first free place marked as taken, and its index put in the job
static void debug_answer_place_taken_job(void *context)
{
    DebugAnswerPlaceJob *const job = context;
    const unsigned char *const free_place =
        memor.chr(&(MemoriaCfg){.src = s_answers_taken, .val = 0, .bytes = sizeof(s_answers_taken)});
    // the free mark lies in the table of the marks, at or past its start
    job->at = (free_place != NULL) ? (unsigned int)(free_place - s_answers_taken) : CLI_DEBUG_ANSWERS;
    if (job->at < CLI_DEBUG_ANSWERS)
    {
        s_answers_taken[job->at] = 1u;
    }
}

// the place of the job marked as free
static void debug_answer_place_given_job(void *context)
{
    const DebugAnswerPlaceJob *const job = context;
    s_answers_taken[job->at] = 0u;
}

typedef struct
{
    CliDebugSession *session;
} DebugSessionCtx;
// a place freed where its session is off the list, its adapter's last event came, and nothing uses it. The caller
// runs in a job of the sessions
EMBED_INLINE void session_freed_where_finish(const DebugSessionCtx *args)
{
    if (args->session->reserved && !args->session->list_entries && args->session->adapter_ended &&
        (args->session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx,
                   .session = args->session);
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &args->session->start});
        args->session->reserved = 0;
    }
}

static CliDebugSession *cli_debug_alloc_run(const CliDebugErrMsgIdCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &g_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && (session->info.id == args->id))
        {
            session->users += 1u;
            EMBED_CALL(cli_dap.ref, CliDapCfg, .dap = session->dap);
            return session;
        }
    }
    mmgr_line_put(args->err_msg, "that session has ended");
    return NULL;
}

// One call of cli_debug_alloc as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugErrMsgIdCtx *args;
    CliDebugSession *result;
} CliSessionsJobDebugAlloc;

// the job of cli_debug_alloc, run by the thread that holds the claim of the sessions
static void cli_debug_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugAlloc *const call = (CliSessionsJobDebugAlloc *)context;
    call->result = cli_debug_alloc_run(call->args);
}

CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args)
{
    CliSessionsJobDebugAlloc call = {args, NULL};
    cli_debug_run(cli_debug_alloc_job, &call);
    return call.result;
}

// the use of the session `context` given back, and its place freed where nothing else holds it, as a job of the
// sessions
static void debug_let_go_job(void *context)
{
    // Explicit cast reads the context as the session that the use is of
    CliDebugSession *const session = (CliDebugSession *)context;
    session->users -= 1u;
    EMBED_CALL(session_freed_where_finish, DebugSessionCtx, .session = session);
}

void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args)
{
    // the adapter's reference goes before the job, since its last reference waits on the adapter's reader
    EMBED_CALL(cli_dap.unref, CliDapCfg, .dap = args->session->dap);
    cli_debug_run(debug_let_go_job, args->session);
}

void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args)
{
    CliDebugSession *const session = args->session;
    if (session->positioned_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(session->positioned_cell, g_cli_debug_owner);
    }
    if (session->data_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(session->data_cell, g_cli_debug_owner);
    }
    session->positioned_cell = NULL;
    session->positioned_count = 0u;
    session->positioned_capacity = 0u;
    session->data_cell = NULL;
    session->data_count = 0u;
    session->data_capacity = 0u;
}

static CliDebugSession *cli_debug_position_run(void)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &g_cli_debug.sessions[at];
        if (!session->reserved)
        {
            session->reserved = 1;
            session->list_entries = 0;
            session->adapter_ended = 0;
            session->users = 1u;
            session->dap = NULL;
            // the two lists in movable cells at their max, both or neither
            session->positioned_cell = g_platform_guard->movable_buf_alloc(
                (unsigned long long)CLI_DEBUG_POSITIONED * sizeof(long long), g_cli_debug_owner);
            session->data_cell = (session->positioned_cell != NULL)
                                     ? g_platform_guard->movable_buf_alloc(
                                           (unsigned long long)CLI_DEBUG_DATA * CLI_NAME_MAX_LEN, g_cli_debug_owner)
                                     : NULL;
            session->positioned_count = 0u;
            session->positioned_capacity = 0u;
            session->data_count = 0u;
            session->data_capacity = 0u;
            if (session->data_cell != NULL)
            {
                session->positioned_capacity = CLI_DEBUG_POSITIONED;
                session->data_capacity = CLI_DEBUG_DATA;
            }
            else
            {
                EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx,
                           .session = session);
            }
            EMBED_ATOMIC_STORE(&session->watching, 0u);
            EMBED_ATOMIC_STORE(&session->scripted, 0u);
            session->has_across = 0;
            EMBED_ATOMIC_STORE(&session->pid, 0ULL);
            EMBED_ATOMIC_STORE(&session->initialized, 0u);
            memor.set(&(MemoriaCfg){.dst = &session->info, .val = 0, .bytes = sizeof(session->info)});
            return session;
        }
    }
    return NULL;
}

// One call of cli_debug_position as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    CliDebugSession *result;
} CliSessionsJobDebugPosition;

// the job of cli_debug_position, run by the thread that holds the claim of the sessions
static void cli_debug_position_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugPosition *const call = (CliSessionsJobDebugPosition *)context;
    call->result = cli_debug_position_run();
}

CliDebugSession *cli_debug_position(void)
{
    CliSessionsJobDebugPosition call = {NULL};
    cli_debug_run(cli_debug_position_job, &call);
    return call.result;
}

static CliDebugSession *cli_debug_native_get_run(const CliDebugErrMsgIdCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &g_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && session->info.has_parent &&
            (session->info.parent == args->id) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = session->info.language, .other = "python", .cap = CLI_POOL_BYTES})) &&
            session->info.has_process)
        {
            session->users += 1u;
            EMBED_CALL(cli_dap.ref, CliDapCfg, .dap = session->dap);
            return session;
        }
    }
    return NULL;
}

// One call of cli_debug_native_get as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugErrMsgIdCtx *args;
    CliDebugSession *result;
} CliSessionsJobDebugNativeGet;

// the job of cli_debug_native_get, run by the thread that holds the claim of the sessions
static void cli_debug_native_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugNativeGet *const call = (CliSessionsJobDebugNativeGet *)context;
    call->result = cli_debug_native_get_run(call->args);
}

CliDebugSession *cli_debug_native_get(const CliDebugErrMsgIdCtx *args)
{
    CliSessionsJobDebugNativeGet call = {args, NULL};
    cli_debug_run(cli_debug_native_get_job, &call);
    return call.result;
}

CliDebugAnswer *cli_debug_answer_alloc(void)
{
    CliDebugAnswer *answer = NULL;
    while (answer == NULL)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_answers_wake);
        DebugAnswerPlaceJob place = {CLI_DEBUG_ANSWERS};
        cli_job_ring_run(&s_answer_jobs, debug_answer_place_taken_job, &place);
        answer = (place.at < CLI_DEBUG_ANSWERS) ? &s_answers[place.at] : NULL;
        if (answer == NULL)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_answers_wake, .seen = wake_seen);
        }
    }
    platform_text_begun(&answer->args, CLI_DEBUG_ARGS, platform_place_g_cli_debug_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &answer->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    answer->root = CLI_JSON_NONE;
    return answer;
}

void cli_debug_answer_free(const CliDebugSessionCommandCtx *args)
{
    platform_text_ended(&args->answer->args);
    g_platform_guard->persistent_buf_release(args->answer->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), args->answer->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&args->answer->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    // the request lies in the table of the places, at or past its start
    DebugAnswerPlaceJob place = {(unsigned int)(args->answer - s_answers)};
    cli_job_ring_run(&s_answer_jobs, debug_answer_place_given_job, &place);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_answers_wake);
}

int cli_debug_request(const CliDebugSessionCommandCtx *args)
{
    const char *command = args->command;
    CliDebugAnswer *answer = args->answer;
    unsigned long long wait = args->wait;
    VerbaLinea *err_msg = args->err_msg;
    if (!mmgr_line_ok(&answer->args.line))
    {
        mmgr_line_put(err_msg, "the arguments of the request are too large");
        return 0;
    }
    // the arguments as written, an empty object where none are; and the work state emptied for a request after this one
    const unsigned long long written = platform_text_size(&answer->args);
    g_platform_guard->persistent_buf_release(answer->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), answer->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&answer->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    CliLspAnswer reply;
    const int answered =
        EMBED_CALL(cli_dap_err_msg.request, CliDapErrMsgCfg, .dap = args->session->dap, .command = command,
                   .arguments = (written > 0ULL) ? answer->args.cell : "{}",
                   .length = (written > 0ULL) ? written : 2ULL, .wait = wait, .answer = &reply, .err_msg = err_msg);
    platform_text_reset(&answer->args);
    if (!answered)
    {
        return 0;
    }
    answer->root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                              .json = &answer->json, .text = reply.text, .size = reply.size, .nodes_more = 0u,
                              .text_more = 0ULL, .err_msg = err_msg, .owner = g_cli_debug_owner);
    g_platform_guard->persistent_buf_release(reply.message, g_cli_debug_owner);
    return answer->root != CLI_JSON_NONE;
}

void cli_debug_info_write(const CliDebugInfoCtx *args)
{
    mmgr_line_put(args->out, "{\"id\":");
    mmgr_line_decimal(args->out, args->info->id, 1u);
    mmgr_line_put(args->out, ",\"name\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->name, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(args->out, ",\"tool\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->tool,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->tool, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(args->out, ",\"language\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->language, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(args->out, ",\"parent\":");
    if (args->info->has_parent)
    {
        mmgr_line_decimal(args->out, args->info->parent, 1u);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, ",\"filters\":[");
    for (unsigned int at = 0u; at < args->info->filter_count; at += 1u)
    {
        const CliDebugFilter *const filter = &args->info->filters[at];
        mmgr_line_put(args->out, (at > 0u) ? ",{\"filter\":" : "{\"filter\":");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)filter->filter,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = filter->filter, .cap = CLI_POOL_BYTES}));
        mmgr_line_put(args->out, ",\"label\":");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)filter->label,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = filter->label, .cap = CLI_POOL_BYTES}));
        mmgr_line_put(args->out, filter->on ? ",\"on\":true}" : ",\"on\":false}");
    }
    const int can[7] = {args->info->conditions,  args->info->hits,           args->info->logs, args->info->memory,
                        args->info->disassembly, args->info->exception_info, args->info->data};
    const char *const names[7] = {"conditions", "hits", "logs", "memory", "disassembly", "exception_info", "data"};
    mmgr_line_ch(args->out, ']');
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        mmgr_line_put(args->out, ",\"");
        mmgr_line_put(args->out, names[at]);
        mmgr_line_put(args->out, can[at] ? "\":true" : "\":false");
    }
    mmgr_line_put(args->out, ",\"process\":");
    if (args->info->has_process)
    {
        mmgr_line_decimal(args->out, args->info->process, 1u);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, args->info->step_back ? ",\"step_back\":true" : ",\"step_back\":false");
    mmgr_line_put(args->out, args->info->recorded ? ",\"recorded\":true}" : ",\"recorded\":false}");
}

static void cli_debug_sessions_run(const CliDebugOutErrMsgIdStepCfg *args)
{
    unsigned long long last = 0ULL;
    int written = 0;
    mmgr_line_ch(args->out, '[');
    // by number, the order that they started in
    for (;;)
    {
        const CliDebugSession *next = NULL;
        for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
        {
            const CliDebugSession *const one = &g_cli_debug.sessions[at];
            if (one->reserved && one->list_entries && (one->info.id > last) &&
                ((next == NULL) || (one->info.id < next->info.id)))
            {
                next = one;
            }
        }
        if (next == NULL)
        {
            break;
        }
        mmgr_line_put(args->out, written ? "," : "");
        EMBED_CALL(cli_debug_info_internal.info_write, CliDebugInfoCtx, .info = &next->info, .out = args->out);
        written = 1;
        last = next->info.id;
    }
    mmgr_line_ch(args->out, ']');
}

// One call of cli_debug_sessions as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugOutErrMsgIdStepCfg *args;
} CliSessionsJobDebugSessions;

// the job of cli_debug_sessions, run by the thread that holds the claim of the sessions
static void cli_debug_sessions_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugSessions *const call = (CliSessionsJobDebugSessions *)context;
    cli_debug_sessions_run(call->args);
}

void cli_debug_sessions(const CliDebugOutErrMsgIdStepCfg *args)
{
    CliSessionsJobDebugSessions call = {args};
    cli_debug_run(cli_debug_sessions_job, &call);
}

static int cli_debug_running_run(void)
{
    int running = 0;
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        running = running || (g_cli_debug.sessions[at].reserved && g_cli_debug.sessions[at].list_entries);
    }
    return running;
}

// One call of cli_debug_running as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliSessionsJobDebugRunning;

// the job of cli_debug_running, run by the thread that holds the claim of the sessions
static void cli_debug_running_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugRunning *const call = (CliSessionsJobDebugRunning *)context;
    call->result = cli_debug_running_run();
}

int cli_debug_running(void)
{
    CliSessionsJobDebugRunning call = {0};
    cli_debug_run(cli_debug_running_job, &call);
    return call.result;
}

// The breakpoints that an answer placed: the session, their numbers and how many
typedef struct
{
    CliDebugSession *session;
    long long number[CLI_DEBUG_POSITIONED];
    unsigned int count;
} CliDebugPlaced;

// each breakpoint placed put after the session's, as many as its list holds, as a job of the sessions
static void debug_placed_job(void *context)
{
    // Explicit cast reads the context as the breakpoints placed
    const CliDebugPlaced *const placed = (const CliDebugPlaced *)context;
    CliDebugSession *const session = placed->session;
    for (unsigned int at = 0u; (at < placed->count) && (session->positioned_count < session->positioned_capacity);
         at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = session->positioned_cell,
                                .offset = (unsigned long long)session->positioned_count * sizeof(placed->number[at]),
                                .src = &placed->number[at],
                                .bytes = sizeof(placed->number[at])});
        session->positioned_count += 1u;
    }
}

int cli_debug_set(const CliDebugSessionCtx *args)
{
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"source\":{\"path\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->file,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&answer->args.line, "},\"breakpoints\":");
    EMBED_CALL(cli_debug_session_internal.breakpoints_write, CliDebugSessionCtx, .json = args->json,
               .breakpoints = args->breakpoints, .out = &answer->args.line);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = args->session,
                    .command = "setBreakpoints", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        return 0;
    }
    const CliJson *const reply = &answer->json;
    const unsigned int positioned = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = reply, .object = answer->root, .name = "breakpoints");
    // the numbers of the breakpoints placed, read out of the answer, then put in the session's list as one job
    CliDebugPlaced placed = {args->session, {0}, 0u};
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = reply, .array = positioned, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        long long number = 0LL;
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = reply, .array = positioned, .index = at);
        if (!EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = reply,
                        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = reply,
                                           .object = one, .name = "id"),
                        .value = &number))
        {
            continue;
        }
        if (placed.count < CLI_DEBUG_POSITIONED)
        {
            placed.number[placed.count] = number;
            placed.count += 1u;
        }
    }
    cli_debug_run(debug_placed_job, &placed);
    // each answer paired with the breakpoint requested in its turn, as many as both have
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u;
         (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = reply,
                     .array = positioned, .index = at) != CLI_JSON_NONE) &&
         (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = args->json,
                     .array = args->breakpoints, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = reply, .array = positioned, .index = at);
        unsigned long long line = 0ULL;
        if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                       .json = reply,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = reply,
                                          .object = one, .name = "line"),
                       .value_u64s = &line))
        {
            line = (line > 0ULL) ? line - 1ULL : 0ULL;
        }
        else
        {
            (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                             .json = args->json,
                             .node = EMBED_CALL(
                                 cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                 .object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                      .json_read = args->json, .array = args->breakpoints, .index = at),
                                 .name = "line"),
                             .value_u64s = &line);
        }
        mmgr_line_put(args->out, (at > 0u) ? ",[" : "[");
        // a line retains its low 32 bits, as the window's line numbers are
        mmgr_line_decimal(args->out, line & 0xffffffffULL, 1u);
        mmgr_line_put(args->out, EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                                            .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                               .json_read = reply, .object = one, .name = "verified"))
                                     ? ",true]"
                                     : ",false]");
    }
    mmgr_line_ch(args->out, ']');
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return 1;
}

// The sessions that debug a file: the file, the number of each, and how many
typedef struct
{
    const char *path;
    unsigned long long id[CLI_DEBUG_SESSIONS];
    unsigned int count;
} CliDebugDebugging;

// the number of each listed session whose language debugs the file, as a job of the sessions
static void debug_debugging_job(void *context)
{
    // Explicit cast reads the context as the sessions that debug the file
    CliDebugDebugging *const debugging = (CliDebugDebugging *)context;
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        const CliDebugSession *const session = &g_cli_debug.sessions[at];
        if (session->reserved && session->list_entries &&
            EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = session->info.language,
                       .file = debugging->path))
        {
            debugging->id[debugging->count] = session->info.id;
            debugging->count += 1u;
        }
    }
}

void cli_debug_breakpoints(const CliDebugRootJsonCfg *args)
{
    char full[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->path, .joined = full);
    const unsigned long long start = args->out->at;
    int positioned = 0;
    CliDebugDebugging debugging = {args->path, {0ULL}, 0u};
    cli_debug_run(debug_debugging_job, &debugging);
    for (unsigned int at = 0u; at < debugging.count; at += 1u)
    {
        const int allocs = 1;
        const unsigned long long id = debugging.id[at];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        CliDebugSession *const reserved =
            allocs ? EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = id, .err_msg = &err_msg)
                   : NULL;
        if (reserved == NULL)
        {
            continue;
        }
        // the call reports the first session's lines. It sets the others and passes over their lines
        const unsigned long long before = args->out->at;
        if (EMBED_CALL(cli_debug_session_internal.set, CliDebugSessionCtx, .session = reserved, .file = full,
                       .json = args->json, .breakpoints = args->breakpoints, .out = args->out, .err_msg = &err_msg) &&
            !positioned)
        {
            positioned = 1;
        }
        else
        {
            args->out->at = before;
        }
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = reserved);
    }
    if (!positioned)
    {
        args->out->at = start;
        mmgr_line_put(args->out, "null");
    }
}

static void cli_debug_process_run(const CliDebugCfg *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &g_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && (session->info.id == args->id))
        {
            session->info.has_process = 1;
            session->info.process = args->pid;
        }
    }
}

// One call of cli_debug_process as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugCfg *args;
} CliSessionsJobDebugProcess;

// the job of cli_debug_process, run by the thread that holds the claim of the sessions
static void cli_debug_process_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugProcess *const call = (CliSessionsJobDebugProcess *)context;
    cli_debug_process_run(call->args);
}

void cli_debug_process(const CliDebugCfg *args)
{
    CliSessionsJobDebugProcess call = {args};
    cli_debug_run(cli_debug_process_job, &call);
}

// The session's own use given back on a thread of its own ends it, as an adapter's event, received on the adapter's
// reader. The adapter waits on that reader as the call lets it go.
//
// No caller waits for the thread, and the release works in cells of the pool. Thus it holds a pass of the pool. Where
// the pool closed first, the process ends, and the thread gives back nothing
static void session_free(void *context)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx,
               .session = (CliDebugSession *)context);
    platform_pool_pass_left(&pass);
}

// The sessions that an end or a stop takes off the list: the session asked for, and whether its sessions go with
// it. Then whether every session goes, each session taken off, and how many
typedef struct
{
    unsigned long long id;
    int children;
    int every;
    CliDebugSession *ended[CLI_DEBUG_SESSIONS];
    unsigned int count;
} CliDebugEnding;

// Each session that the end or the stop names taken off the list, as a job of the sessions. That is the session, or
// every session, and where `children`, each session that it started, and each that they started in turn
static void debug_ending_job(void *context)
{
    // Explicit cast reads the context as the sessions to take off the list
    CliDebugEnding *const ending = (CliDebugEnding *)context;
    unsigned long long deleted[CLI_DEBUG_SESSIONS + 1u];
    unsigned int going = 1u;
    deleted[0] = ending->id;
    while (going > 0u)
    {
        going -= 1u;
        const unsigned long long one = deleted[going];
        for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
        {
            CliDebugSession *const session = &g_cli_debug.sessions[at];
            const int named = ending->every || (session->info.id == one) ||
                              (ending->children && session->info.has_parent && (session->info.parent == one));
            if (!session->reserved || !session->list_entries || !named)
            {
                continue;
            }
            session->list_entries = 0;
            ending->ended[ending->count] = session;
            ending->count += 1u;
            if (ending->children && (session->info.id != one) && (going < CLI_DEBUG_SESSIONS))
            {
                deleted[going] = session->info.id;
                going += 1u;
            }
        }
    }
}

void cli_debug_end(const CliDebugCfg *args)
{
    CliDebugEnding ending = {.id = args->id, .children = 0, .every = 0, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    if (ending.count == 0u)
    {
        return;
    }
    CliDebugSession *const ended = ending.ended[0];
    ended->provider = (CliThread){session_free, ended};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &ended->provider))
    {
        session_free(ended);
    }
}

void cli_debug_stop(const CliDebugCfg *args)
{
    CliDebugEnding ending = {.id = args->id, .children = 1, .every = 0, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    for (unsigned int at = 0u; at < ending.count; at += 1u)
    {
        EMBED_CALL(cli_dap.stop, CliDapCfg, .dap = ending.ended[at]->dap);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = ending.ended[at]);
    }
}

void cli_debug_stop_all(void)
{
    CliDebugEnding ending = {.id = 0ULL, .children = 0, .every = 1, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    for (unsigned int at = 0u; at < ending.count; at += 1u)
    {
        EMBED_CALL(cli_dap.stop, CliDapCfg, .dap = ending.ended[at]->dap);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = ending.ended[at]);
    }
}
