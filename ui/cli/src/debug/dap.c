// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap.c: a debug adapter connected to. The call reads what it writes on a thread of its own, and passes each response
// to the request that waits on it. It receives each event, and refuses each request of the adapter's own. Also requests
// sent and waited on, and the adapter ended
#include "../../../../includes/develop/debug/dap.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/debug/dap_internal.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"

// a place for an adapter, taken, referenced once and made empty, EMBED_NULL where every place is in use (dap.c)
static Dap *dap_position_alloc(void);
// the adapter's readers started. A thread of its own reads what the adapter writes, and passes each response to the
// request that waits on it. It receives each event and refuses each request of the adapter's. For a program, it keeps
// what the program writes to its errors (dap.c)
static void dap_readers_start(const DebugDapCtx *args);
// the adapter ended: its connection ended, its process ended and waited on, an adapter in impero notified no more
// comes
static void dap_end(const DebugDapCtx *args);
// what an adapter in impero connects through, let go as it is (dap.c)
static void dap_within_let_go(const DebugDapCtx *args);

typedef struct
{
    void (*readers_start)(const DebugDapCtx *args);
    void (*end)(const DebugDapCtx *args);
    void (*within_let_go)(const DebugDapCtx *args);
} DapNs;
EMBED_TABLE_LAYOUT(DapNs, readers_start, end, within_let_go);
EMBED_TABLE_STORAGE DapNs dap_internal EMBED_UNUSED = {
    .readers_start = dap_readers_start,
    .end = dap_end,
    .within_let_go = dap_within_let_go,
};

static Dap s_daps[DAPS_MAX];

// the sequence number that the call refuses the adapter's own requests from, past any that the client sends
#define CLI_DAP_REFUSED 1000000ULL

// The hook that the close of the pool runs before it drains the passes. Each adapter that still runs ends: its socket
// ends, and its program's whole group ends. The reader of an adapter holds a pass of the pool across its reads
// (dap_read), and the end of the adapter's output ends them. Thus the drain waits for the end and not for a message
// that never comes. The hook waits on no process
static void dap_places_closed(void)
{
    for (unsigned int at = 0u; at < DAPS_MAX; at += 1u)
    {
        const Dap *const dap = &s_daps[at];
        if (!dap->reserved)
        {
            continue;
        }
        if (dap->socket.handle != 0ULL)
        {
            EMBED_CALL(sock_internal.socket_end, SockCtx, .sock = &dap->socket);
        }
        if ((dap->type == DAP_PROGRAM) && !dap->ended && (dap->spawned.process != 0ULL))
        {
            EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &dap->spawned);
        }
    }
}

static Dap *dap_position_alloc(void)
{
    // the hook that ends each adapter as the pool closes, added once
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(dap_places_closed);
    }
    Dap *dap = EMBED_NULL;
    unsigned int at = 0u;
    while ((at < DAPS_MAX) && (dap == EMBED_NULL))
    {
        if (!s_daps[at].reserved)
        {
            dap = &s_daps[at];
            dap->reserved = 1;
            dap->refs = 1u;
        }
        at += 1u;
    }
    if (dap != EMBED_NULL)
    {
        dap->ended = 0;
        memor.set(&(MemoriaCfg){.dst = &dap->spawned, .val = 0, .bytes = EMBED_SIZEOF(dap->spawned)});
        dap->socket.handle = 0ULL;
        dap->wake = (Wake)WAKE_INIT;
        dap->next = 1ULL;
        memor.set(&(MemoriaCfg){.dst = dap->waiters, .val = 0, .bytes = EMBED_SIZEOF(dap->waiters)});
        dap->complaint_size = 0ULL;
        EMBED_ATOMIC_STORE(&dap->read_state, 0u);
        // the ring of the store that the readers and the callers share, begun empty
        dap->store = (JobRing)JOB_RING_INIT(dap->store);
    }
    return dap;
}

typedef struct
{
    const char *object;
    unsigned long long length;
    const char *name;
    char *out;
    unsigned long long capacity;
    Dap *dap;
    unsigned long long seq;
    char *message;
    const char *body;
    const char *error;
    unsigned long long size;
    const char *message_read;
    const char *line;
    unsigned long long used;
} DapCtx;
// the string of a member of a JSON object of `length` bytes into `out`, sized for `capacity`: 1, or 0 where it has none
EMBED_INLINE int dap_member_string(const DapCtx *args)
{
    unsigned long long length = args->length;
    const char *name = args->name;
    char *out = args->out;
    unsigned long long capacity = args->capacity;
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    return EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->object, .size_value = length, .name = name,
                      .start = &at, .length_pointer = &size) &&
           EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = args->object + at, .length = size,
                      .out_capacity = out, .capacity = capacity);
}

// a response passed to the request of `seq` that waits on it: `message` with its body in it, or its error. 1 where the
// message went to the request, which gives it back
static int dap_answer_run(const DapCtx *args)
{
    int transferred = 0;
    for (unsigned int at = 0u; at < DAP_WAITERS; at += 1u)
    {
        DapWaiter *const waiter = &args->dap->waiters[at];
        if ((waiter->state == DAP_WAIT_ASKED) && (waiter->seq == args->seq))
        {
            if (args->error != EMBED_NULL)
            {
                // the error is for display alone, and an error past its room shows cut to it
                (void)cellul.copy(
                    &(CatenaFinitaCfg){.dst = waiter->error, .src = args->error, .cap = EMBED_SIZEOF(waiter->error)});
            }
            else
            {
                waiter->answer = (LspAnswer){args->message, args->body, args->length};
                transferred = 1;
            }
            waiter->state = DAP_WAIT_CAME;
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &args->dap->wake);
            break;
        }
    }
    return transferred;
}

// One call of dap_answer as a job of the store of the adapter: its arguments, and its result as the job ends
typedef struct
{
    const DapCtx *args;
    int result;
} DapJobAnswer;

// the job of dap_answer, run by the thread that holds the claim of the store of the adapter
static void dap_answer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    DapJobAnswer *const call = (DapJobAnswer *)context;
    call->result = dap_answer_run(call->args);
}

EMBED_INLINE int dap_answer(const DapCtx *args)
{
    DapJobAnswer call = {args, 0};
    job_ring_run(&args->dap->store, dap_answer_job, &call);
    return call.result;
}

