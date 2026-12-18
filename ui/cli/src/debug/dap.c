// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap.c: a debug adapter connected to. The call reads what it writes on a thread of its own, and passes each response
// to the request that waits on it. It receives each event, and refuses each request of the adapter's own. Also requests
// sent and waited on, and the adapter ended
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "../../../../includes/debug/dap_internal.h"
#include "embed_types.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

CliDap g_cli_daps[CLI_DAPS_MAX];

// the sequence number that the call refuses the adapter's own requests from, past any that the client sends
#define CLI_DAP_REFUSED 1000000ULL

// The hook that the close of the pool runs before it drains the passes. Each adapter that still runs ends: its socket
// ends, and its program's whole group ends. The reader of an adapter holds a pass of the pool across its reads
// (dap_read), and the end of the adapter's output ends them. Thus the drain waits for the end and not for a message
// that never comes. The hook waits on no process
static void dap_places_closed(void)
{
    for (unsigned int at = 0u; at < CLI_DAPS_MAX; at += 1u)
    {
        const CliDap *const dap = &g_cli_daps[at];
        if (!dap->reserved)
        {
            continue;
        }
        if (dap->socket.handle != 0ULL)
        {
            EMBED_CALL(cli_sock_internal.socket_end, CliSockCtx, .sock = &dap->socket);
        }
        if ((dap->type == CLI_DAP_PROGRAM) && !dap->ended && (dap->spawned.process != 0ULL))
        {
            EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &dap->spawned);
        }
    }
}

CliDap *cli_dap_position_alloc(void)
{
    // the hook that ends each adapter as the pool closes, added once
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(dap_places_closed);
    }
    CliDap *dap = NULL;
    unsigned int at = 0u;
    while ((at < CLI_DAPS_MAX) && (dap == NULL))
    {
        if (!g_cli_daps[at].reserved)
        {
            dap = &g_cli_daps[at];
            dap->reserved = 1;
            dap->refs = 1u;
        }
        at += 1u;
    }
    if (dap != NULL)
    {
        dap->ended = 0;
        memor.set(&(MemoriaCfg){.dst = &dap->spawned, .val = 0, .bytes = sizeof(dap->spawned)});
        dap->socket.handle = 0ULL;
        dap->wake = (CliWake)CLI_WAKE_INIT;
        dap->next = 1ULL;
        memor.set(&(MemoriaCfg){.dst = dap->waiters, .val = 0, .bytes = sizeof(dap->waiters)});
        dap->complaint_size = 0ULL;
        EMBED_ATOMIC_STORE(&dap->read_state, 0u);
        // the ring of the store that the readers and the callers share, begun empty
        dap->store = (CliJobRing)CLI_JOB_RING_INIT(dap->store);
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
    CliDap *dap;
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
    return EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->object, .size_value = length, .name = name,
                      .start = &at, .length_pointer = &size) &&
           EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = args->object + at, .length = size,
                      .out_capacity = out, .capacity = capacity);
}

// a response passed to the request of `seq` that waits on it: `message` with its body in it, or its error. 1 where the
// message went to the request, which gives it back
static int dap_answer_run(const DapCtx *args)
{
    int transferred = 0;
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        CliDapWaiter *const waiter = &args->dap->waiters[at];
        if ((waiter->state == CLI_DAP_WAIT_ASKED) && (waiter->seq == args->seq))
        {
            if (args->error != NULL)
            {
                // the error is for display alone, and an error past its room shows cut to it
                (void)cellul.copy(
                    &(CatenaFinitaCfg){.dst = waiter->error, .src = args->error, .cap = sizeof(waiter->error)});
            }
            else
            {
                waiter->answer = (CliLspAnswer){args->message, args->body, args->length};
                transferred = 1;
            }
            waiter->state = CLI_DAP_WAIT_CAME;
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &args->dap->wake);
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
    cli_job_ring_run(&args->dap->store, dap_answer_job, &call);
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
    int whole = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message, .size_value = size,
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
    const int has_body = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message, .size_value = size,
                                    .name = "body", .start = &body, .length_pointer = &body_size);
    const int success = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message, .size_value = size,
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
                          .error = NULL);
    }
    char error[1024];
    unsigned long long inner = 0ULL;
    unsigned long long inner_size = 0ULL;
    const int formatted =
        has_body &&
        EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message + body, .size_value = body_size,
                   .name = "error", .start = &inner, .length_pointer = &inner_size) &&
        EMBED_CALL(dap_member_string, DapCtx, .object = args->message + body + inner, .length = inner_size,
                   .name = "format", .out = error, .capacity = sizeof(error));
    if (!formatted && !EMBED_CALL(dap_member_string, DapCtx, .object = args->message, .length = size, .name = "message",
                                  .out = error, .capacity = sizeof(error)))
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = error, .src = cli_message("dap.adapter-refused"), .cap = sizeof(error)});
    }
    return EMBED_CALL(dap_answer, DapCtx, .dap = args->dap, .seq = seq, .message = NULL, .body = NULL, .length = 0ULL,
                      .error = error);
}

