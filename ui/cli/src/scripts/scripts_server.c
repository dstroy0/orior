// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_server.c: what the language server of a script plugin sends, taken to the plugin's host (scripts_internal.h).
// The servers module sends each message as the event `plugin-server`. The event goes into a table of the messages that
// wait, and one worker thread takes them in the order that they came. The worker asks the host with the source
// `server`. Where the message is a request, the worker answers the server with the host's answer, or null where the
// host has none
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "scripts_internal.h"

// the most messages that wait, as a shift, and the most bytes of the host's answer to one
#define CLI_SCRIPTS_SERVER_SHIFT 6u
#define CLI_SCRIPTS_SERVER_PLACES (1u << CLI_SCRIPTS_SERVER_SHIFT)
#define CLI_SCRIPTS_SERVER_ANSWER (1ULL << 20u)

// One message that waits: the event's JSON in a persistent cell of its own, and its bytes. The worker gives the cell
// of the message back
typedef struct
{
    char *json;
    unsigned long long size;
} ScriptsServerMessage;

// The messages that wait, in the order that they came: their places, the first place and how many wait. Then 1 once a
// start claimed the worker. Only a job of the ring reads and writes them. The worker waits on the wake while no
// message waits
static ScriptsServerMessage *s_waiting[CLI_SCRIPTS_SERVER_PLACES];
static unsigned int s_first;
static unsigned int s_count;
static int s_started;
static JobRing s_server_jobs = JOB_RING_INIT(s_server_jobs);
static Wake s_queue_wake = WAKE_INIT;
static Thread s_worker;

typedef struct
{
    const char *body;
    unsigned long long size;
    const char *name;
    char *out;
    unsigned long long capacity;
    unsigned long long *start;
    unsigned long long *length;
} ScriptsServerCtx;

// One push or take of the messages as a job of the ring: the message, then the results as the job ends. `pushed` is 1
// where the message went in, and `start` is 1 where this push claimed the start of the worker
typedef struct
{
    ScriptsServerMessage *message;
    int pushed;
    int start;
} ScriptsServerJob;

// The job of a push: the message put after the last where a place is free. The push claims the start of the worker
// where no push claimed it
static void server_pushed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsServerJob *const call = (ScriptsServerJob *)context;
    call->pushed = s_count < CLI_SCRIPTS_SERVER_PLACES;
    if (call->pushed)
    {
        s_waiting[(s_first + s_count) & (CLI_SCRIPTS_SERVER_PLACES - 1u)] = call->message;
        s_count += 1u;
    }
    call->start = !s_started;
    s_started = 1;
}

// the job of a take: the first message that waits taken out, EMBED_NULL where none waits
static void server_taken_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsServerJob *const call = (ScriptsServerJob *)context;
    call->message = EMBED_NULL;
    if (s_count > 0u)
    {
        call->message = s_waiting[s_first];
        s_waiting[s_first] = EMBED_NULL;
        s_first = (s_first + 1u) & (CLI_SCRIPTS_SERVER_PLACES - 1u);
        s_count -= 1u;
    }
}

// the job of a start that the system refused: the claim given back for the next push
static void server_unstarted_job(void *context)
{
    (void)context;
    s_started = 0;
}

// the member `name` of the event's JSON: where its JSON starts and its bytes. 1, or 0 where the event has none
EMBED_INLINE int server_member(const ScriptsServerCtx *args)
{
    return EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->body, .size_value = args->size, .name = args->name,
                      .start = args->start, .length_pointer = args->length);
}

// the string member `name` of the event's JSON into `out`, sized for `capacity`: 1, or 0 where it is no string or
// does not fit
EMBED_INLINE int server_string(const ScriptsServerCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    return EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = args->name,
                      .start = &start, .length = &length) &&
           EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->body + start, .length = length,
                      .out_capacity = args->out, .capacity = args->capacity);
}