// a response read: its request's sequence number, and its body where it succeeded. Else its error, from the body's
// error's format or the response's message. 1 where `message` went with its answer
EMBED_INLINE int dap_response(const DapCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    unsigned long long seq = 0ULL;
    int whole = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message, .size_value = size,
                           .name = "request_seq", .start = &at, .length_pointer = &length) &&
                (length > 0ULL);
    unsigned long long character = at;
    while (whole && (character < at + length))
    {
        const unsigned long long digit = (unsigned long long)(args->message[character] - '0');
        // Explicit cast reads the byte as its code point
        whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->message[character]}) &&
                (seq <= (~0ULL - digit) / 10ULL);
        seq = whole ? (seq * 10ULL) + digit : seq;
        character += 1ULL;
    }
    if (!whole)
    {
        return 0;
    }
    unsigned long long body = 0ULL;
    unsigned long long body_size = 0ULL;
    const int has_body = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message, .size_value = size,
                                    .name = "body", .start = &body, .length_pointer = &body_size);
    const int success = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message, .size_value = size,
                                   .name = "success", .start = &at, .length_pointer = &length) &&
                        (length == 4ULL) &&
                        (memor.cmp(&(MemoriaCfg){.src = args->message + at, .other = "true", .bytes = 4u}) == 0);
    if (success)
    {
        if (has_body)
        {
            // the body ended by a 0 where it is: the byte after it is the message's own, read no more
            args->message[body + body_size] = '\0';
        }
        return EMBED_CALL(dap_answer, DapCtx, .dap = args->dap, .seq = seq, .message = args->message,
                          .body = has_body ? args->message + body : "null", .length = has_body ? body_size : 4ULL,
                          .error = EMBED_NULL);
    }
    char error[1024];
    unsigned long long inner = 0ULL;
    unsigned long long inner_size = 0ULL;
    const int formatted =
        has_body &&
        EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message + body, .size_value = body_size, .name = "error",
                   .start = &inner, .length_pointer = &inner_size) &&
        EMBED_CALL(dap_member_string, DapCtx, .object = args->message + body + inner, .length = inner_size,
                   .name = "format", .out = error, .capacity = EMBED_SIZEOF(error));
    if (!formatted && !EMBED_CALL(dap_member_string, DapCtx, .object = args->message, .length = size, .name = "message",
                                  .out = error, .capacity = EMBED_SIZEOF(error)))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = error, .src = command_line_message("dap.adapter-refused"), .cap = EMBED_SIZEOF(error)});
    }
    return EMBED_CALL(dap_answer, DapCtx, .dap = args->dap, .seq = seq, .message = EMBED_NULL, .body = EMBED_NULL,
                      .length = 0ULL, .error = error);
}

// a request of the adapter's own refused, as impero runs the program through the adapter
EMBED_INLINE void dap_reject(const DapCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    char number[24];
    VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&number_line, args->seq, 1u);
    const int has_seq = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message_read, .size_value = size,
                                   .name = "seq", .start = &at, .length_pointer = &length);
    unsigned long long command = 0ULL;
    unsigned long long command_size = 0ULL;
    const int has_command = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = args->message_read, .size_value = size,
                                       .name = "command", .start = &command, .length_pointer = &command_size);
    const LspPart sent[7] = {
        LSP_RAW("{\"seq\":"),
        {number, number_line.at, 0},
        LSP_RAW(",\"type\":\"response\",\"request_seq\":"),
        {has_seq ? args->message_read + at : "null", has_seq ? length : 4ULL, 0},
        LSP_RAW(",\"success\":false,\"command\":"),
        {has_command ? args->message_read + command : "null", has_command ? command_size : 4ULL, 0},
        LSP_RAW(",\"message\":\"impero runs the program through the adapter\"}"),
    };
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(lsp_writer_lock.send_parts, LspWriterLockCfg, .writer = &args->dap->input, .parts = sent,
                     .count = 7u, .err_msg = &unsent);
}

// the job of the end of the reads, run by the thread that holds the claim of the store of the adapter. Each request
// that still waits takes the error
static void dap_stopped_job(void *context)
{
    // Explicit cast reads the context as the adapter and the error
    const DapCtx *const args = (const DapCtx *)context;
    for (unsigned int at = 0u; at < DAP_WAITERS; at += 1u)
    {
        if (args->dap->waiters[at].state == DAP_WAIT_ASKED)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->dap->waiters[at].error,
                                                 .src = args->error,
                                                 .cap = EMBED_SIZEOF(args->dap->waiters[at].error)});
            args->dap->waiters[at].state = DAP_WAIT_CAME;
        }
    }
}

// What the adapter writes, read until it ends. The call receives each event, passes each response to its request, and
// refuses each request of the adapter's own. Then it tells every request that still waits that the adapter stopped, and
// receives its stop.
//
// No caller waits for the reader, and a read of a message reads into a cell of the pool. Thus the reader holds a pass
// of the pool across its reads, and the close of the pool ends the adapter first (dap_places_closed). Where the pool
// refuses the pass, the process ends, and the reader counts its end alone in the adapter's static place
static void dap_read(void *context)
{
    Dap *const dap = (Dap *)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &dap->wake);
        return;
    }
    unsigned long long refused = CLI_DAP_REFUSED;
    unsigned long long size = 0ULL;
    char *message = EMBED_NULL;
    char refusal[ERR_MSG_MAX_LEN];
    VerbaLinea refusal_line = {refusal, EMBED_SIZEOF(refusal), 0ULL};
    // each message read into a cell of its length, given back here unless it went with an answer
    while ((message = EMBED_CALL(lsp_reader_size.message_alloc, LspReaderSizeCfg, .reader = &dap->reader, .size = &size,
                                 .owner = g_debug_owner, .err_msg = &refusal_line)) != EMBED_NULL)
    {
        int transferred = 0;
        char type[32];
        if (!EMBED_CALL(dap_member_string, DapCtx, .object = message, .length = size, .name = "type", .out = type,
                        .capacity = EMBED_SIZEOF(type)))
        {
            type[0] = '\0';
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "event", .cap = POOL_BYTES}))
        {
            char event[256] = "";
            if (!EMBED_CALL(dap_member_string, DapCtx, .object = message, .length = size, .name = "event", .out = event,
                            .capacity = EMBED_SIZEOF(event)))
            {
                event[0] = '\0';
            }
            unsigned long long body = 0ULL;
            unsigned long long body_size = 0ULL;
            const int has_body = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = message, .size_value = size,
                                            .name = "body", .start = &body, .length_pointer = &body_size);
            dap->emit(dap->context, event, has_body ? message + body : "null", has_body ? body_size : 4ULL);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "response", .cap = POOL_BYTES}))
        {
            transferred = EMBED_CALL(dap_response, DapCtx, .dap = dap, .message = message, .size = size);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "request", .cap = POOL_BYTES}))
        {
            refused += 1ULL;
            EMBED_CALL(dap_reject, DapCtx, .dap = dap, .message_read = message, .size = size, .seq = refused);
        }
        if (!transferred)
        {
            g_platform_guard->buf_release(message, g_debug_owner);
        }
    }
    // a refused message ends the adapter's whole group at once, and its reason goes to every request that still waits
    (void)mmgr_line_finish(&refusal_line);
    const int was_refused = refusal_line.at != 0ULL;
    if (was_refused && (dap->spawned.process != 0ULL))
    {
        EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &dap->spawned);
    }
    DapCtx stopped = {.dap = dap, .error = was_refused ? refusal : command_line_message("dap.adapter-stopped")};
    job_ring_run(&dap->store, dap_stopped_job, &stopped);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &dap->wake);
    dap->emit(dap->context, "adapterStopped", "null", 4ULL);
    platform_pool_pass_left(&pass);
    (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &dap->wake);
}