// a request of the adapter's own refused, as impero runs the program through the adapter
EMBED_INLINE void dap_reject(const DapCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    char number[24];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&number_line, args->seq, 1u);
    const int has_seq = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message_read, .size_value = size,
                                   .name = "seq", .start = &at, .length_pointer = &length);
    unsigned long long command = 0ULL;
    unsigned long long command_size = 0ULL;
    const int has_command =
        EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->message_read, .size_value = size,
                   .name = "command", .start = &command, .length_pointer = &command_size);
    const CliLspPart sent[7] = {
        CLI_LSP_RAW("{\"seq\":"),
        {number, number_line.at, 0},
        CLI_LSP_RAW(",\"type\":\"response\",\"request_seq\":"),
        {has_seq ? args->message_read + at : "null", has_seq ? length : 4ULL, 0},
        CLI_LSP_RAW(",\"success\":false,\"command\":"),
        {has_command ? args->message_read + command : "null", has_command ? command_size : 4ULL, 0},
        CLI_LSP_RAW(",\"message\":\"impero runs the program through the adapter\"}"),
    };
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->dap->input, .parts = sent,
                     .count = 7u, .err_msg = &unsent);
}

// the job of the end of the reads, run by the thread that holds the claim of the store of the adapter. Each request
// that still waits takes the error
static void dap_stopped_job(void *context)
{
    // Explicit cast reads the context as the adapter and the error
    const DapCtx *const args = (const DapCtx *)context;
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        if (args->dap->waiters[at].state == CLI_DAP_WAIT_ASKED)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = args->dap->waiters[at].error, .src = args->error, .cap = sizeof(args->dap->waiters[at].error)});
            args->dap->waiters[at].state = CLI_DAP_WAIT_CAME;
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
    CliDap *const dap = (CliDap *)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &dap->wake);
        return;
    }
    unsigned long long refused = CLI_DAP_REFUSED;
    unsigned long long size = 0ULL;
    char *message = NULL;
    char refusal[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea refusal_line = {refusal, sizeof(refusal), 0ULL};
    // each message read into a cell of its length, given back here unless it went with an answer
    while ((message = EMBED_CALL(cli_lsp_reader_size.message_alloc, CliLspReaderSizeCfg, .reader = &dap->reader,
                                 .size = &size, .owner = g_cli_debug_owner, .err_msg = &refusal_line)) != NULL)
    {
        int transferred = 0;
        char type[32];
        if (!EMBED_CALL(dap_member_string, DapCtx, .object = message, .length = size, .name = "type", .out = type,
                        .capacity = sizeof(type)))
        {
            type[0] = '\0';
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "event", .cap = CLI_POOL_BYTES}))
        {
            char event[256] = "";
            if (!EMBED_CALL(dap_member_string, DapCtx, .object = message, .length = size, .name = "event", .out = event,
                            .capacity = sizeof(event)))
            {
                event[0] = '\0';
            }
            unsigned long long body = 0ULL;
            unsigned long long body_size = 0ULL;
            const int has_body = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = message, .size_value = size,
                                            .name = "body", .start = &body, .length_pointer = &body_size);
            dap->emit(dap->context, event, has_body ? message + body : "null", has_body ? body_size : 4ULL);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "response", .cap = CLI_POOL_BYTES}))
        {
            transferred = EMBED_CALL(dap_response, DapCtx, .dap = dap, .message = message, .size = size);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "request", .cap = CLI_POOL_BYTES}))
        {
            refused += 1ULL;
            EMBED_CALL(dap_reject, DapCtx, .dap = dap, .message_read = message, .size = size, .seq = refused);
        }
        if (!transferred)
        {
            g_platform_guard->buf_release(message, g_cli_debug_owner);
        }
    }
    // a refused message ends the adapter's whole group at once, and its reason goes to every request that still waits
    (void)mmgr_line_finish(&refusal_line);
    const int was_refused = refusal_line.at != 0ULL;
    if (was_refused && (dap->spawned.process != 0ULL))
    {
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &dap->spawned);
    }
    DapCtx stopped = {.dap = dap, .error = was_refused ? refusal : cli_message("dap.adapter-stopped")};
    cli_job_ring_run(&dap->store, dap_stopped_job, &stopped);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &dap->wake);
    dap->emit(dap->context, "adapterStopped", "null", 4ULL);
    platform_pool_pass_left(&pass);
    (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &dap->wake);
}

