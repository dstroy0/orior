// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp.c: a running language server. The call reads what it writes on a thread of its own, and passes each answer to the
// request that waits on it. What it sends unprompted goes to its receiver, and the call keeps what it writes to its
// errors. Also requests and notifications sent, and the server ended
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "lsp_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the id of the request the reading thread passes to its receiver, as its JSON, and whether its receiver answers later
static _Thread_local const char *t_request_id;
static _Thread_local unsigned long long t_request_id_size;
static _Thread_local int t_later;

// a piece of what the server writes read
static unsigned long long lsp_out_read(const CliSourcePieceCapacityCfg *args)
{
    char *piece = args->piece;
    unsigned long long capacity = args->capacity;
    return EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                      .pipe_handle = ((CliLsp *)args->source)->spawned.out, .piece = piece, .capacity = capacity);
}

typedef struct
{
    const char *text;
    unsigned long long length;
    unsigned long long *value;
    CliLsp *lsp;
    unsigned long long id;
    char *message;
    const char *result;
    const char *error;
    const char *body;
    unsigned long long size;
    unsigned long long method;
    unsigned long long method_size;
    char *body_out;
    const char *line;
    int *waited;
    CliLspWaiter *waiter;
} LspCtx;
// whether `length` bytes are a whole number as serde reads a u64, into `value`
EMBED_INLINE int lsp_id(const LspCtx *args)
{
    unsigned long long *value = args->value;
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(args->text[at] - '0');
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[at]})) ||
            (sum > (~0ULL - digit) / 10ULL))
        {
            return 0;
        }
        sum = (sum * 10ULL) + digit;
    }
    *value = sum;
    return args->length > 0ULL;
}

// An answer passed to the request of `id` that waits on it: `message` with its result in it, or its error. 1 where the
// message went to the request, which gives it back. `waited` reads 1 where a request waited on `id`, else 0
static int lsp_answer_run(const LspCtx *args)
{
    int transferred = 0;
    *args->waited = 0;
    for (unsigned int at = 0u; at < CLI_LSP_WAITERS; at += 1u)
    {
        CliLspWaiter *const waiter = &args->lsp->waiters[at];
        if ((waiter->state != CLI_LSP_WAIT_ASKED) || (waiter->id != args->id))
        {
            continue;
        }
        *args->waited = 1;
        if (args->error != NULL)
        {
            // the error is for display alone, and an error past its room shows cut to it
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = waiter->error, .src = args->error, .cap = sizeof(waiter->error)});
        }
        else
        {
            *waiter->answer = (CliLspAnswer){args->message, args->result, args->length};
            transferred = 1;
        }
        waiter->state = CLI_LSP_WAIT_CAME;
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &args->lsp->wake);
        break;
    }
    return transferred;
}

// One call of lsp_answer as a job of the store of the server: its arguments, and its result as the job ends
typedef struct
{
    const LspCtx *args;
    int result;
} LspJobAnswer;

// the job of lsp_answer, run by the thread that holds the claim of the store of the server
static void lsp_answer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    LspJobAnswer *const call = (LspJobAnswer *)context;
    call->result = lsp_answer_run(call->args);
}

EMBED_INLINE int lsp_answer(const LspCtx *args)
{
    LspJobAnswer call = {args, 0};
    cli_job_ring_run(&args->lsp->store, lsp_answer_job, &call);
    return call.result;
}

// One look at a flag of the server as a job of its store: the server, and the flag as the job ends
typedef struct
{
    CliLsp *lsp;
    int flag;
} LspJobFlag;

// the job that reads whether the server ended
static void lsp_ended_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobFlag *const look = (LspJobFlag *)context;
    look->flag = look->lsp->ended;
}

// the job that marks the server ended
static void lsp_ended_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobFlag *const look = (LspJobFlag *)context;
    look->lsp->ended = 1;
}

// the job that reads whether the server runs: it did not end, and no stop is under way
static void lsp_alive_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobFlag *const look = (LspJobFlag *)context;
    look->flag = !look->lsp->ended && !look->lsp->stopping;
}