// a line that the program adapter wrote to its errors, stored, trimmed, with "\n" after it. The call cuts the stored
// text to its last DAP_COMPLAINT bytes at a character's start
EMBED_INLINE void dap_complaint_store(const DapCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long end = args->used;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = (embed_u8)args->line[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = (embed_u8)args->line[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = args->dap->complaint + args->dap->complaint_size, .src = args->line + start, .bytes = end - start});
    args->dap->complaint_size += end - start;
    args->dap->complaint[args->dap->complaint_size] = '\n';
    args->dap->complaint_size += 1ULL;
    if (args->dap->complaint_size > DAP_COMPLAINT)
    {
        unsigned long long cut = args->dap->complaint_size - DAP_COMPLAINT;
        // The complaint ends in the newline put above, which is no UTF-8 continuation byte. The cut stops there at the
        // latest, and its test of the end never fails. The coverage report drops that test
        while ((cut < args->dap->complaint_size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
               (((unsigned char)args->dap->complaint[cut] & 0xc0u) == 0x80u))
        {
            cut += 1ULL;
        }
        memor.move_down(&(MemoriaCfg){
            .dst = args->dap->complaint, .src = args->dap->complaint + cut, .bytes = args->dap->complaint_size - cut});
        args->dap->complaint_size -= cut;
    }
}

// the job of dap_complaint_store, run by the thread that holds the claim of the store of the adapter
static void dap_complaint_store_job(void *context)
{
    // Explicit cast reads the context as the arguments of the store
    dap_complaint_store((const DapCtx *)context);
}

// a line the pipe's reader cut from the program adapter's errors, stored
static void dap_complaint_each(void *context, const char *line, unsigned long long used)
{
    // Explicit cast reads the context as the adapter
    Dap *const dap = (Dap *)context;
    DapCtx stored = {.dap = dap, .line = line, .used = used};
    job_ring_run(&dap->store, dap_complaint_store_job, &stored);
}

// what the program adapter writes to its errors, read until it ends, line by line. The call stores a line longer than
// the capacity in pieces of the capacity's length
static void dap_complaints_read(void *context)
{
    Dap *const dap = (Dap *)context;
    char line[DAP_COMPLAINT];
    EMBED_CALL(spawn_lines_internal.read, SpawnLinesCtx, .pipe_handle = dap->spawned.err, .line = line,
               .capacity = EMBED_SIZEOF(line), .each = dap_complaint_each, .context = dap);
    (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &dap->wake);
}

static void dap_readers_start(const DebugDapCtx *args)
{
    Thread *const threads[2] = {&args->dap->reader_thread, &args->dap->complaint_thread};
    void (*const runs[2])(void *context) = {dap_read, dap_complaints_read};
    for (unsigned int at = 0u; at < (args->complaints ? 2u : 1u); at += 1u)
    {
        (void)EMBED_ATOMIC_ADD_32(&args->dap->read_state, 1u);
        *threads[at] = (Thread){runs[at], args->dap};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = threads[at]))
        {
            runs[at](args->dap);
        }
    }
}

// One look at the waiter of a request as a job of the store of the adapter: the adapter, the waiter, and its sequence
// number. Then whether its answer or its error came, its error, and the message of its answer, as the job ends
typedef struct
{
    Dap *dap;
    DapWaiter *waiter;
    unsigned long long seq;
    int came;
    char error[1024];
    LspAnswer answer;
} DapJobWaiter;

// the job that takes the next sequence number and a free waiter, and gives the waiter to the reader as asked
static void dap_claim_job(void *context)
{
    // Explicit cast reads the context as the claim that the job does
    DapJobWaiter *const claim = (DapJobWaiter *)context;
    claim->seq = claim->dap->next;
    claim->dap->next += 1ULL;
    claim->waiter = EMBED_NULL;
    for (unsigned int at = 0u; (at < DAP_WAITERS) && (claim->waiter == EMBED_NULL); at += 1u)
    {
        claim->waiter = (claim->dap->waiters[at].state == DAP_WAIT_NONE) ? &claim->dap->waiters[at] : EMBED_NULL;
    }
    if (claim->waiter != EMBED_NULL)
    {
        claim->waiter->seq = claim->seq;
        claim->waiter->error[0] = '\0';
        claim->waiter->answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
        claim->waiter->state = DAP_WAIT_ASKED;
    }
}

// the job that finds the waiter of the sequence number, and reads whether its answer or its error came
static void dap_came_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    DapJobWaiter *const look = (DapJobWaiter *)context;
    look->waiter = EMBED_NULL;
    for (unsigned int at = 0u; (at < DAP_WAITERS) && (look->waiter == EMBED_NULL); at += 1u)
    {
        const DapWaiter *const waiter = &look->dap->waiters[at];
        look->waiter =
            ((waiter->state != DAP_WAIT_NONE) && (waiter->seq == look->seq)) ? &look->dap->waiters[at] : EMBED_NULL;
    }
    look->came = (look->waiter != EMBED_NULL) && (look->waiter->state == DAP_WAIT_CAME);
}

// the job that reads out the waiter and gives it back free. An answer that comes after it finds no request that waits
static void dap_taken_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    DapJobWaiter *const look = (DapJobWaiter *)context;
    look->came = 0;
    if ((look->waiter == EMBED_NULL) || (look->waiter->state == DAP_WAIT_NONE) || (look->waiter->seq != look->seq))
    {
        return;
    }
    look->came = (look->waiter->state == DAP_WAIT_CAME);
    memor.cpy(&(MemoriaCfg){.dst = look->error, .src = look->waiter->error, .bytes = EMBED_SIZEOF(look->error)});
    look->answer = look->waiter->answer;
    look->waiter->answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
    look->waiter->state = DAP_WAIT_NONE;
}