// a line that the program adapter wrote to its errors, stored, trimmed, with "\n" after it. The call cuts the stored
// text to its last CLI_DAP_COMPLAINT bytes at a character's start
EMBED_INLINE void dap_complaint_store(const DapCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long end = args->used;
    while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->line[start]}) != NULL))
    {
        start += 1ULL;
    }
    while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->line[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = args->dap->complaint + args->dap->complaint_size, .src = args->line + start, .bytes = end - start});
    args->dap->complaint_size += end - start;
    args->dap->complaint[args->dap->complaint_size] = '\n';
    args->dap->complaint_size += 1ULL;
    if (args->dap->complaint_size > CLI_DAP_COMPLAINT)
    {
        unsigned long long cut = args->dap->complaint_size - CLI_DAP_COMPLAINT;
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
    CliDap *const dap = (CliDap *)context;
    DapCtx stored = {.dap = dap, .line = line, .used = used};
    cli_job_ring_run(&dap->store, dap_complaint_store_job, &stored);
}

// what the program adapter writes to its errors, read until it ends, line by line. The call stores a line longer than
// the capacity in pieces of the capacity's length
static void dap_complaints_read(void *context)
{
    CliDap *const dap = (CliDap *)context;
    char line[CLI_DAP_COMPLAINT];
    EMBED_CALL(cli_spawn_lines_internal.read, CliSpawnLinesCtx, .pipe_handle = dap->spawned.err, .line = line,
               .capacity = sizeof(line), .each = dap_complaint_each, .context = dap);
    (void)EMBED_ATOMIC_ADD_32(&dap->read_state, 0xffffffffu);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &dap->wake);
}

void cli_dap_readers_start(const CliDapCtx *args)
{
    CliThread *const threads[2] = {&args->dap->reader_thread, &args->dap->complaint_thread};
    void (*const runs[2])(void *context) = {dap_read, dap_complaints_read};
    for (unsigned int at = 0u; at < (args->complaints ? 2u : 1u); at += 1u)
    {
        (void)EMBED_ATOMIC_ADD_32(&args->dap->read_state, 1u);
        *threads[at] = (CliThread){runs[at], args->dap};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = threads[at]))
        {
            runs[at](args->dap);
        }
    }
}

// One look at the waiter of a request as a job of the store of the adapter: the adapter, the waiter, and its sequence
// number. Then whether its answer or its error came, its error, and the message of its answer, as the job ends
typedef struct
{
    CliDap *dap;
    CliDapWaiter *waiter;
    unsigned long long seq;
    int came;
    char error[1024];
    CliLspAnswer answer;
} DapJobWaiter;

// the job that takes the next sequence number and a free waiter, and gives the waiter to the reader as asked
static void dap_claim_job(void *context)
{
    // Explicit cast reads the context as the claim that the job does
    DapJobWaiter *const claim = (DapJobWaiter *)context;
    claim->seq = claim->dap->next;
    claim->dap->next += 1ULL;
    claim->waiter = NULL;
    for (unsigned int at = 0u; (at < CLI_DAP_WAITERS) && (claim->waiter == NULL); at += 1u)
    {
        claim->waiter = (claim->dap->waiters[at].state == CLI_DAP_WAIT_NONE) ? &claim->dap->waiters[at] : NULL;
    }
    if (claim->waiter != NULL)
    {
        claim->waiter->seq = claim->seq;
        claim->waiter->error[0] = '\0';
        claim->waiter->answer = (CliLspAnswer){NULL, NULL, 0ULL};
        claim->waiter->state = CLI_DAP_WAIT_ASKED;
    }
}