// the job that marks a stop under way. The flag reads 1 where no stop was under way before. The caller then reports
// the stop
static void lsp_stopping_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobFlag *const look = (LspJobFlag *)context;
    look->flag = !look->lsp->stopping;
    look->lsp->stopping = 1;
}

// a message of the server's that orior drops, logged under the server's name for the overseer with `line` as its
// detail
EMBED_INLINE void lsp_dropped(const LspCtx *args)
{
    cli_overseer_logged(&(CliOverseerCfg){.name = args->lsp->overseen, .kind = "dropped", .detail = args->line});
}

// whether the method `text` is in the server's table, by a binary search over the names zero-filled to their width
EMBED_INLINE int lsp_method_taken(const LspCtx *args)
{
    char name[CLI_LSP_METHOD_LEN];
    if (cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_LSP_METHOD_LEN}) >= CLI_LSP_METHOD_LEN)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = name, .bytes = sizeof(name), .val = 0u});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = name, .src = args->text, .cap = CLI_LSP_METHOD_LEN});
    unsigned int low = 0u;
    unsigned int high = args->lsp->methods;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const embed_iword order =
            memor.cmp(&(MemoriaCfg){.src = args->lsp->method[middle], .other = name, .bytes = CLI_LSP_METHOD_LEN});
        if (order == 0)
        {
            return 1;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}

// A request of the server's for a method outside its table answered with the error Method not found of JSON-RPC, code
// -32601
EMBED_INLINE void lsp_method_refused(const LspCtx *args)
{
    const CliLspPart parts[3] = {CLI_LSP_RAW("{\"jsonrpc\":\"2.0\",\"id\":"),
                                 {args->body + args->id, args->size, 0},
                                 CLI_LSP_RAW(",\"error\":{\"code\":-32601,\"message\":\"Method not found\"}}")};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->lsp->input, .parts = parts,
                     .count = 3u, .err_msg = &unsent);
}

// What the server sends unprompted received. A request of its gets what its receiver writes. The reader drops and
// logs a method outside the server's table. A request for that method gets Method not found
EMBED_INLINE void lsp_server_message(const LspCtx *args)
{
    const char *body = args->body;
    unsigned long long size = args->size;
    char name[256];
    if (!EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = body + args->method,
                    .length = args->method_size, .out_capacity = name, .capacity = sizeof(name)))
    {
        EMBED_CALL(lsp_dropped, LspCtx, .lsp = args->lsp, .line = cli_message("lsp.method-name-too-long"));
        return;
    }
    if (!EMBED_CALL(lsp_method_taken, LspCtx, .lsp = args->lsp, .text = name))
    {
        EMBED_CALL(lsp_dropped, LspCtx, .lsp = args->lsp, .line = name);
        unsigned long long refused_id = 0ULL;
        unsigned long long refused_size = 0ULL;
        if (EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size, .name = "id",
                       .start = &refused_id, .length_pointer = &refused_size))
        {
            EMBED_CALL(lsp_method_refused, LspCtx, .lsp = args->lsp, .body = body, .id = refused_id,
                       .size = refused_size);
        }
        return;
    }
    unsigned long long params = 0ULL;
    unsigned long long params_size = 0ULL;
    const int has_params = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size,
                                      .name = "params", .start = &params, .length_pointer = &params_size);
    unsigned long long id = 0ULL;
    unsigned long long id_size = 0ULL;
    const int has_id = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size, .name = "id",
                                  .start = &id, .length_pointer = &id_size);
    // a request's answer, on a line grown to it. The call answers nothing to what the server sends unprompted
    PlatformText answer;
    platform_text_begun(&answer, CLI_LSP_ANSWERED, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    t_request_id = has_id ? (body + id) : NULL;
    t_request_id_size = has_id ? id_size : 0ULL;
    t_later = 0;
    EMBED_CALL(args->lsp->recv, CliLspRecvCfg, .context = args->lsp->context, .method = name,
               .params = has_params ? body + params : "null", .size = has_params ? params_size : 4ULL,
               .answer = &answer.line);
    t_request_id = NULL;
    if (has_id && !t_later)
    {
        const unsigned long long answer_size = platform_text_size(&answer);
        const int answered = mmgr_line_ok(&answer.line) && (answer_size > 0ULL);
        const CliLspPart parts[5] = {CLI_LSP_RAW("{\"jsonrpc\":\"2.0\",\"id\":"),
                                     {body + id, id_size, 0},
                                     CLI_LSP_RAW(",\"result\":"),
                                     {answered ? answer.cell : "null", answered ? answer_size : 4ULL, 0},
                                     CLI_LSP_RAW("}")};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea unsent = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->lsp->input,
                         .parts = parts, .count = 5u, .err_msg = &unsent);
    }
    platform_text_ended(&answer);
}