int dap_on_send(const DapErrMsgCommandCfg *args)
{
    unsigned long long *seq = args->seq_pointer;
    // a request with no arguments sends an empty object, which every adapter takes
    const int none = (args->length == 0ULL) ||
                     ((args->length == 4ULL) &&
                      (memor.cmp(&(MemoriaCfg){.src = args->arguments, .other = "null", .bytes = 4u}) == 0));
    DapJobWaiter claim = {args->dap, EMBED_NULL, 0ULL, 0, "", {EMBED_NULL, EMBED_NULL, 0ULL}};
    job_ring_run(&args->dap->store, dap_claim_job, &claim);
    *seq = claim.seq;
    if (claim.waiter == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap.no-more-requests-wait"));
        return 0;
    }
    char number[24];
    VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&number_line, *seq, 1u);
    const LspPart parts[7] = {
        LSP_RAW("{\"seq\":"),
        {number, number_line.at, 0},
        LSP_RAW(",\"type\":\"request\",\"command\":\""),
        {args->command, cellul.len(&(CatenaFinitaCfg){.src = args->command, .cap = POOL_BYTES}), 1},
        LSP_RAW("\",\"arguments\":"),
        {none ? "{}" : args->arguments, none ? 2ULL : args->length, 0},
        LSP_RAW("}")};
    if (!EMBED_CALL(lsp_writer_lock.send_parts, LspWriterLockCfg, .writer = &args->dap->input, .parts = parts,
                    .count = 7u, .err_msg = args->err_msg))
    {
        job_ring_run(&args->dap->store, dap_taken_job, &claim);
        return 0;
    }
    return 1;
}

int dap_wait(const DapErrMsgCommandSeqCfg *args)
{
    LspAnswer *answer = args->answer;
    *answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
    const unsigned long long until = clock_milliseconds() + args->wait;
    DapJobWaiter look = {args->dap, EMBED_NULL, args->seq, 0, "", {EMBED_NULL, EMBED_NULL, 0ULL}};
    // the call reads the wake before the test. Thus an answer that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &args->dap->wake);
        const unsigned long long now = clock_milliseconds();
        job_ring_run(&args->dap->store, dap_came_job, &look);
        if ((look.waiter == EMBED_NULL) || look.came || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &args->dap->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    job_ring_run(&args->dap->store, dap_taken_job, &look);
    const int answered = look.came;
    const int failed = answered && (look.error[0] != '\0');
    if (failed)
    {
        mmgr_line_put(args->err_msg, look.error);
    }
    else if (answered)
    {
        *answer = look.answer;
    }
    if (!answered)
    {
        command_line_message_put(
            &(MessageCfg){.id = "dap.did-not-answer-s",
                          .out = args->err_msg,
                          .names = (const char *const[]){"command"},
                          .values = (const char *const[]){args->command},
                          .count = 1u,
                          .number_names = (const char *const[]){"ull"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(args->wait / 1000ULL)},
                          .number_count = 1u});
    }
    return answered && !failed;
}

int dap_request(const DapErrMsgCfg *args)
{
    LspAnswer *answer = args->answer;
    *answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
    unsigned long long seq = 0ULL;
    return EMBED_CALL(dap_err_msg_command.send, DapErrMsgCommandCfg, .dap = args->dap, .command = args->command,
                      .arguments = args->arguments, .length = args->length, .seq_pointer = &seq,
                      .err_msg = args->err_msg) &&
           EMBED_CALL(dap_err_msg_command_seq.wait, DapErrMsgCommandSeqCfg, .dap = args->dap, .command = args->command,
                      .seq = seq, .wait = args->wait, .answer = answer, .err_msg = args->err_msg);
}

// One call of dap_complaint_read_job: the arguments, which the job reads
typedef struct
{
    const DapCfg *args;
} DapComplaintRead;

// the job that puts the last line that the adapter wrote to its errors into the caller's line
static void dap_complaint_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const DapComplaintRead *const call = (const DapComplaintRead *)context;
    const DapCfg *const args = call->args;
    unsigned long long end = args->dap->complaint_size;
    // Explicit cast reads the character as the byte that the search takes
    while ((end > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v",
                                          .cap = POOL_BYTES,
                                          .byte = (embed_u8)args->dap->complaint[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    unsigned long long start = end;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->dap->complaint, .at = start,
                       .set = "\n");
    mmgr_line_put_n(args->out, args->dap->complaint + start, end - start);
}

void dap_complaint(const DapCfg *args)
{
    // the job reads the arguments through a record of the call, and so the arguments stay read only
    DapComplaintRead call = {args};
    job_ring_run(&args->dap->store, dap_complaint_read_job, &call);
}

static void dap_end(const DebugDapCtx *args)
{
    if (args->dap->socket.handle != 0ULL)
    {
        EMBED_CALL(sock_internal.socket_end, SockCtx, .sock = &args->dap->socket);
    }
    if ((args->dap->type == DAP_PROGRAM) && !args->dap->ended && (args->dap->spawned.process != 0ULL))
    {
        EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &args->dap->spawned);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &args->dap->spawned);
        args->dap->ended = 1;
    }
    if (args->dap->type == DAP_WITHIN)
    {
        dap_internal.within_let_go(args);
    }
}

void dap_stop(const DapCfg *args)
{
    LspAnswer answer;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const arguments =
        args->dap->ends_program ? "{\"terminateDebuggee\":true}" : "{\"terminateDebuggee\":false}";
    (void)EMBED_CALL(dap_err_msg.request, DapErrMsgCfg, .dap = args->dap, .command = "disconnect",
                     .arguments = arguments,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = arguments, .cap = POOL_BYTES}), .wait = 3000ULL,
                     .answer = &answer, .err_msg = &err_buf);
    g_platform_guard->buf_release(answer.message, g_debug_owner);
    // the adapter that runs as a program gets 100 ms to end on its own, and the system's wait ends at its end
    if ((args->dap->type == DAP_PROGRAM) && !args->dap->ended && (args->dap->spawned.process != 0ULL))
    {
        (void)platform_program_ended_within(&args->dap->spawned, 100000ULL);
    }
    EMBED_CALL(dap_internal.end, DebugDapCtx, .dap = args->dap);
}

void dap_ref(const DapCfg *args)
{
    args->dap->refs += 1u;
}