// the job that finds the waiter of the sequence number, and reads whether its answer or its error came
static void dap_came_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    DapJobWaiter *const look = (DapJobWaiter *)context;
    look->waiter = NULL;
    for (unsigned int at = 0u; (at < CLI_DAP_WAITERS) && (look->waiter == NULL); at += 1u)
    {
        const CliDapWaiter *const waiter = &look->dap->waiters[at];
        look->waiter =
            ((waiter->state != CLI_DAP_WAIT_NONE) && (waiter->seq == look->seq)) ? &look->dap->waiters[at] : NULL;
    }
    look->came = (look->waiter != NULL) && (look->waiter->state == CLI_DAP_WAIT_CAME);
}

// the job that reads out the waiter and gives it back free. An answer that comes after it finds no request that waits
static void dap_taken_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    DapJobWaiter *const look = (DapJobWaiter *)context;
    look->came = 0;
    if ((look->waiter == NULL) || (look->waiter->state == CLI_DAP_WAIT_NONE) || (look->waiter->seq != look->seq))
    {
        return;
    }
    look->came = (look->waiter->state == CLI_DAP_WAIT_CAME);
    memor.cpy(&(MemoriaCfg){.dst = look->error, .src = look->waiter->error, .bytes = sizeof(look->error)});
    look->answer = look->waiter->answer;
    look->waiter->answer = (CliLspAnswer){NULL, NULL, 0ULL};
    look->waiter->state = CLI_DAP_WAIT_NONE;
}

int cli_dap_on_send(const CliDapErrMsgCommandCfg *args)
{
    unsigned long long *seq = args->seq_pointer;
    // a request with no arguments sends an empty object, which every adapter takes
    const int none = (args->length == 0ULL) ||
                     ((args->length == 4ULL) &&
                      (memor.cmp(&(MemoriaCfg){.src = args->arguments, .other = "null", .bytes = 4u}) == 0));
    DapJobWaiter claim = {args->dap, NULL, 0ULL, 0, "", {NULL, NULL, 0ULL}};
    cli_job_ring_run(&args->dap->store, dap_claim_job, &claim);
    *seq = claim.seq;
    if (claim.waiter == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("dap.no-more-requests-wait"));
        return 0;
    }
    char number[24];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&number_line, *seq, 1u);
    const CliLspPart parts[7] = {
        CLI_LSP_RAW("{\"seq\":"),
        {number, number_line.at, 0},
        CLI_LSP_RAW(",\"type\":\"request\",\"command\":\""),
        {args->command, cellul.len(&(CatenaFinitaCfg){.src = args->command, .cap = CLI_POOL_BYTES}), 1},
        CLI_LSP_RAW("\",\"arguments\":"),
        {none ? "{}" : args->arguments, none ? 2ULL : args->length, 0},
        CLI_LSP_RAW("}")};
    if (!EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->dap->input, .parts = parts,
                    .count = 7u, .err_msg = args->err_msg))
    {
        cli_job_ring_run(&args->dap->store, dap_taken_job, &claim);
        return 0;
    }
    return 1;
}