// A message the server sent, `size` bytes of `body`, ended by a 0: what it sends unprompted received, an answer passed
// to its request. 1 where `body` went with the answer, or where the call released it. The reader drops and logs a
// message with no method and no id of orior's. It also drops and logs an answer that no request waits on
EMBED_INLINE int lsp_message(const LspCtx *args)
{
    int waited = 0;
    char *body = args->body_out;
    unsigned long long size = args->size;
    unsigned long long method = 0ULL;
    unsigned long long method_size = 0ULL;
    if (EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size, .name = "method",
                   .start = &method, .length_pointer = &method_size) &&
        (body[method] == '"'))
    {
        EMBED_CALL(lsp_server_message, LspCtx, .lsp = args->lsp, .body = body, .size = size, .method = method,
                   .method_size = method_size);
        return 0;
    }
    unsigned long long id_at = 0ULL;
    unsigned long long id_size = 0ULL;
    unsigned long long id = 0ULL;
    if (!EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size, .name = "id", .start = &id_at,
                    .length_pointer = &id_size) ||
        !EMBED_CALL(lsp_id, LspCtx, .text = body + id_at, .length = id_size, .value = &id))
    {
        EMBED_CALL(lsp_dropped, LspCtx, .lsp = args->lsp, .line = cli_message("lsp.message-unknown"));
        return 0;
    }
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    if (EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size, .name = "error", .start = &at,
                   .length_pointer = &length))
    {
        char error[1024];
        unsigned long long message = 0ULL;
        unsigned long long message_size = 0ULL;
        if (!EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body + at, .size_value = length, .name = "message",
                        .start = &message, .length_pointer = &message_size) ||
            !EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = body + at + message, .length = message_size,
                        .out_capacity = error, .capacity = sizeof(error)))
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = error, .src = cli_message("lsp.server-refused"), .cap = sizeof(error)});
        }
        // The error has its copy. The call releases the body before the answer wakes the request. A woken request
        // then reads no cell of this message in the pool
        g_platform_guard->buf_release(body, g_cli_servers_owner);
        (void)EMBED_CALL(lsp_answer, LspCtx, .lsp = args->lsp, .id = id, .message = NULL, .result = NULL,
                         .length = 0ULL, .error = error, .waited = &waited);
        if (!waited)
        {
            EMBED_CALL(lsp_dropped, LspCtx, .lsp = args->lsp, .line = cli_message("lsp.error-unmatched"));
        }
        return 1;
    }
    const int has_result = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = body, .size_value = size,
                                      .name = "result", .start = &at, .length_pointer = &length);
    if (has_result)
    {
        // the result ended by a 0 where it is: the byte after it is the message's own, read no more
        body[at + length] = '\0';
    }
    const int transferred = EMBED_CALL(lsp_answer, LspCtx, .lsp = args->lsp, .id = id, .message = body,
                                       .result = has_result ? body + at : "null", .length = has_result ? length : 4ULL,
                                       .error = NULL, .waited = &waited);
    if (!waited)
    {
        EMBED_CALL(lsp_dropped, LspCtx, .lsp = args->lsp, .line = cli_message("lsp.answer-unmatched"));
    }
    return transferred;
}

// The end of the reads as a job of the store of the server: the server, and the error for each request that still
// waits. Then whether the server ended, and whether the stop is the reader's to report, as the job ends
typedef struct
{
    CliLsp *lsp;
    const char *error;
    int ended;
    int report;
} LspJobReadEnd;