void dap_unref(const DapCfg *args)
{
    args->dap->refs -= 1u;
    const int last = (args->dap->refs == 0u);
    if (!last)
    {
        return;
    }
    EMBED_CALL(dap_internal.end, DebugDapCtx, .dap = args->dap);
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    // the call reads the wake before the test. Thus a reader that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &args->dap->wake);
        const unsigned long long now = clock_milliseconds();
        if ((EMBED_ATOMIC_LOAD(&args->dap->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &args->dap->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int read = (EMBED_ATOMIC_LOAD(&args->dap->read_state) == 0u);
    if (!read)
    {
        return;
    }
    // the answers no request took, with no reader left to hand another
    for (unsigned int at = 0u; at < DAP_WAITERS; at += 1u)
    {
        g_platform_guard->buf_release(args->dap->waiters[at].answer.message, g_debug_owner);
        args->dap->waiters[at].answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
    }
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &args->dap->socket);
    if (args->dap->type == DAP_PROGRAM)
    {
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->dap->spawned);
    }
    args->dap->reserved = 0;
}

// A debug adapter begun. It is a program started for the session, or one that listens at an address,
// connected to. The file dap.c begins one that runs in impero

// how long an adapter that listens at an address has to take the connection, in milliseconds
#define CLI_DAP_CONNECTING 5000u

// `size` bytes written whole to the adapter program's input, or to the adapter's connection
static int start_pipe(const SinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    return EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = ((Dap *)args->sink)->spawned.in,
                      .bytes = bytes, .size = size);
}

static int start_send(const SinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    return EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &((Dap *)args->sink)->socket,
                      .bytes = bytes, .size = size);
}

// a piece of what the adapter program writes, or of what comes over the adapter's connection, read
static unsigned long long start_piped_read(const SourcePieceCapacityCfg *args)
{
    char *piece = args->piece;
    unsigned long long capacity = args->capacity;
    return EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                      .pipe_handle = ((Dap *)args->source)->spawned.out, .piece = piece, .capacity = capacity);
}

static unsigned long long start_receive(const SourcePieceCapacityCfg *args)
{
    unsigned long long capacity = args->capacity;
    const long long count =
        EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &((Dap *)args->source)->socket,
                   .bytes_out = args->piece, .capacity = capacity);
    return (count > 0LL) ? (unsigned long long)count : 0ULL;
}

typedef struct
{
    Dap *dap;
    unsigned long long (*read)(const SourcePieceCapacityCfg *args);
} DapStartCtx;
// an adapter's reader made to read from `read`
EMBED_INLINE void start_reader(const DapStartCtx *args)
{
    unsigned long long (*read)(const SourcePieceCapacityCfg *) = args->read;
    args->dap->reader.read = read;
    args->dap->reader.source = args->dap;
    args->dap->reader.start = 0ULL;
    args->dap->reader.end = 0ULL;
}

Dap *dap_start(const DapProgramCfg *args)
{
    unsigned int count = args->count;
    int ends_program = args->ends_program;
    DapEventFn emit = args->emit;
    void *context = args->context;
    Dap *const dap = dap_position_alloc();
    if (dap == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap-start.no-more-debug-adapters"));
        return EMBED_NULL;
    }
    dap->type = DAP_PROGRAM;
    dap->ends_program = ends_program;
    dap->emit = emit;
    dap->context = context;
    dap->words.count = 0u;
    dap->words.used = 0u;
    dap->words.full = 0;
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &dap->words,
               .word_text = args->program);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &dap->words,
                   .word_text = args->request[at]);
    }
    memor.cpy(&(MemoriaCfg){.dst = dap->path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    const PlatformSetting settings[1] = {{"PATH", dap->path}};
    if (!EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &dap->spawned,
                    .words = dap->words.word_text, .folder = args->folder, .settings = settings, .count = 1u,
                    .detached = 1, .err_msg = args->err_msg))
    {
        dap->reserved = 0;
        return EMBED_NULL;
    }
    // the ring that each message to the adapter goes out whole on, begun empty
    dap->writes = (JobRing)JOB_RING_INIT(dap->writes);
    dap->input = (LspWriter){start_pipe, dap, &dap->writes};
    EMBED_CALL(start_reader, DapStartCtx, .dap = dap, .read = start_piped_read);
    EMBED_CALL(dap_internal.readers_start, DebugDapCtx, .dap = dap, .complaints = 1);
    return dap;
}

Dap *dap_connect(const DapEndsProgramCfg *args)
{
    int ends_program = args->ends_program;
    DapEventFn emit = args->emit;
    void *context = args->context;
    char address[PATH_MAX_LEN];
    VerbaLinea address_line = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&address_line, args->host);
    mmgr_line_ch(&address_line, ':');
    mmgr_line_decimal(&address_line, args->port, 1u);
    mmgr_line_finish(&address_line);
    if (!EMBED_CALL(net_address.reach, NetAddressCfg, .address = address,
                    .purpose = command_line_message("dap-start.debug-adapter"), .err_msg = args->err_msg))
    {
        return EMBED_NULL;
    }
    Dap *const dap = dap_position_alloc();
    if (dap == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap-start.no-more-debug-adapters"));
        return EMBED_NULL;
    }
    if (!EMBED_CALL(err_msg_internal.socket_connected_within, ErrMsgCtx, .sock_out = &dap->socket, .host = args->host,
                    .port = args->port, .milliseconds = CLI_DAP_CONNECTING, .err_msg = args->err_msg))
    {
        dap->reserved = 0;
        return EMBED_NULL;
    }
    dap->type = DAP_SOCKET;
    dap->ends_program = ends_program;
    dap->emit = emit;
    dap->context = context;
    // the ring that each message to the adapter goes out whole on, begun empty
    dap->writes = (JobRing)JOB_RING_INIT(dap->writes);
    dap->input = (LspWriter){start_send, dap, &dap->writes};
    EMBED_CALL(start_reader, DapStartCtx, .dap = dap, .read = start_receive);
    EMBED_CALL(dap_internal.readers_start, DebugDapCtx, .dap = dap, .complaints = 0);
    return dap;
}

// A request's answer, looked at with no wait on it. Also a request whose answer no one waits for, let go
// of. Its place among the requests that wait goes free, and the call passes over its answer when it comes

static int cli_dap_answer_run(const DapErrMsgCommandSeqCfg *args)
{
    int answered = -1;
    for (unsigned int at = 0u; at < DAP_WAITERS; at += 1u)
    {
        const DapWaiter *const waiter = &args->dap->waiters[at];
        if ((waiter->state == DAP_WAIT_CAME) && (waiter->seq == args->seq))
        {
            answered = (waiter->error[0] == '\0') ? 1 : 0;
            mmgr_line_put(args->err_msg, waiter->error);
        }
    }
    return answered;
}

// One call of debug_dap_answer as a job of the store of the adapter: its arguments, and its result as the job ends
typedef struct
{
    const DapErrMsgCommandSeqCfg *args;
    int result;
} CliDapJobAnswer;

// the job of debug_dap_answer, run by the thread that holds the claim of the store of the adapter
static void cli_dap_answer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliDapJobAnswer *const call = (CliDapJobAnswer *)context;
    call->result = cli_dap_answer_run(call->args);
}