int cli_dap_wait(const CliDapErrMsgCommandSeqCfg *args)
{
    CliLspAnswer *answer = args->answer;
    *answer = (CliLspAnswer){NULL, NULL, 0ULL};
    const unsigned long long until = cli_clock_milliseconds() + args->wait;
    DapJobWaiter look = {args->dap, NULL, args->seq, 0, "", {NULL, NULL, 0ULL}};
    // the call reads the wake before the test. Thus an answer that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->dap->wake);
        const unsigned long long now = cli_clock_milliseconds();
        cli_job_ring_run(&args->dap->store, dap_came_job, &look);
        if ((look.waiter == NULL) || look.came || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->dap->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    cli_job_ring_run(&args->dap->store, dap_taken_job, &look);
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
        cli_message_put(
            &(CliMessageCfg){.id = "dap.did-not-answer-s",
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

int cli_dap_request(const CliDapErrMsgCfg *args)
{
    CliLspAnswer *answer = args->answer;
    *answer = (CliLspAnswer){NULL, NULL, 0ULL};
    unsigned long long seq = 0ULL;
    return EMBED_CALL(cli_dap_err_msg_command.send, CliDapErrMsgCommandCfg, .dap = args->dap, .command = args->command,
                      .arguments = args->arguments, .length = args->length, .seq_pointer = &seq,
                      .err_msg = args->err_msg) &&
           EMBED_CALL(cli_dap_err_msg_command_seq.wait, CliDapErrMsgCommandSeqCfg, .dap = args->dap,
                      .command = args->command, .seq = seq, .wait = args->wait, .answer = answer,
                      .err_msg = args->err_msg);
}

// One call of dap_complaint_read_job: the arguments, which the job reads
typedef struct
{
    const CliDapCfg *args;
} DapComplaintRead;

// the job that puts the last line that the adapter wrote to its errors into the caller's line
static void dap_complaint_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const DapComplaintRead *const call = (const DapComplaintRead *)context;
    const CliDapCfg *const args = call->args;
    unsigned long long end = args->dap->complaint_size;
    while ((end > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->dap->complaint[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    unsigned long long start = end;
    start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->dap->complaint,
                       .at = start, .set = "\n");
    mmgr_line_put_n(args->out, args->dap->complaint + start, end - start);
}

void cli_dap_complaint(const CliDapCfg *args)
{
    // the job reads the arguments through a record of the call, and so the arguments stay read only
    DapComplaintRead call = {args};
    cli_job_ring_run(&args->dap->store, dap_complaint_read_job, &call);
}

void cli_dap_end(const CliDapCtx *args)
{
    if (args->dap->socket.handle != 0ULL)
    {
        EMBED_CALL(cli_sock_internal.socket_end, CliSockCtx, .sock = &args->dap->socket);
    }
    if ((args->dap->type == CLI_DAP_PROGRAM) && !args->dap->ended && (args->dap->spawned.process != 0ULL))
    {
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &args->dap->spawned);
        (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &args->dap->spawned);
        args->dap->ended = 1;
    }
    if (args->dap->type == CLI_DAP_WITHIN)
    {
        cli_dap_internal.within_let_go(args);
    }
}

void cli_dap_stop(const CliDapCfg *args)
{
    CliLspAnswer answer;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    const char *const arguments =
        args->dap->ends_program ? "{\"terminateDebuggee\":true}" : "{\"terminateDebuggee\":false}";
    (void)EMBED_CALL(cli_dap_err_msg.request, CliDapErrMsgCfg, .dap = args->dap, .command = "disconnect",
                     .arguments = arguments,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = arguments, .cap = CLI_POOL_BYTES}), .wait = 3000ULL,
                     .answer = &answer, .err_msg = &err_buf);
    g_platform_guard->buf_release(answer.message, g_cli_debug_owner);
    // the adapter that runs as a program gets 100 ms to end on its own, and the system's wait ends at its end
    if ((args->dap->type == CLI_DAP_PROGRAM) && !args->dap->ended && (args->dap->spawned.process != 0ULL))
    {
        (void)platform_program_ended_within(&args->dap->spawned, 100000ULL);
    }
    EMBED_CALL(cli_dap_internal.end, CliDapCtx, .dap = args->dap);
}

void cli_dap_ref(const CliDapCfg *args)
{
    args->dap->refs += 1u;
}

void cli_dap_unref(const CliDapCfg *args)
{
    args->dap->refs -= 1u;
    const int last = (args->dap->refs == 0u);
    if (!last)
    {
        return;
    }
    EMBED_CALL(cli_dap_internal.end, CliDapCtx, .dap = args->dap);
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    // the call reads the wake before the test. Thus a reader that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->dap->wake);
        const unsigned long long now = cli_clock_milliseconds();
        if ((EMBED_ATOMIC_LOAD(&args->dap->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->dap->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int read = (EMBED_ATOMIC_LOAD(&args->dap->read_state) == 0u);
    if (!read)
    {
        return;
    }
    // the answers no request took, with no reader left to hand another
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        g_platform_guard->buf_release(args->dap->waiters[at].answer.message, g_cli_debug_owner);
        args->dap->waiters[at].answer = (CliLspAnswer){NULL, NULL, 0ULL};
    }
    EMBED_CALL(cli_err_msg_internal.socket_close, CliErrMsgCtx, .sock_out = &args->dap->socket);
    if (args->dap->type == CLI_DAP_PROGRAM)
    {
        EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &args->dap->spawned);
    }
    args->dap->reserved = 0;
}
