// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_send.c: a request sent and its answer read. The call follows a redirect up to ten times where the request
// follows them. A 303, or a 301 or 302 of a POST, goes on as a GET with no body. Also the request at a line of a file
// sent and its answer stored. Also a request that a caller gives whole, sent and its answer written. Two work states
// contain what a request sends and reads, and a third request waits for one
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "requests_internal.h"

// the max requests sent at once, each in a fixed work state outside the pool, with its body, its raw answer and the
// answer undone. There they punch no hole in the persistent tier. Also the stamp of each place's grant, and the wake
// of a request that waits for one to end. The holder of a place alone reads and writes its work state and its stamp
#define CLI_REQUESTS_WORK_STATES 2u
#define REQUESTS_WORK_BYTES                                                                                            \
    ((unsigned long long)CLI_REQUESTS_READ_STATE + (3ULL * ((unsigned long long)CLI_REQUESTS_BODY + 1ULL)))
static CliRequestsWorkState s_work_states[CLI_REQUESTS_WORK_STATES];
static unsigned char s_work_bytes[CLI_REQUESTS_WORK_STATES][REQUESTS_WORK_BYTES];
static embed_word s_work_stamps[CLI_REQUESTS_WORK_STATES];
static Wake s_wake = WAKE_INIT;

// The places as a ticket ring of embedded_types, one place for each work state, behind its turnstiles. Then the next
// ticket
EMBED_STATIC_ASSERT((CLI_REQUESTS_WORK_STATES & (CLI_REQUESTS_WORK_STATES - 1u)) == 0u,
                    "CLI_REQUESTS_WORK_STATES must be a power of two");
static EmbedTicketRingSlot s_work_slots[CLI_REQUESTS_WORK_STATES];
static EmbedTicketRing s_work_ring = {.mask = CLI_REQUESTS_WORK_STATES - 1u, .slots = s_work_slots};
static EmbedTurnstiles s_work_turnstiles;
static embed_atomic_u32 s_work_ticket;

CliRequestsWorkState *cli_requests_work_state_alloc(void)
{
    // a place taken on the ring. Where a request holds every place, the call waits for a release and takes again. The
    // call reads the wake before the take, and thus no release between them goes unseen
    unsigned int place = CLI_REQUESTS_WORK_STATES;
    while (place == CLI_REQUESTS_WORK_STATES)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
        embed_word stamp = 0u;
        place = ticket_place_taken(&s_work_ring, &s_work_turnstiles, &s_work_ticket, (unsigned char *)s_work_states,
                                   EMBED_SIZEOF(s_work_states[0]), &stamp);
        if (place < CLI_REQUESTS_WORK_STATES)
        {
            s_work_stamps[place] = stamp;
        }
        if (place == CLI_REQUESTS_WORK_STATES)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    // the work state of the place: its read state, the body, the raw answer and the answer undone in its fixed
    // bytes. The request's thread reads and writes them while the request goes
    const unsigned long long body_bytes = (unsigned long long)CLI_REQUESTS_BODY + 1ULL;
    CliRequestsWorkState *const work_state = &s_work_states[place];
    memor.set(&(MemoriaCfg){.dst = work_state, .val = 0, .bytes = EMBED_SIZEOF(*work_state)});
    work_state->read_state = s_work_bytes[place];
    char *const body_cell = (char *)(void *)(work_state->read_state + CLI_REQUESTS_READ_STATE);
    work_state->body = mmgr_line_over(body_cell, body_bytes);
    work_state->raw = mmgr_line_over(body_cell + body_bytes, body_bytes);
    work_state->unpacked = (unsigned char *)(void *)(body_cell + (2ULL * body_bytes));
    work_state->unpacked_capacity = CLI_REQUESTS_BODY;
    return work_state;
}