int debug_dap_answer(const DapErrMsgCommandSeqCfg *args)
{
    CliDapJobAnswer call = {args, -1};
    job_ring_run(&args->dap->store, cli_dap_answer_job, &call);
    return call.result;
}

// One call of cli_dap_forgotten_job: the arguments, which the job reads
typedef struct
{
    const DapErrMsgCommandSeqCfg *args;
} DapForgotten;

// the job of dap_forgotten, run by the thread that holds the claim of the store of the adapter
static void cli_dap_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const DapForgotten *const call = (const DapForgotten *)context;
    const DapErrMsgCommandSeqCfg *const args = call->args;
    for (unsigned int at = 0u; at < DAP_WAITERS; at += 1u)
    {
        if ((args->dap->waiters[at].state != DAP_WAIT_NONE) && (args->dap->waiters[at].seq == args->seq))
        {
            args->dap->waiters[at].state = DAP_WAIT_NONE;
            g_platform_guard->buf_release(args->dap->waiters[at].answer.message, g_debug_owner);
            args->dap->waiters[at].answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
        }
    }
}

void dap_forgotten(const DapErrMsgCommandSeqCfg *args)
{
    // the job reads the arguments through a record of the call, and so the arguments stay read only
    DapForgotten call = {args};
    job_ring_run(&args->dap->store, cli_dap_forgotten_job, &call);
}

// A debug adapter that runs in impero on a thread of its own. The client connects to it through two
// queues, framed as a program's input and output are.
//
// Each queue is a ticket ring of embedded_types'. A message waits in a movable cell of its size, with its token pushed
// under a ticket of its own. The queue's one reader pops the tokens in ticket order. A request that the client writes
// goes into its cell as its head gives its length. A message that the adapter sends gets the frame that the client
// reads.

// a message's place in its movable cell: its size in the first word, its bytes after it
#define CLI_DAP_BYTES_AT EMBED_SIZEOF(unsigned long long)

// The messages that wait one way: the ring, its turnstiles, and its places, a run of the adapter's part of the rings
// block. Also the next ticket that a writer takes, and the next ticket that the reader pops, which only the reader
// touches. Last, whether no more come
typedef struct
{
    EmbedTurnstiles turnstiles;
    EmbedTicketRing ring;
    embed_atomic_u32 ticket;
    embed_u32 taken;
    embed_atomic_u32 closed;
} CliDapQueue;

// The adapter in orior, one at a time: the adapter, the requests it gets, and the messages it sends the client, woken
// by their wake.
//
// Then what the client wrote that lacks its whole frame yet: the head as it comes, and the request that its length goes
// to. Also its size, and as much of it as came. Then what the client reads: the head that frames a message, the
// message's token and size, and how much of the two the client read. Last, the function that serves a request, its
// context, its thread, and whether it serves
static Dap *s_within;
static CliDapQueue s_incoming;
static CliDapQueue s_outgoing;
static Wake s_queue_wake = WAKE_INIT;
static char s_head[1024];
static unsigned long long s_head_size;
static const CarcerMovableEntry *s_coming;
static unsigned long long s_coming_size;
static unsigned long long s_coming_got;
static char s_pending_head[64];
static unsigned long long s_pending_head_size;
static const CarcerMovableEntry *s_pending;
static unsigned long long s_pending_size;
static unsigned long long s_pending_at;
static DapServe s_serve;
static void *s_serve_context;
static Thread s_serve_thread;
static embed_atomic_u32 s_serving;

typedef struct
{
    unsigned long long size;
    CliDapQueue *queue;
    const CarcerMovableEntry *message;
    const char *bytes;
    unsigned long long head;
    unsigned long long *length;
} DapWithinCtx;
// a message of `size` bytes in a movable cell of its size, with the size written before the bytes to come. Its token,
// or EMBED_NULL where the cells cannot meet it
EMBED_INLINE const CarcerMovableEntry *within_message_alloc(const DapWithinCtx *args)
{
    const CarcerMovableEntry *const message =
        g_platform_guard->movable_buf_alloc(CLI_DAP_BYTES_AT + args->size, g_debug_owner);
    if (message != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = message, .offset = 0ULL, .src = &args->size, .bytes = EMBED_SIZEOF(args->size)});
    }
    return message;
}

// a message's token pushed on a queue under a ticket of its own. This thread sleeps while each place of the ring is in
// flight. 1, or 0 where no more come, with the message given back
EMBED_INLINE int within_queue(const DapWithinCtx *args)
{
    CliDapQueue *const queue = args->queue;
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&queue->ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's token as the pass's entry, and as the word in its place of the ring
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)args->message;
    embed_word seen = 0u;
    for (;;)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_wake);
        if (EMBED_ATOMIC_LOAD(&queue->closed) != 0u)
        {
            (void)g_platform_guard->movable_buf_release(args->message, g_debug_owner);
            return 0;
        }
        // The place of a ticket takes the grant of its holder alone, and the room test found it free. The grant there
        // never fails (ticket_order_room), and the coverage report drops its test
        if (ticket_order_room(&queue->ring, ticket) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &queue->turnstiles, address,
                       &queue->ring, stamp, &seen))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_queue_wake, .seen = room);
    }
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &queue->turnstiles, address, &queue->ring,
                     stamp, (void *)(embed_word)args->message, &seen);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
    return 1;
}

// `size` bytes of a message put on a queue in a cell of their size: 1, or 0 where no more come or the cells cannot meet
// it
EMBED_INLINE int within_push(const DapWithinCtx *args)
{
    const CarcerMovableEntry *const message = within_message_alloc(args);
    if (message == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = message, .offset = CLI_DAP_BYTES_AT, .src = args->bytes, .bytes = (embed_word)args->size});
    return EMBED_CALL(within_queue, DapWithinCtx, .queue = args->queue, .message = message);
}

// the next message's token of a queue, with its place released for the writers. The call waits while the queue is
// empty. The token, for the caller to give back, or EMBED_NULL where no more come. The queue's one reader calls it
EMBED_INLINE const CarcerMovableEntry *within_pop(const DapWithinCtx *args)
{
    CliDapQueue *const queue = args->queue;
    embed_word stamp = 0u;
    for (;;)
    {
        const unsigned int came = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_wake);
        if (ticket_order_pushed(&queue->ring, queue->taken, &stamp))
        {
            break;
        }
        if (EMBED_ATOMIC_LOAD(&queue->closed) != 0u)
        {
            return EMBED_NULL;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_queue_wake, .seen = came);
    }
    void *popped = EMBED_NULL;
    embed_word seen = 0u;
    // Explicit cast carries the queue's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)queue;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &queue->turnstiles, address, &queue->ring,
                     stamp, &popped, &seen);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &queue->turnstiles, &queue->ring,
                     stamp, &seen);
    queue->taken += 1u;
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
    return popped;
}