// the job of the end of the reads. Each request that still waits takes the error, and the job marks a stop under way
static void lsp_read_end_job(void *context)
{
    // Explicit cast reads the context as the end that the job does
    LspJobReadEnd *const end = (LspJobReadEnd *)context;
    end->ended = end->lsp->ended;
    for (unsigned int at = 0u; at < CLI_LSP_WAITERS; at += 1u)
    {
        if (end->lsp->waiters[at].state == CLI_LSP_WAIT_ASKED)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = end->lsp->waiters[at].error, .src = end->error, .cap = sizeof(end->lsp->waiters[at].error)});
            end->lsp->waiters[at].state = CLI_LSP_WAIT_CAME;
        }
    }
    end->report = !end->lsp->stopping;
    end->lsp->stopping = 1;
}

// What the server writes read until it ends or the reader refuses a message: each message passed on. A refused message
// ends the server's whole group at once, and its reason goes to every request that still waits and to the overseer.
// Else every request that still waits reads that the server stopped.
//
// No caller waits for the reader, and a read of a message reads into a cell of the pool. Thus the reader holds a pass
// of the pool across its reads, and the close of the pool ends the server first (lsp_places_closed in lsp_start.c).
// The end of the server's output then ends the reads. Where the pool refuses the pass, the process ends. The reader
// then counts its end alone in the server's static place, and so the let-go of the server ends
static void lsp_read(void *context)
{
    CliLsp *const lsp = (CliLsp *)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        (void)EMBED_ATOMIC_ADD_32(&lsp->read_state, 0xffffffffu);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &lsp->wake);
        return;
    }
    unsigned long long size = 0ULL;
    char *body = NULL;
    char refusal[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea refused = {refusal, sizeof(refusal), 0ULL};
    // each message read into a cell of its length, given back here unless it went with an answer
    while ((body = EMBED_CALL(cli_lsp_reader_size.message_alloc, CliLspReaderSizeCfg, .reader = &lsp->reader,
                              .size = &size, .owner = g_cli_servers_owner, .err_msg = &refused)) != NULL)
    {
        if (!EMBED_CALL(lsp_message, LspCtx, .lsp = lsp, .body_out = body, .size = size))
        {
            g_platform_guard->buf_release(body, g_cli_servers_owner);
        }
    }
    (void)mmgr_line_finish(&refused);
    const int was_refused = refused.at != 0ULL;
    LspJobReadEnd end = {lsp, was_refused ? refusal : cli_message("lsp.server-stopped"), 0, 0};
    cli_job_ring_run(&lsp->store, lsp_read_end_job, &end);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &lsp->wake);
    if (was_refused && !end.ended && (lsp->spawned.process != 0ULL))
    {
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &lsp->spawned);
    }
    // the output's end with no stop under way is an end that the server did not ask for. The error stands on the dot
    // until a new start: the let-go after it reports no stop. A refused message fails the server for good
    if (end.report)
    {
        EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp,
                   .event = was_refused ? CLI_OVERSEER_FAILED : CLI_OVERSEER_ENDED);
    }
    platform_pool_pass_left(&pass);
    (void)EMBED_ATOMIC_ADD_32(&lsp->read_state, 0xffffffffu);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &lsp->wake);
}

// a line that the server wrote to its errors, kept, trimmed, with "\n" after it. The call cuts the kept text to its
// last CLI_LSP_COMPLAINT bytes at a character's start
static void lsp_complaint_line(const LspCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long start = 0ULL;
    while ((start < size) && (cellul.chr(&(CatenaFinitaCfg){
                                  .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->line[start]}) != NULL))
    {
        start += 1ULL;
    }
    while ((size > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->line[size - 1ULL]}) != NULL))
    {
        size -= 1ULL;
    }
    const unsigned long long length = (size - start > CLI_LSP_COMPLAINT) ? CLI_LSP_COMPLAINT : size - start;
    if (args->lsp->complaint_size + length + 1ULL > sizeof(args->lsp->complaint))
    {
        unsigned long long cut = args->lsp->complaint_size + length + 1ULL - CLI_LSP_COMPLAINT;
        cut = (cut > args->lsp->complaint_size) ? args->lsp->complaint_size : cut;
        while ((cut < args->lsp->complaint_size) && (((unsigned char)args->lsp->complaint[cut] & 0xc0u) == 0x80u))
        {
            cut += 1ULL;
        }
        memor.move_down(&(MemoriaCfg){
            .dst = args->lsp->complaint, .src = args->lsp->complaint + cut, .bytes = args->lsp->complaint_size - cut});
        args->lsp->complaint_size -= cut;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = args->lsp->complaint + args->lsp->complaint_size, .src = args->line + start, .bytes = length});
    args->lsp->complaint[args->lsp->complaint_size + length] = '\n';
    args->lsp->complaint_size += length + 1ULL;
    if (args->lsp->complaint_size > CLI_LSP_COMPLAINT)
    {
        unsigned long long cut = args->lsp->complaint_size - CLI_LSP_COMPLAINT;
        while ((cut < args->lsp->complaint_size) && (((unsigned char)args->lsp->complaint[cut] & 0xc0u) == 0x80u))
        {
            cut += 1ULL;
        }
        memor.move_down(&(MemoriaCfg){
            .dst = args->lsp->complaint, .src = args->lsp->complaint + cut, .bytes = args->lsp->complaint_size - cut});
        args->lsp->complaint_size -= cut;
    }
}