void cli_requests_work_state_free(const CliRequestsSizeErrMsgCtx *args)
{
    if (args->work_state == EMBED_NULL)
    {
        return;
    }
    // what a request sent and what came back can carry a secret. Thus the call zeroes its bytes before the place is
    // free
    mmgr_buf_zero(args->work_state->raw.out, args->work_state->raw.at);
    mmgr_buf_zero(args->work_state->body.out, args->work_state->body.at);
    mmgr_buf_zero(args->work_state->unpacked, args->work_state->answer.size);
    const unsigned int place = (unsigned int)(args->work_state - s_work_states);
    mmgr_buf_zero(args->work_state, EMBED_SIZEOF(*args->work_state));
    ticket_place_given(&s_work_ring, &s_work_turnstiles, s_work_stamps[place]);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

typedef struct
{
    CliRequestsWorkState *work_state;
    const char *failed;
    unsigned long long size;
    const CliRequestsSent *sent;
    const CliRequestsSendCfg *asked;
    char *field;
    unsigned long long capacity;
    const char *text;
} RequestsSendCtx;
// the answer made one that reports what failed, at the hop's address
EMBED_INLINE void send_fail(const RequestsSendCtx *args)
{
    CliRequestsAnswer *const answer = &args->work_state->answer;
    answer->at = wall_milliseconds();
    memor.cpy(&(MemoriaCfg){.dst = answer->url, .src = args->work_state->hop.url, .bytes = EMBED_SIZEOF(answer->url)});
    answer->status = 0u;
    answer->reason.size = 0ULL;
    answer->version.size = 0ULL;
    answer->headers = 0u;
    answer->head_used = 0ULL;
    answer->body = (const unsigned char *)args->work_state->raw.out;
    answer->size = 0ULL;
    answer->cut = 0;
    answer->binary = 0;
    memor.set(&(MemoriaCfg){.dst = &answer->times, .val = 0, .bytes = EMBED_SIZEOF(answer->times)});
    const unsigned long long copy_length =
        (args->size < EMBED_SIZEOF(answer->failed)) ? args->size : (EMBED_SIZEOF(answer->failed) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = answer->failed, .src = args->failed, .bytes = (embed_word)copy_length});
    answer->failed[copy_length] = '\0';
    answer->has_failed = 1;
}

// whether the hop goes on to where the answer's Location says, with the hop made the one that goes there where it does
EMBED_INLINE int send_redirect(const RequestsSendCtx *args)
{
    CliRequestsWorkState *const work_state = args->work_state;
    CliRequestsAnswer *const answer = &work_state->answer;
    const unsigned int status = answer->status;
    const CliRequestsText *const location = EMBED_CALL(cli_requests_name_answer_internal.header,
                                                       CliRequestsNameAnswerCtx, .answer = answer, .name = "Location");
    const int moved = (status == 301u) || (status == 302u) || (status == 303u) || (status == 307u) || (status == 308u);
    if (!args->sent->redirect || answer->has_failed || !moved || (answer->redirects == CLI_REQUESTS_REDIRECTS) ||
        (location == EMBED_NULL))
    {
        return 0;
    }
    char next_url[CLI_REQUESTS_ADDRESS];
    VerbaLinea next = {next_url, EMBED_SIZEOF(next_url), 0ULL};
    EMBED_CALL(cli_requests_out_base_internal.join, CliRequestsOutBaseCtx, .base_text = work_state->hop.url,
               .location = answer->head + location->at, .out = &next);
    if (mmgr_line_finish(&next) == 0ULL)
    {
        return 0;
    }
    answer->redirect_status[answer->redirects] = status;
    memor.cpy(&(MemoriaCfg){.dst = answer->redirect_url[answer->redirects],
                            .src = work_state->hop.url,
                            .bytes = EMBED_SIZEOF(work_state->hop.url)});
    answer->redirects += 1u;
    memor.cpy(&(MemoriaCfg){.dst = work_state->hop.url, .src = next_url, .bytes = EMBED_SIZEOF(work_state->hop.url)});
    const int posted =
        cellul.eq(&(CatenaFinitaCfg){.src = work_state->hop.method, .other = "POST", .cap = CLI_REQUESTS_NAME});
    if ((status != 303u) && !(((status == 301u) || (status == 302u)) && posted))
    {
        return 1;
    }
    // the hop goes on as a GET with no body, and with no header that tells of a body
    memor.cpy(&(MemoriaCfg){.dst = work_state->hop.method, .src = "GET", .bytes = 4u});
    work_state->hop.body_size = 0ULL;
    unsigned int header_count = 0u;
    for (unsigned int at = 0u; at < work_state->hop.headers; at += 1u)
    {
        const char *const name = work_state->hop.header_name[at];
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_REQUESTS_NAME});
        const int dropped =
            ((size == 12u) && EMBED_CALL(cli_requests_text_size_needle_internal.contains, CliRequestsTextSizeNeedleCtx,
                                         .text = name, .size = size, .needle = "content-type")) ||
            ((size == 14u) && EMBED_CALL(cli_requests_text_size_needle_internal.contains, CliRequestsTextSizeNeedleCtx,
                                         .text = name, .size = size, .needle = "content-length"));
        if (!dropped && (header_count != at))
        {
            memor.cpy(&(MemoriaCfg){.dst = work_state->hop.header_name[header_count],
                                    .src = work_state->hop.header_name[at],
                                    .bytes = EMBED_SIZEOF(work_state->hop.header_name[at])});
            memor.cpy(&(MemoriaCfg){.dst = work_state->hop.header_value[header_count],
                                    .src = work_state->hop.header_value[at],
                                    .bytes = EMBED_SIZEOF(work_state->hop.header_value[at])});
        }
        header_count += dropped ? 0u : 1u;
    }
    work_state->hop.headers = header_count;
    return 1;
}