// a queue notified no more comes
EMBED_INLINE void within_close(const DapWithinCtx *args)
{
    EMBED_ATOMIC_STORE(&args->queue->closed, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
}

// every message pushed on a queue and not popped given back, and the queue positioned again, open
EMBED_INLINE void within_clear(const DapWithinCtx *args)
{
    CliDapQueue *const queue = args->queue;
    for (unsigned int at = 0u; (queue->ring.slots != EMBED_NULL) && (at < DAP_RING_SLOTS); at += 1u)
    {
        const embed_u64 stamp =
            EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &queue->ring.slots[at].stamp);
        if (((stamp & EMBED_TICKET_PUSHED_BIT) != 0u) && ((stamp & EMBED_TICKET_POPPED_BIT) == 0u))
        {
            (void)g_platform_guard->movable_buf_release(queue->ring.slots[at].job, g_debug_owner);
        }
    }
    memor.set(&(MemoriaCfg){.dst = &queue->turnstiles, .val = 0, .bytes = EMBED_SIZEOF(queue->turnstiles)});
    // the places of the queue from the client first in the adapter's part of the rings block, then those of the queue
    // to the client
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)(EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_DAP) +
                                        ((queue == &s_incoming) ? 0ULL
                                                                : ((unsigned long long)DAP_RING_SLOTS *
                                                                   EMBED_SIZEOF(EmbedTicketRingSlot))));
    memor.set(&(MemoriaCfg){
        .dst = slots, .val = 0, .bytes = (unsigned long long)DAP_RING_SLOTS * EMBED_SIZEOF(EmbedTicketRingSlot)});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &queue->ring, slots, DAP_RING_SHIFT);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &queue->ticket, .value = 0u);
    queue->taken = 0u;
    EMBED_ATOMIC_STORE(&queue->closed, 0u);
}

int dap_send(const DapMessageCfg *args)
{
    return EMBED_CALL(within_push, DapWithinCtx, .queue = &s_outgoing, .bytes = args->message, .size = args->size);
}

int dap_itself(const DapMessageCfg *args)
{
    return EMBED_CALL(within_push, DapWithinCtx, .queue = &s_incoming, .bytes = args->message, .size = args->size);
}

// the Content-Length the head of `head` bytes of s_head gives into `length`: 1, or 0 where it gives none
EMBED_INLINE int within_length(const DapWithinCtx *args)
{
    unsigned long long *length = args->length;
    static const char s_length[] = "Content-Length:";
    int has_length = 0;
    for (unsigned long long line = 0ULL; !has_length && (line < args->head);)
    {
        const unsigned long long end =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = s_head, .at = line, .size = args->head).stop;
        if ((end - line >= EMBED_SIZEOF(s_length) - 1ULL) &&
            (memor.cmp(
                 &(MemoriaCfg){.src = s_head + line, .other = s_length, .bytes = EMBED_SIZEOF(s_length) - 1ULL}) == 0))
        {
            unsigned long long at = line + EMBED_SIZEOF(s_length) - 1ULL;
            unsigned long long stop = end;
            // Explicit cast reads the character as the byte that the search takes
            while ((at < stop) && (cellul.chr(&(CatenaFinitaCfg){
                                       .src = " \t", .cap = POOL_BYTES, .byte = (embed_u8)s_head[at]}) != EMBED_NULL))
            {
                at += 1ULL;
            }
            // Explicit cast reads the character as the byte that the search takes
            while ((stop > at) &&
                   (cellul.chr(&(CatenaFinitaCfg){
                        .src = " \t\r", .cap = POOL_BYTES, .byte = (embed_u8)s_head[stop - 1ULL]}) != EMBED_NULL))
            {
                stop -= 1ULL;
            }
            has_length = (stop > at);
            *length = 0ULL;
            unsigned long long digit = at;
            while (has_length && (digit < stop))
            {
                // Explicit cast reads the byte as its code point
                has_length = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)s_head[digit]});
                *length = (*length * 10ULL) + (unsigned long long)(s_head[digit] - '0');
                digit += 1ULL;
            }
        }
        line = end + 1ULL;
    }
    return has_length;
}

// the whole request, passed to the adapter as a request. The call reads its bytes into a cell of this call for the JSON
// check. 1, or 0 where it is no JSON or no more come
static int within_request_complete(void)
{
    char tiny[1];
    VerbaLinea checked = {tiny, EMBED_SIZEOF(tiny), 0ULL};
    const CarcerMovableEntry *const request = s_coming;
    const unsigned long long size = s_coming_size;
    s_coming = EMBED_NULL;
    char *const bytes = g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_debug_owner);
    if (bytes != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = request, .offset = CLI_DAP_BYTES_AT, .dst = bytes, .bytes = (embed_word)size});
    }
    const int json = (bytes != EMBED_NULL) && EMBED_CALL(json_tree_text.json_compact, JsonTreeTextCfg, .text = bytes,
                                                         .size = size, .out = &checked);
    g_platform_guard->buf_release(bytes, g_debug_owner);
    if (!json)
    {
        (void)g_platform_guard->movable_buf_release(request, g_debug_owner);
        return 0;
    }
    return EMBED_CALL(within_queue, DapWithinCtx, .queue = &s_incoming, .message = request);
}

// bytes that the client writes to its adapter in orior. The call reads the head of each message to the empty line that
// ends it. It takes the request's cell for the length that the head gives, and writes the bytes as they come. It passes
// the request to the adapter whole
static int within_frame(const SinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    const char *at = (const char *)bytes;
    unsigned long long left = size;
    while (left > 0ULL)
    {
        if (s_coming == EMBED_NULL)
        {
            if (s_head_size == EMBED_SIZEOF(s_head))
            {
                return 0;
            }
            s_head[s_head_size] = *at;
            s_head_size += 1ULL;
            at += 1;
            left -= 1ULL;
            unsigned long long length = 0ULL;
            if ((s_head_size < 4ULL) ||
                (memor.cmp(&(MemoriaCfg){.src = s_head + s_head_size - 4ULL, .other = "\r\n\r\n", .bytes = 4u}) != 0))
            {
                continue;
            }
            if (!EMBED_CALL(within_length, DapWithinCtx, .head = s_head_size - 4ULL, .length = &length))
            {
                return 0;
            }
            s_head_size = 0ULL;
            s_coming = EMBED_CALL(within_message_alloc, DapWithinCtx, .size = length);
            s_coming_size = length;
            s_coming_got = 0ULL;
            if (s_coming == EMBED_NULL)
            {
                return 0;
            }
        }
        else
        {
            const unsigned long long required = s_coming_size - s_coming_got;
            const unsigned long long reserved = (left < required) ? left : required;
            // a piece of a message, which an embed_word counts
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = s_coming, .offset = CLI_DAP_BYTES_AT + s_coming_got, .src = at, .bytes = (embed_word)reserved});
            s_coming_got += reserved;
            at += reserved;
            left -= reserved;
        }
        // Both arms above leave a cell in s_coming, as the head's arm returns where none came. Its test of EMBED_NULL
        // never fails, and the coverage report drops it
        if ((s_coming != EMBED_NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            (s_coming_got == s_coming_size) && !within_request_complete())
        {
            return 0;
        }
    }
    return 1;
}