// the job of lsp_complaint_line, run by the thread that holds the claim of the store of the server
static void lsp_complaint_line_job(void *context)
{
    // Explicit cast reads the context as the arguments of the line
    lsp_complaint_line((const LspCtx *)context);
}

// a line the pipe's reader cut from the server's errors, retained
static void lsp_complaint_each(void *context, const char *line, unsigned long long used)
{
    CliLsp *const lsp = (CliLsp *)context;
    LspCtx kept = {.lsp = lsp, .line = line, .size = used};
    cli_job_ring_run(&lsp->store, lsp_complaint_line_job, &kept);
}

// what the server writes to its errors read until it ends, line by line
static void lsp_complaints_read(void *context)
{
    CliLsp *const lsp = (CliLsp *)context;
    char line[CLI_LSP_COMPLAINT];
    EMBED_CALL(cli_spawn_lines_internal.read, CliSpawnLinesCtx, .pipe_handle = lsp->spawned.err, .line = line,
               .capacity = sizeof(line), .each = lsp_complaint_each, .context = lsp);
    (void)EMBED_ATOMIC_ADD_32(&lsp->read_state, 0xffffffffu);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &lsp->wake);
}

void cli_lsp_readers_start(const CliLspCtx *args)
{
    args->lsp->reader.read = lsp_out_read;
    args->lsp->reader.source = args->lsp;
    args->lsp->reader.start = 0ULL;
    args->lsp->reader.end = 0ULL;
    CliThread *const threads[2] = {&args->lsp->reader_thread, &args->lsp->complaint_thread};
    void (*const runs[2])(void *context) = {lsp_read, lsp_complaints_read};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        (void)EMBED_ATOMIC_ADD_32(&args->lsp->read_state, 1u);
        *threads[at] = (CliThread){runs[at], args->lsp};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = threads[at]))
        {
            runs[at](args->lsp);
        }
    }
}

int cli_lsp_notify(const CliLspErrMsgLengthCfg *args)
{
    const CliLspPart parts[5] = {
        CLI_LSP_RAW("{\"jsonrpc\":\"2.0\",\"method\":\""),
        {args->method, cellul.len(&(CatenaFinitaCfg){.src = args->method, .cap = CLI_POOL_BYTES}), 1},
        CLI_LSP_RAW("\",\"params\":"),
        {args->params, args->length, 0},
        CLI_LSP_RAW("}")};
    return EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->lsp->input, .parts = parts,
                      .count = 5u, .err_msg = args->err_msg);
}

// One claim of a free waiter as a job of the store of the server: the server and the place of the answer. Then the
// waiter that the job took, NULL where none is free, and the id that it took, as the job ends
typedef struct
{
    CliLsp *lsp;
    CliLspAnswer *answer;
    CliLspWaiter *waiter;
    unsigned long long id;
} LspJobClaim;