void cli_requests_send(const CliRequestsSentCtx *args)
{
    const unsigned long long began = clock_microseconds();
    CliRequestsWorkState *const work_state = args->work_state;
    if (&work_state->hop != args->sent)
    {
        memor.cpy(&(MemoriaCfg){.dst = &work_state->hop, .src = args->sent, .bytes = EMBED_SIZEOF(work_state->hop)});
    }
    work_state->answer.redirects = 0u;
    do
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        work_state->answer.has_failed = 0;
        if (!EMBED_CALL(cli_requests_err_msg_work_state_internal.once, CliRequestsErrMsgWorkStateCtx,
                        .work_state = work_state, .verify = args->verify, .err_msg = &err_msg))
        {
            EMBED_CALL(send_fail, RequestsSendCtx, .work_state = work_state, .failed = why, .size = err_msg.at);
        }
    } while (EMBED_CALL(send_redirect, RequestsSendCtx, .sent = args->sent, .work_state = work_state));
    work_state->answer.times.total = (double)((clock_microseconds() - began + 50u) / 100u) / 10.0;
}

int cli_requests_sent_at(const CliRequestsTextCfg *args)
{
    CliRequestsWorkState *const work_state = cli_requests_work_state_alloc();
    char key[CLI_REQUESTS_ADDRESS + CLI_REQUESTS_NAME];
    VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
    int sent = EMBED_CALL(cli_requests_text_internal.ready, CliRequestsTextCtx, .root = args->root, .path = args->path,
                          .text = args->text, .size = args->size, .line_u64 = args->line, .env = args->env,
                          .sent_out = &work_state->sent, .body = &work_state->body, .key = &key_line,
                          .err_msg = args->err_msg);
    if (sent && !mmgr_line_ok(&key_line))
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-send.request-larger-than-impero"));
        sent = 0;
    }
    if (sent)
    {
        EMBED_CALL(cli_requests_sent_internal.send, CliRequestsSentCtx, .sent = &work_state->sent,
                   .verify = EMBED_CALL(cli_requests_err_msg_root_internal.verifies, CliRequestsErrMsgRootCtx,
                                        .root = args->root, .path = args->path, .env = args->env),
                   .work_state = work_state);
        sent = EMBED_CALL(cli_requests_err_msg_internal.history_save, CliRequestsErrMsgCtx, .root = args->root,
                          .path = args->path, .key_text = key, .key_size = key_line.at, .answer = &work_state->answer,
                          .sent = &work_state->sent, .err_msg = args->err_msg);
    }
    if (sent)
    {
        EMBED_CALL(cli_requests_out_internal.answer_write, CliRequestsOutCtx, .answer = &work_state->answer,
                   .sent = &work_state->sent, .max = 0xffffffffffffffffULL, .out = args->out);
    }
    EMBED_CALL(cli_requests_size_err_msg_internal.capacity_free, CliRequestsSizeErrMsgCtx, .work_state = work_state);
    return sent;
}

