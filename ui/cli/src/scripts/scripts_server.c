// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_server.c: what the language server of a script plugin sends, taken to the plugin's host (scripts_internal.h).
// The servers module sends each message as the event `plugin-server`. The event goes on a ticket ring of
// embedded_types, behind its turnstiles, and one worker thread pops the tickets in order. The worker asks the host with the source `server`. Where the message is a request,
// the worker answers the server with the host's answer, or null where the host has none
#include "../command_line/pool.h"
#include "../servers/lsp.h"
#include "../servers/servers.h"
#include "scripts_internal.h"

// the most messages that wait on the ring as a shift, and the most bytes of the host's answer to one
#define CLI_SCRIPTS_SERVER_SHIFT 6u
#define CLI_SCRIPTS_SERVER_ANSWER (1ULL << 20u)

// One message on the ring: the event's JSON in a persistent cell of its own, and its bytes. The worker gives the cell
// of the message back
typedef struct
{
    char *json;
    unsigned long long size;
} ScriptsServerMessage;

// The ring over its places and its turnstiles, zeros at rest. The next ticket that an emitter claims, and the next that
// the worker pops, which the worker alone reads and writes. The wake that the worker waits on, the worker, and 1 once
// it started
static EmbedTicketRingSlot s_slots[1u << CLI_SCRIPTS_SERVER_SHIFT];
static EmbedTicketRing s_ring = {.mask = (1u << CLI_SCRIPTS_SERVER_SHIFT) - 1u, .slots = s_slots};
static EmbedTurnstiles s_turnstiles;
static embed_atomic_u32 s_ticket;
static embed_u32 s_taken;
static CliWake s_queue_wake = CLI_WAKE_INIT;
static CliThread s_worker;
static embed_atomic_u32 s_started;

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

// the member `name` of the event's JSON: where its JSON starts and its bytes. 1, or 0 where the event has none
EMBED_INLINE int server_member(const ScriptsServerCtx *args)
{
    return EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->body, .size_value = args->size,
                      .name = args->name, .start = args->start, .length_pointer = args->length);
}

// the string member `name` of the event's JSON into `out`, sized for `capacity`: 1, or 0 where it is no string or
// does not fit
EMBED_INLINE int server_string(const ScriptsServerCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    return EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = args->name,
                      .start = &start, .length = &length) &&
           EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = args->body + start, .length = length,
                      .out_capacity = args->out, .capacity = args->capacity);
}

// One message taken to the host of its plugin. A request of the server gets the host's answer
EMBED_INLINE void server_taken(const ScriptsServerCtx *args)
{
    char id[CLI_NAME_MAX_LEN];
    char method[256];
    unsigned long long params = 0ULL;
    unsigned long long params_size = 0ULL;
    unsigned long long request = 0ULL;
    unsigned long long request_size = 0ULL;
    if (!EMBED_CALL(server_string, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "plugin",
                    .out = id, .capacity = sizeof(id)) ||
        !EMBED_CALL(server_string, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "method",
                    .out = method, .capacity = sizeof(method)) ||
        !EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "params",
                    .start = &params, .length = &params_size) ||
        !EMBED_CALL(server_member, ScriptsServerCtx, .body = args->body, .size = args->size, .name = "request",
                    .start = &request, .length = &request_size))
    {
        return;
    }
    char *const answer_text = g_platform_guard->temporary_buf_alloc(CLI_SCRIPTS_SERVER_ANSWER, g_cli_scripts_owner);
    VerbaLinea answer = mmgr_line_over(answer_text, (answer_text != NULL) ? CLI_SCRIPTS_SERVER_ANSWER : 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered =
        EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = id, .source = CLI_SCRIPTS_SERVER, .name = method,
                   .value = args->body + params, .length = params_size, .answer = &answer, .err_msg = &err_msg);
    const int is_request =
        !((request_size == 4ULL) &&
          cellul.starts(&(CatenaFinitaCfg){.src = args->body + request, .other = "null", .cap = 4u}));
    char request_text[64];
    if (is_request && (request_size < sizeof(request_text)))
    {
        memor.cpy(&(MemoriaCfg){.dst = request_text, .src = args->body + request, .bytes = (embed_word)request_size});
        request_text[request_size] = '\0';
        const int has = answered && mmgr_line_ok(&answer) && (answer.at > 0ULL);
        err_msg.at = 0ULL;
        (void)EMBED_CALL(cli_servers_err_msg_id.plugin_answer, CliServersErrMsgIdCfg, .err_msg = &err_msg, .id = id,
                         .request = request_text, .result_text = has ? answer_text : "null",
                         .length = has ? answer.at : 4ULL);
    }
    g_platform_guard->persistent_buf_release(answer_text, g_cli_scripts_owner);
}