// the job that takes a free waiter and the next id, and gives the waiter to the reader as asked
static void lsp_claim_job(void *context)
{
    // Explicit cast reads the context as the claim that the job does
    LspJobClaim *const claim = (LspJobClaim *)context;
    claim->waiter = NULL;
    for (unsigned int at = 0u; (at < CLI_LSP_WAITERS) && (claim->waiter == NULL); at += 1u)
    {
        claim->waiter = (claim->lsp->waiters[at].state == CLI_LSP_WAIT_NONE) ? &claim->lsp->waiters[at] : NULL;
    }
    if (claim->waiter != NULL)
    {
        claim->id = claim->lsp->next;
        claim->lsp->next += 1ULL;
        claim->waiter->id = claim->id;
        claim->waiter->answer = claim->answer;
        claim->waiter->error[0] = '\0';
        claim->waiter->state = CLI_LSP_WAIT_ASKED;
    }
}

// One look at the waiter of a request as a job of the store of the server: the server and the waiter. Then whether
// its answer or its error came, and its error, as the job ends
typedef struct
{
    CliLsp *lsp;
    CliLspWaiter *waiter;
    int came;
    char error[1024];
} LspJobWaiter;

// the job that reads whether the answer or the error of the waiter came
static void lsp_came_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobWaiter *const look = (LspJobWaiter *)context;
    look->came = (look->waiter->state == CLI_LSP_WAIT_CAME);
}

// the job that reads out the waiter and gives it back free. An answer that comes after it finds no request that waits
static void lsp_waiter_freed_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    LspJobWaiter *const look = (LspJobWaiter *)context;
    look->came = (look->waiter->state == CLI_LSP_WAIT_CAME);
    memor.cpy(&(MemoriaCfg){.dst = look->error, .src = look->waiter->error, .bytes = sizeof(look->error)});
    look->waiter->state = CLI_LSP_WAIT_NONE;
}

int cli_lsp_request(const CliLspErrMsgLengthCfg *args)
{
    CliLspAnswer *answer = args->answer;
    *answer = (CliLspAnswer){NULL, NULL, 0ULL};
    LspJobClaim claim = {args->lsp, answer, NULL, 0ULL};
    cli_job_ring_run(&args->lsp->store, lsp_claim_job, &claim);
    if (claim.waiter == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("lsp.no-more-requests-wait"));
        return 0;
    }
    const unsigned long long id = claim.id;
    char number[24];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&number_line, id, 1u);
    const CliLspPart parts[7] = {
        CLI_LSP_RAW("{\"jsonrpc\":\"2.0\",\"id\":"),
        {number, number_line.at, 0},
        CLI_LSP_RAW(",\"method\":\""),
        {args->method, cellul.len(&(CatenaFinitaCfg){.src = args->method, .cap = CLI_POOL_BYTES}), 1},
        CLI_LSP_RAW("\",\"params\":"),
        {args->params, args->length, 0},
        CLI_LSP_RAW("}")};
    const int sent = EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->lsp->input,
                                .parts = parts, .count = 7u, .err_msg = args->err_msg);
    const unsigned long long until = cli_clock_milliseconds() + args->wait;
    // the call reads the wake before the test. Thus an answer that comes between the two ends the wait at once
    LspJobWaiter look = {args->lsp, claim.waiter, 0, ""};
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->lsp->wake);
        const unsigned long long now = cli_clock_milliseconds();
        cli_job_ring_run(&args->lsp->store, lsp_came_job, &look);
        if (!sent || look.came || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->lsp->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    cli_job_ring_run(&args->lsp->store, lsp_waiter_freed_job, &look);
    const int answered = look.came;
    const char *const error = look.error;
    if (!sent)
    {
        return 0;
    }
    if (!answered)
    {
        char cancel[64];
        VerbaLinea cancel_line = {cancel, sizeof(cancel), 0ULL};
        mmgr_line_put(&cancel_line, "{\"id\":");
        mmgr_line_put_n(&cancel_line, number, number_line.at);
        mmgr_line_ch(&cancel_line, '}');
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea unsent = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = args->lsp,
                         .method = "$/cancelRequest", .params = cancel, .length = cancel_line.at, .err_msg = &unsent);
        cli_message_put(
            &(CliMessageCfg){.id = "lsp.did-not-answer-s",
                             .out = args->err_msg,
                             .names = (const char *const[]){"method"},
                             .values = (const char *const[]){args->method},
                             .count = 1u,
                             .number_names = (const char *const[]){"ull"},
                             .numbers = (const unsigned long long[]){(unsigned long long)(args->wait / 1000ULL)},
                             .number_count = 1u});
        answer->timed_out = 1;
        return 0;
    }
    if (error[0] != '\0')
    {
        mmgr_line_put(args->err_msg, error);
        return 0;
    }
    return 1;
}