// One message taken to the host of its plugin. A request of the server gets the host's answer
EMBED_INLINE void server_taken(const ScriptsServerCtx *args)
{
    char id[NAME_MAX_LEN];
    char method[256];
    unsigned long long params = 0ULL;
    unsigned long long params_size = 0ULL;
    unsigned long long request = 0ULL;
    unsigned long long request_size = 0ULL;
    if (!EMBED_CALL(server_string, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "plugin",
                    .out = id, .capacity = EMBED_SIZEOF(id)) ||
        !EMBED_CALL(server_string, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "method",
                    .out = method, .capacity = EMBED_SIZEOF(method)) ||
        !EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "params",
                    .start = &params, .length = &params_size) ||
        !EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "request",
                    .start = &request, .length = &request_size))
    {
        return;
    }
    char *const answer_text = g_platform_guard->temporary_buf_alloc(CLI_SCRIPTS_SERVER_ANSWER, g_scripts_owner);
    VerbaLinea answer = mmgr_line_over(answer_text, (answer_text != EMBED_NULL) ? CLI_SCRIPTS_SERVER_ANSWER : 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int answered =
        EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = id, .source = CLI_SCRIPTS_SERVER, .name = method,
                   .value = args->body + params, .length = params_size, .answer = &answer, .err_msg = &err_msg);
    const int is_request =
        !((request_size == 4ULL) &&
          cellul.starts(&(CatenaFinitaCfg){.src = args->body + request, .other = "null", .cap = 4u}));
    char request_text[64];
    if (is_request && (request_size < EMBED_SIZEOF(request_text)))
    {
        memor.cpy(&(MemoriaCfg){.dst = request_text, .src = args->body + request, .bytes = (embed_word)request_size});
        request_text[request_size] = '\0';
        const int has = answered && mmgr_line_ok(&answer) && (answer.at > 0ULL);
        err_msg.at = 0ULL;
        (void)EMBED_CALL(servers_err_msg_id.plugin_answer, ServersErrMsgIdCfg, .err_msg = &err_msg, .id = id,
                         .request = request_text, .result_text = has ? answer_text : "null",
                         .length = has ? answer.at : 4ULL);
    }
    g_platform_guard->buf_release(answer_text, g_scripts_owner);
}

// The worker: each message taken in the order that it came, and a wait while no message waits. No caller waits for
// the worker, and a message works in cells of the pool. Thus each message holds a pass of the pool, and the worker
// holds none while it waits. Where the pool refuses the pass, the process ends, and the worker ends with it
static void server_work(void *context)
{
    (void)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_wake);
        ScriptsServerJob taken = {EMBED_NULL, 0, 0};
        job_ring_run(&s_server_jobs, server_taken_job, &taken);
        if (taken.message == EMBED_NULL)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_queue_wake, .seen = seen);
            continue;
        }
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        EMBED_CALL(server_taken, ScriptsServerCtx, .body = taken.message->json, .size = taken.message->size);
        g_platform_guard->buf_release(taken.message->json, g_scripts_owner);
        g_platform_guard->buf_release(taken.message, g_scripts_owner);
        platform_pool_pass_left(&pass);
    }
}

void cli_scripts_server_emit(const EachEventJsonSizeCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->event, .other = "plugin-server", .cap = 16u}))
    {
        return;
    }
    // The worker gives the message and its JSON back after it reads them, past this call: the persistent tier
    char *const json = g_platform_guard->persistent_buf_alloc(args->size + 1ULL, g_scripts_owner);
    if (json == EMBED_NULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = json, .src = args->json, .bytes = (embed_word)args->size});
    json[args->size] = '\0';
    ScriptsServerMessage *const message = (ScriptsServerMessage *)g_platform_guard->persistent_buf_alloc(
        EMBED_SIZEOF(ScriptsServerMessage), g_scripts_owner);
    if (message == EMBED_NULL)
    {
        g_platform_guard->buf_release(json, g_scripts_owner);
        return;
    }
    *message = (ScriptsServerMessage){json, args->size};
    ScriptsServerJob pushed = {message, 0, 0};
    job_ring_run(&s_server_jobs, server_pushed_job, &pushed);
    // the call drops a message that finds the table full, as the emit waits for no worker
    if (!pushed.pushed)
    {
        g_platform_guard->buf_release(message, g_scripts_owner);
        g_platform_guard->buf_release(json, g_scripts_owner);
    }
    if (pushed.start)
    {
        s_worker = (Thread){server_work, EMBED_NULL, 0u};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_worker))
        {
            job_ring_run(&s_server_jobs, server_unstarted_job, EMBED_NULL);
        }
    }
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
}