// the worker: each message on the ring popped in the order of its ticket, and a wait while no emitter pushed one
static void server_work(void *context)
{
    (void)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_queue_wake);
        embed_word stamp = 0u;
        if (!cli_ticket_pushed(&s_ring, s_taken, &stamp))
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_queue_wake, .seen = seen);
            continue;
        }
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = NULL;
        embed_u64 found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_turnstiles, address, &s_ring, stamp,
                         &popped, &found);
        // Explicit cast reads the job of the place as the message that its emitter pushed
        ScriptsServerMessage *const message = (ScriptsServerMessage *)popped;
        // No caller waits for the worker, and a message works in cells of the pool. Thus each message holds a pass of
        // the pool, and the worker holds none while it waits. Where the pool refuses the pass, the process ends. The
        // worker then releases the ticket's place alone, which is static, and ends
        PlatformPoolPass pass;
        const int open = platform_pool_pass_entered(&pass);
        if (open && (message != NULL))
        {
            EMBED_CALL(server_taken, ScriptsServerCtx, .body = message->json, .size = message->size);
            g_platform_guard->persistent_buf_release(message->json, g_cli_scripts_owner);
            g_platform_guard->persistent_buf_release(message, g_cli_scripts_owner);
        }
        if (open)
        {
            platform_pool_pass_left(&pass);
        }
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_turnstiles, &s_ring, stamp,
                         &found);
        s_taken += 1u;
        if (!open)
        {
            return;
        }
    }
}

// The worker started where it has not started. One compare-and-swap claims the start, and a start that the system
// refused gives the claim back for the next emit
static void server_worker_started(void)
{
    embed_u32 none = 0u;
    if (!EMBED_ATOMIC_CAS_32(&s_started, &none, 1u))
    {
        return;
    }
    s_worker = (CliThread){server_work, NULL, 0u};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_worker))
    {
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_started, 0u);
    }
}

// The next ticket claimed where its place has room: one compare-and-swap moves the count of tickets on. 1 with the
// ticket in `*ticket`, or 0 where the ring holds a lap of messages
static int server_ticket_claimed(embed_u32 *ticket)
{
    embed_u32 next = EMBED_ATOMIC_LOAD(&s_ticket);
    for (;;)
    {
        if (!cli_ticket_room(&s_ring, next))
        {
            return 0;
        }
        if (EMBED_ATOMIC_CAS_32(&s_ticket, &next, next + 1u))
        {
            *ticket = next;
            return 1;
        }
    }
}

void cli_scripts_server_emit(const CliEachEventJsonSizeCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->event, .other = "plugin-server", .cap = 16u}))
    {
        return;
    }
    char *const json = g_platform_guard->persistent_buf_alloc(args->size + 1ULL, g_cli_scripts_owner);
    if (json == NULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = json, .src = args->json, .bytes = (embed_word)args->size});
    json[args->size] = '\0';
    ScriptsServerMessage *const message =
        (ScriptsServerMessage *)g_platform_guard->persistent_buf_alloc(sizeof(ScriptsServerMessage), g_cli_scripts_owner);
    embed_u32 ticket = 0u;
    // the call drops a message that finds the ring full, as the emit waits for no worker
    if ((message == NULL) || !server_ticket_claimed(&ticket))
    {
        g_platform_guard->persistent_buf_release(message, g_cli_scripts_owner);
        g_platform_guard->persistent_buf_release(json, g_cli_scripts_owner);
        return;
    }
    *message = (ScriptsServerMessage){json, args->size};
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the address of the message as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)message;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_turnstiles, address, &s_ring, stamp,
                     &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_turnstiles, address, &s_ring, stamp,
                     message, &found);
    server_worker_started();
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_queue_wake);
}