int cli_lsp_answer_later(const CliLspCfg *args)
{
    if ((t_request_id == NULL) || ((t_request_id_size + 1ULL) > args->capacity))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->id, .src = t_request_id, .bytes = t_request_id_size});
    args->id[t_request_id_size] = '\0';
    t_later = 1;
    return 1;
}

int cli_lsp_answered(const CliLspAnsweredCfg *args)
{
    const unsigned long long id_size = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES});
    const int has_result = (args->result != NULL) && (args->size > 0ULL);
    const CliLspPart parts[5] = {CLI_LSP_RAW("{\"jsonrpc\":\"2.0\",\"id\":"),
                                 {args->id, id_size, 0},
                                 CLI_LSP_RAW(",\"result\":"),
                                 {has_result ? args->result : "null", has_result ? args->size : 4ULL, 0},
                                 CLI_LSP_RAW("}")};
    return (id_size > 0ULL) &&
           EMBED_CALL(cli_lsp_writer_lock.send_parts, CliLspWriterLockCfg, .writer = &args->lsp->input, .parts = parts,
                      .count = 5u, .err_msg = args->err_msg);
}

const char *cli_lsp_capabilities(const CliLspSizeTypeCfg *args)
{
    unsigned long long *size = args->size;
    *size = (args->lsp_read->capabilities != NULL) ? args->lsp_read->capabilities_size : 0ULL;
    if ((args->out == NULL) || (args->capacity == 0ULL))
    {
        return "";
    }
    // the text is its first bytes where it passes the caller's capacity
    const unsigned long long copied = (*size < args->capacity) ? *size : (args->capacity - 1ULL);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->lsp_read->capabilities, .offset = 0ULL, .dst = args->out, .bytes = copied});
    }
    args->out[copied] = '\0';
    return args->out;
}

unsigned long long cli_lsp_pid(const CliLspSizeTypeCfg *args)
{
    return args->lsp_read->spawned.id;
}

int cli_lsp_alive(const CliLspContextCfg *args)
{
    long long code = 0LL;
    LspJobFlag look = {args->lsp, 0};
    cli_job_ring_run(&args->lsp->store, lsp_ended_job, &look);
    if (!look.flag &&
        EMBED_CALL(cli_spawned_internal.spawn_poll, CliSpawnedCtx, .spawned = &args->lsp->spawned, .code = &code))
    {
        cli_job_ring_run(&args->lsp->store, lsp_ended_set_job, &look);
    }
    // a stop under way, or an end of the output that the reader read, ends the server before the system reports the
    // process's end
    cli_job_ring_run(&args->lsp->store, lsp_alive_job, &look);
    return look.flag;
}

// One call of lsp_complaint_read_job: the arguments, which the job reads
typedef struct
{
    const CliLspPathOutCfg *args;
} LspComplaintRead;

// the job that puts the last line that the server wrote to its errors into the caller's line
static void lsp_complaint_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const LspComplaintRead *const call = (const LspComplaintRead *)context;
    const CliLspPathOutCfg *const args = call->args;
    unsigned long long end = args->lsp->complaint_size;
    while ((end > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n\f\v", .cap = CLI_POOL_BYTES, .byte = args->lsp->complaint[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    unsigned long long start = end;
    start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->lsp->complaint,
                       .at = start, .set = "\n");
    mmgr_line_put_n(args->out, args->lsp->complaint + start, end - start);
}

void cli_lsp_complaint(const CliLspPathOutCfg *args)
{
    // the job reads the arguments through a record of the call, and so the arguments stay read only
    LspComplaintRead call = {args};
    cli_job_ring_run(&args->lsp->store, lsp_complaint_read_job, &call);
}