// `text` put into `field` of a request ready to go, `capacity` bytes with its 0. 1, or 0 where it does not fit
EMBED_INLINE int send_field_put(const RequestsSendCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = args->capacity});
    if (size >= args->capacity)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->field, .src = args->text, .bytes = (embed_word)(size + 1ULL)});
    return 1;
}

// the request `asked` made ready in the work state, its texts copied into the fields of the request. 1, or 0 where a
// text does not fit its field
EMBED_INLINE int send_ready(const RequestsSendCtx *args)
{
    const CliRequestsSendCfg *const asked = args->asked;
    CliRequestsWorkState *const work_state = args->work_state;
    CliRequestsSent *const sent = &work_state->sent;
    int fits = (asked->headers <= CLI_REQUESTS_HEADERS) && (asked->body_size <= CLI_REQUESTS_BODY) &&
               EMBED_CALL(send_field_put, RequestsSendCtx, .field = sent->method,
                          .capacity = EMBED_SIZEOF(sent->method), .text = asked->method) &&
               EMBED_CALL(send_field_put, RequestsSendCtx, .field = sent->url, .capacity = EMBED_SIZEOF(sent->url),
                          .text = asked->url);
    for (unsigned int at = 0u; fits && (at < asked->headers); at += 1u)
    {
        fits = EMBED_CALL(send_field_put, RequestsSendCtx, .field = sent->header_name[at],
                          .capacity = EMBED_SIZEOF(sent->header_name[at]), .text = asked->header_name[at]) &&
               EMBED_CALL(send_field_put, RequestsSendCtx, .field = sent->header_value[at],
                          .capacity = EMBED_SIZEOF(sent->header_value[at]), .text = asked->header_value[at]);
    }
    sent->headers = fits ? asked->headers : 0u;
    work_state->body.at = 0ULL;
    mmgr_line_put_n(&work_state->body, asked->body, asked->body_size);
    sent->body = work_state->body.out;
    sent->body_size = asked->body_size;
    sent->redirect = 1;
    return fits && mmgr_line_ok(&work_state->body);
}

int cli_requests_sent(const CliRequestsSendCfg *args)
{
    CliRequestsWorkState *const work_state = cli_requests_work_state_alloc();
    const int fits = EMBED_CALL(send_ready, RequestsSendCtx, .asked = args, .work_state = work_state);
    if (fits)
    {
        EMBED_CALL(cli_requests_sent_internal.send, CliRequestsSentCtx, .sent = &work_state->sent, .verify = 1,
                   .work_state = work_state);
    }
    const CliRequestsAnswer *const answer = &work_state->answer;
    const int answered = fits && !answer->has_failed;
    if (!fits)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-send.request-larger-than-impero"));
    }
    else if (!answered)
    {
        mmgr_line_put(args->err_msg, answer->failed);
    }
    else
    {
        EMBED_CALL(cli_requests_out_internal.answer_write, CliRequestsOutCtx, .answer = answer,
                   .sent = &work_state->sent, .max = 0xffffffffffffffffULL, .out = args->out);
    }
    EMBED_CALL(cli_requests_size_err_msg_internal.capacity_free, CliRequestsSizeErrMsgCtx, .work_state = work_state);
    return answered;
}