// what the client reads of its adapter in orior. Each message that the adapter sends gets the frame of one from a
// program, with the head before its bytes. The call reads the bytes out of the message's cell where they lie
static unsigned long long within_unframed(const SourcePieceCapacityCfg *args)
{
    if ((s_pending == EMBED_NULL) || (s_pending_at >= s_pending_head_size + s_pending_size))
    {
        if (s_pending != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(s_pending, g_debug_owner);
        }
        s_pending = EMBED_CALL(within_pop, DapWithinCtx, .queue = &s_outgoing);
        if (s_pending == EMBED_NULL)
        {
            return 0ULL;
        }
        s_pending_size = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pending, .offset = 0ULL, .dst = &s_pending_size, .bytes = EMBED_SIZEOF(s_pending_size)});
        VerbaLinea line = {s_pending_head, EMBED_SIZEOF(s_pending_head), 0ULL};
        mmgr_line_put(&line, "Content-Length: ");
        mmgr_line_decimal(&line, s_pending_size, 1u);
        mmgr_line_put(&line, "\r\n\r\n");
        s_pending_head_size = line.at;
        s_pending_at = 0ULL;
    }
    const int in_head = (s_pending_at < s_pending_head_size);
    const unsigned long long left =
        in_head ? (s_pending_head_size - s_pending_at) : (s_pending_head_size + s_pending_size - s_pending_at);
    const unsigned long long count = (args->capacity < left) ? args->capacity : left;
    if (in_head)
    {
        // a piece of the head, which an embed_word counts
        memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_pending_head + s_pending_at, .bytes = (embed_word)count});
    }
    else
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_pending,
                                .offset = CLI_DAP_BYTES_AT + (s_pending_at - s_pending_head_size),
                                .dst = args->piece,
                                .bytes = (embed_word)count});
    }
    s_pending_at += count;
    return count;
}

// each request passed to the adapter in impero, read into a cell of this call. This goes on until the adapter reports
// that it goes no further, or until no more come. Then the call tells the client that no more comes from it
static void within_serve(void *context)
{
    Dap *const dap = (Dap *)context;
    const CarcerMovableEntry *request = EMBED_NULL;
    // No caller waits for the serve, and a request works in cells of the pool. Thus each request holds a pass of the
    // pool, and the serve holds none while it waits on the queue. Where the pool refuses the pass, the process ends,
    // and the serve ends with its static end alone
    PlatformPoolPass pass;
    int goes_on = 1;
    request = EMBED_CALL(within_pop, DapWithinCtx, .queue = &s_incoming);
    while (goes_on && (request != EMBED_NULL))
    {
        goes_on = platform_pool_pass_entered(&pass);
        if (!goes_on)
        {
            continue;
        }
        unsigned long long size = 0ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = request, .offset = 0ULL, .dst = &size, .bytes = EMBED_SIZEOF(size)});
        char *const bytes = g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_debug_owner);
        goes_on = bytes != EMBED_NULL;
        if (bytes != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = request, .offset = CLI_DAP_BYTES_AT, .dst = bytes, .bytes = (embed_word)size});
            goes_on = EMBED_CALL(s_serve, DapServeCfg, .context = s_serve_context, .dap = dap, .request = bytes,
                                 .size = size);
        }
        g_platform_guard->buf_release(bytes, g_debug_owner);
        (void)g_platform_guard->movable_buf_release(request, g_debug_owner);
        platform_pool_pass_left(&pass);
        // the next request waits only where the serve goes on
        request = goes_on ? EMBED_CALL(within_pop, DapWithinCtx, .queue = &s_incoming) : EMBED_NULL;
    }
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_incoming);
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_outgoing);
    EMBED_ATOMIC_STORE(&s_serving, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_wake);
}

static void dap_within_let_go(const DebugDapCtx *args)
{
    (void)args;
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_incoming);
    EMBED_CALL(within_close, DapWithinCtx, .queue = &s_outgoing);
}

Dap *dap_within(const DapEmitCfg *args)
{
    DapEventFn emit = args->emit;
    void *context = args->context;
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_wake);
    while (EMBED_ATOMIC_LOAD(&s_serving) != 0u)
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_queue_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_wake);
    }
    Dap *const dap = dap_position_alloc();
    if (dap == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap-start.no-more-debug-adapters"));
        return EMBED_NULL;
    }
    s_within = dap;
    // what the adapter before this one left given back, the rings positioned
    EMBED_CALL(within_clear, DapWithinCtx, .queue = &s_incoming);
    EMBED_CALL(within_clear, DapWithinCtx, .queue = &s_outgoing);
    s_head_size = 0ULL;
    if (s_coming != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_coming, g_debug_owner);
    }
    s_coming = EMBED_NULL;
    s_coming_size = 0ULL;
    if (s_pending != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pending, g_debug_owner);
    }
    s_pending = EMBED_NULL;
    s_pending_size = 0ULL;
    s_pending_head_size = 0ULL;
    s_pending_at = 0ULL;
    s_serve = args->serve;
    s_serve_context = args->serve_context;
    dap->type = DAP_WITHIN;
    dap->ends_program = 1;
    dap->emit = emit;
    dap->context = context;
    // the ring that each message to the adapter goes out whole on, begun empty
    dap->writes = (JobRing)JOB_RING_INIT(dap->writes);
    dap->input = (LspWriter){within_frame, EMBED_NULL, &dap->writes};
    dap->reader.read = within_unframed;
    dap->reader.source = dap;
    dap->reader.start = 0ULL;
    dap->reader.end = 0ULL;
    EMBED_ATOMIC_STORE(&s_serving, 1u);
    s_serve_thread = (Thread){within_serve, dap};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_serve_thread))
    {
        EMBED_ATOMIC_STORE(&s_serving, 0u);
        dap->reserved = 0;
        mmgr_line_put(args->err_msg, command_line_message("dap-within.adapter-s-thread-did"));
        return EMBED_NULL;
    }
    EMBED_CALL(dap_internal.readers_start, DebugDapCtx, .dap = dap, .complaints = 0);
    return dap;
}