void cli_lsp_end(const CliLspCtx *args)
{
    LspJobFlag look = {args->lsp, 0};
    cli_job_ring_run(&args->lsp->store, lsp_ended_job, &look);
    if (!look.flag && (args->lsp->spawned.process != 0ULL))
    {
        // the server heads a group of its own, and the whole group ends, with every process that the server started
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &args->lsp->spawned);
        (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &args->lsp->spawned);
        cli_job_ring_run(&args->lsp->store, lsp_ended_set_job, &look);
    }
}

void cli_lsp_kill(const CliLspContextCfg *args)
{
    // the server's whole group ends at once. The reader then reads the end of its output, as for an end it did not ask
    // for. The last let-go waits for the process
    LspJobFlag look = {args->lsp, 0};
    cli_job_ring_run(&args->lsp->store, lsp_ended_job, &look);
    if (!look.flag && (args->lsp->spawned.process != 0ULL))
    {
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &args->lsp->spawned);
    }
}

void cli_lsp_overseen(const CliLspCtx *args)
{
    if (args->lsp->overseen[0] == '\0')
    {
        return;
    }
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->lsp->overseen, .role = args->lsp->overseen_role,
               .event = args->event, .pid = args->lsp->spawned.id);
}

void cli_lsp_stop(const CliLspContextCfg *args)
{
    LspJobFlag look = {args->lsp, 0};
    cli_job_ring_run(&args->lsp->store, lsp_stopping_set_job, &look);
    EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = args->lsp, .event = CLI_OVERSEER_SHUTDOWN);
    CliLspAnswer answer;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = args->lsp, .method = "shutdown",
                     .params = "null", .length = 4ULL, .wait = 2000ULL, .answer = &answer, .err_msg = &err_buf);
    g_platform_guard->buf_release(answer.message, g_cli_servers_owner);
    (void)EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = args->lsp, .method = "exit",
                     .params = "null", .length = 4ULL, .err_msg = &err_buf);
    // the server gets 100 ms to end on its own after its exit, and the system's wait ends at its end
    cli_job_ring_run(&args->lsp->store, lsp_ended_job, &look);
    if (!look.flag && (args->lsp->spawned.process != 0ULL))
    {
        (void)platform_program_ended_within(&args->lsp->spawned, 100000ULL);
    }
    EMBED_CALL(cli_lsp_internal.end, CliLspCtx, .lsp = args->lsp);
    EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = args->lsp, .event = CLI_OVERSEER_STOPPED);
}

void cli_lsp_ref(const CliLspContextCfg *args)
{
    (void)EMBED_ATOMIC_ADD_32(&args->lsp->refs, 1u);
}

void cli_lsp_unref(const CliLspContextCfg *args)
{
    // the add returns the count before it. Thus the last release finds 1
    const int last = (EMBED_ATOMIC_ADD_32(&args->lsp->refs, 0xffffffffu) == 1u);
    if (!last)
    {
        return;
    }
    // the last release of a server ends it and its process. Its place goes back once its readers end. A release with
    // no stop before it is a stop of its own
    LspJobFlag look = {args->lsp, 0};
    cli_job_ring_run(&args->lsp->store, lsp_stopping_set_job, &look);
    if (look.flag)
    {
        EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = args->lsp, .event = CLI_OVERSEER_STOPPED);
    }
    EMBED_CALL(cli_lsp_internal.end, CliLspCtx, .lsp = args->lsp);
    EMBED_CALL(cli_spawned_internal.spawn_input_close, CliSpawnedCtx, .spawned = &args->lsp->spawned);
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    // the call reads the wake before the test. Thus a reader that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->lsp->wake);
        const unsigned long long now = cli_clock_milliseconds();
        if ((EMBED_ATOMIC_LOAD(&args->lsp->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->lsp->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int read = (EMBED_ATOMIC_LOAD(&args->lsp->read_state) == 0u);
    EMBED_CALL(cli_lsp_type_internal.files_let_go, CliLspTypeCtx, .lsp_read = args->lsp);
    if (!read)
    {
        return;
    }
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &args->lsp->spawned);
    if (args->lsp->capabilities != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->lsp->capabilities, g_cli_servers_owner);
    }
    args->lsp->reserved = 0;
}
