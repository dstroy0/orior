// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_http.c: one request sent over HTTP/1.1 from this process, through the system's TLS for https, and its answer
// read whole. The call passes over each answer of 1xx but 101. It reads a chunked body, one of a length, and one to the
// connection's end, at max CLI_REQUESTS_BODY of it, with the rest cut. Also gzip and deflate undone, and how long each
// part took
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/network/tls/tls.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "requests_internal.h"

// A connection: its socket, its TLS session where it is https, and the work state that the call reads its bytes into
typedef struct
{
    Socket socket;
    Tls *tls;
    CliRequestsWorkState *work_state;
} HttpConnection;
// how long a connection may take to open, and an answer to come, in milliseconds
#define CLI_REQUESTS_CONNECTING 15000u
#define CLI_REQUESTS_ANSWERING 60000u

// the longest line of a head, and the max read from the connection at once
#define CLI_REQUESTS_LINE (64u << 10u)
#define CLI_REQUESTS_CHUNK (16u << 10u)
EMBED_STATIC_ASSERT(CLI_REQUESTS_READ_STATE > CLI_REQUESTS_LINE + CLI_REQUESTS_CHUNK,
                    "CLI_REQUESTS_READ_STATE must hold the longest line and one read past it");

typedef struct
{
    unsigned long long microseconds;
    HttpConnection *connection;
    VerbaLinea *err_msg;
    unsigned long long *line;
    unsigned long long *size;
    CliRequestsWorkState *work_state;
    unsigned long long put;
    unsigned long long length;
    int *cut;
    unsigned long long step;
    const char *host;
    const char *id;
    const char *name;
    const unsigned char *text;
} RequestsHttpCtx;
// microseconds as milliseconds to a tenth, as Rust's (secs * 10000).round() / 10 has them
EMBED_INLINE double http_millis(const RequestsHttpCtx *args)
{
    return (double)((args->microseconds + 50u) / 100u) / 10.0;
}

// the message `id` into `err_msg`, with the `length` bytes of `text` as a JSON string for its value `name`
EMBED_INLINE void http_quoted_err(const RequestsHttpCtx *args)
{
    char quoted[ERR_MSG_MAX_LEN];
    VerbaLinea quoted_line = {quoted, EMBED_SIZEOF(quoted), 0ULL};
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &quoted_line,
               .text_bytes = args->text, .length = args->length);
    const char *const value = (mmgr_line_finish(&quoted_line) != 0ULL) ? quoted : "";
    command_line_message_put(
        &(MessageCfg){.id = args->id, .out = args->err_msg, .names = &args->name, .values = &value, .count = 1u});
}

// more read from the connection after what the work state holds: 1 where some came, 0 at its end, -1 with why given
EMBED_INLINE int http_fill(const RequestsHttpCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    CliRequestsWorkState *const work_state = args->connection->work_state;
    if (work_state->start > 0u)
    {
        memor.move_down(&(MemoriaCfg){.dst = work_state->read_state,
                                      .src = work_state->read_state + work_state->start,
                                      .bytes = (embed_word)(work_state->end - work_state->start)});
        work_state->end -= work_state->start;
        work_state->start = 0ULL;
    }
    const long long read =
        (args->connection->tls != EMBED_NULL)
            ? EMBED_CALL(tls_out.read, TlsOutCfg, .tls = args->connection->tls,
                         .out = work_state->read_state + work_state->end, .capacity = CLI_REQUESTS_CHUNK,
                         .err_msg = err_msg)
            : EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &args->connection->socket,
                         .bytes_out = work_state->read_state + work_state->end, .capacity = CLI_REQUESTS_CHUNK);
    if (read == SOCKET_WAITED)
    {
        mmgr_line_put(err_msg, command_line_message("requests-http.no-answer-within"));
        return -1;
    }
    if ((read == SOCKET_FAILED) && (args->connection->tls == EMBED_NULL))
    {
        mmgr_line_put(err_msg, command_line_message("requests-http.read-failed"));
    }
    if (read < 0)
    {
        return -1;
    }
    // a count read is not negative here and is at max CLI_REQUESTS_CHUNK
    work_state->end += (unsigned long long)read;
    return read > 0;
}

// the next line of the head, its CRLF taken off, `*size` bytes at `*line` of the read state, taken. 1, or 0 with why
// given. The line stands until the next read
EMBED_INLINE int http_line(const RequestsHttpCtx *args)
{
    unsigned long long *line = args->line;
    unsigned long long *size = args->size;
    CliRequestsWorkState *const work_state = args->connection->work_state;
    unsigned long long looked = work_state->start;
    for (;;)
    {
        const unsigned long long ended =
            EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = (const char *)work_state->read_state,
                       .at = looked, .size = work_state->end, .first = '\r', .second = '\n');
        looked =
            (ended < work_state->end) ? ended : ((work_state->end > (looked + 1u)) ? (work_state->end - 1u) : looked);
        if (looked + 1u < work_state->end)
        {
            *line = work_state->start;
            *size = looked - work_state->start;
            work_state->start = looked + 2u;
            return 1;
        }
        const unsigned long long seen = looked - work_state->start;
        const int filled = (work_state->end - work_state->start <= CLI_REQUESTS_LINE) ? http_fill(args) : 0;
        if (filled <= 0)
        {
            if (filled == 0)
            {
                mmgr_line_put(args->err_msg, command_line_message("requests-http.ended-in-headers"));
            }
            return 0;
        }
        looked = work_state->start + seen;
    }
}

// `put` bytes of the body from the read state put after the `*size` in `raw`, and `*size` raised. 1, or 0 with why
// given where the line is full
EMBED_INLINE int http_put(const RequestsHttpCtx *args)
{
    unsigned long long *size = args->size;
    mmgr_line_put_n(&args->work_state->raw, (const char *)args->work_state->read_state + args->work_state->start,
                    args->put);
    if (!mmgr_line_ok(&args->work_state->raw))
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-http.body-not-stored"));
        return 0;
    }
    *size += args->put;
    return 1;
}

// `length` bytes of the body read. Those that fit in CLI_REQUESTS_BODY go after the `*size` in `raw`. The call sets
// `*cut` where any did not fit. 1, or 0 with why given
EMBED_INLINE int http_exactly(const RequestsHttpCtx *args)
{
    int *cut = args->cut;
    CliRequestsWorkState *const work_state = args->connection->work_state;
    unsigned long long left = args->length;
    while (left > 0u)
    {
        const int filled = (work_state->start == work_state->end) ? http_fill(args) : 1;
        if (filled <= 0)
        {
            if (filled == 0)
            {
                mmgr_line_put(args->err_msg, command_line_message("requests-http.ended-before-length"));
            }
            return 0;
        }
        const unsigned long long buffered = work_state->end - work_state->start;
        const unsigned long long take = (left < buffered) ? left : buffered;
        const unsigned long long fits = CLI_REQUESTS_BODY - *args->size;
        const unsigned long long put = (take < fits) ? take : fits;
        if (!EMBED_CALL(http_put, RequestsHttpCtx, .work_state = work_state, .put = put, .size = args->size,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        *cut = *cut || (take > fits);
        work_state->start += take;
        left -= take;
    }
    return 1;
}

// the body read to the connection's end, and cut once it passes CLI_REQUESTS_BODY. 1, or 0 with why given
EMBED_INLINE int http_to_end(const RequestsHttpCtx *args)
{
    int *cut = args->cut;
    CliRequestsWorkState *const work_state = args->connection->work_state;
    for (;;)
    {
        const unsigned long long buffered = work_state->end - work_state->start;
        const unsigned long long fits = CLI_REQUESTS_BODY - *args->size;
        const unsigned long long put = (buffered < fits) ? buffered : fits;
        if (!EMBED_CALL(http_put, RequestsHttpCtx, .work_state = work_state, .put = put, .size = args->size,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        work_state->start = work_state->end;
        if (buffered > fits)
        {
            *cut = 1;
            return 1;
        }
        const int filled = http_fill(args);
        if (filled <= 0)
        {
            return filled == 0;
        }
    }
}

// a chunked body read, with its trailer passed over. 1, or 0 with why given
EMBED_INLINE int http_chunk(const RequestsHttpCtx *args)
{
    unsigned long long *size = args->size;
    const unsigned char *const read_state = args->connection->work_state->read_state;
    for (;;)
    {
        unsigned long long line = 0ULL;
        unsigned long long length = 0ULL;
        if (!EMBED_CALL(http_line, RequestsHttpCtx, .connection = args->connection, .line = &line, .size = &length,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        const char *const text = (const char *)read_state + line;
        unsigned long long start = 0ULL;
        unsigned long long end = length;
        const char *const semicolon = memor.chr(&(MemoriaCfg){.src = text, .val = ';', .bytes = (embed_word)length});
        end = (semicolon != EMBED_NULL) ? (unsigned long long)(semicolon - text) : end;
        EMBED_CALL(cli_requests_text_start_internal.trim, CliRequestsTextStartCtx, .text = text, .start = &start,
                   .end = &end);
        unsigned long long chunk = 0ULL;
        if (!EMBED_CALL(cli_requests_text_size_base_internal.number, CliRequestsTextSizeBaseCtx, .text = text + start,
                        .size = end - start, .base = 16u, .max = 0xffffffffffffffffULL, .value_u64s = &chunk))
        {
            EMBED_CALL(http_quoted_err, RequestsHttpCtx, .err_msg = args->err_msg, .id = "requests-http.chunk-size",
                       .name = "line", .text = read_state + line, .length = length);
            return 0;
        }
        if (chunk == 0u)
        {
            do
            {
                if (!EMBED_CALL(http_line, RequestsHttpCtx, .connection = args->connection, .line = &line,
                                .size = &length, .err_msg = args->err_msg))
                {
                    return 0;
                }
            } while (length > 0u);
            return 1;
        }
        if (!EMBED_CALL(http_exactly, RequestsHttpCtx, .connection = args->connection, .length = chunk, .size = size,
                        .cut = args->cut, .err_msg = args->err_msg) ||
            !EMBED_CALL(http_line, RequestsHttpCtx, .connection = args->connection, .line = &line, .size = &length,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
    }
}

// the head of the answer read, with an answer of 1xx but 101 passed over, and the wait for its first line timed from
// `step`. 1, or 0 with why given
EMBED_INLINE int http_head(const RequestsHttpCtx *args)
{
    CliRequestsAnswer *const answer = &args->connection->work_state->answer;
    const unsigned char *const read_state = args->connection->work_state->read_state;
    do
    {
        unsigned long long line = 0ULL;
        unsigned long long length = 0ULL;
        if (!EMBED_CALL(http_line, RequestsHttpCtx, .connection = args->connection, .line = &line, .size = &length,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        answer->times.wait =
            EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = clock_microseconds() - args->step);
        const char *const text = (const char *)read_state + line;
        const char *const space = memor.chr(&(MemoriaCfg){.src = text, .val = ' ', .bytes = (embed_word)length});
        const unsigned long long version = (space != EMBED_NULL) ? (unsigned long long)(space - text) : length;
        const char *const code = (space != EMBED_NULL) ? (space + 1) : EMBED_NULL;
        const char *const after =
            (code != EMBED_NULL)
                ? memor.chr(&(MemoriaCfg){.src = code, .val = ' ', .bytes = (embed_word)(text + length - code)})
                : EMBED_NULL;
        const unsigned long long code_size =
            (code == EMBED_NULL) ? 0ULL
                                 : (unsigned long long)(((after != EMBED_NULL) ? after : (text + length)) - code);
        unsigned long long status = 0ULL;
        if ((code == EMBED_NULL) ||
            !EMBED_CALL(cli_requests_text_size_base_internal.number, CliRequestsTextSizeBaseCtx, .text = code,
                        .size = code_size, .base = 10u, .max = 65535u, .value_u64s = &status))
        {
            EMBED_CALL(http_quoted_err, RequestsHttpCtx, .err_msg = args->err_msg, .id = "requests-http.no-status-line",
                       .name = "line", .text = read_state + line, .length = length);
            return 0;
        }
        // a status read is at max 65535
        answer->status = (unsigned int)status;
        answer->headers = 0u;
        answer->head_used = 0ULL;
        const unsigned long long reason = (after != EMBED_NULL) ? (unsigned long long)(after + 1 - text) : length;
        int read_ok = EMBED_CALL(cli_requests_text_size_answer_internal.head_store, CliRequestsTextSizeAnswerCtx,
                                 .answer_out = answer, .text = text, .size = version, .text_span = &answer->version) &&
                      EMBED_CALL(cli_requests_text_size_answer_internal.head_store, CliRequestsTextSizeAnswerCtx,
                                 .answer_out = answer, .text = text + reason, .size = length - reason,
                                 .text_span = &answer->reason);
        while (read_ok)
        {
            if (!EMBED_CALL(http_line, RequestsHttpCtx, .connection = args->connection, .line = &line, .size = &length,
                            .err_msg = args->err_msg))
            {
                return 0;
            }
            if (length == 0u)
            {
                break;
            }
            read_ok = EMBED_CALL(cli_requests_size_answer_internal.head_line, CliRequestsSizeAnswerCtx,
                                 .answer_out = answer, .line = (const char *)read_state + line, .size = length);
        }
        if (!read_ok)
        {
            mmgr_line_put(args->err_msg, command_line_message("requests-http.head-too-large"));
            return 0;
        }
    } while ((answer->status >= 100u) && (answer->status < 200u) && (answer->status != 101u));
    return 1;
}

// the request written whole, its head and then its body. 1, or 0 with why given
EMBED_INLINE int http_write(const RequestsHttpCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    const CliRequestsWorkState *const work_state = args->connection->work_state;
    char *const head_cell = g_platform_guard->temporary_buf_alloc(CLI_REQUESTS_HEAD_CAPACITY, g_requests_owner);
    if (head_cell == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("requests-http.head-not-stored"));
        return 0;
    }
    VerbaLinea head = mmgr_line_over(head_cell, CLI_REQUESTS_HEAD_CAPACITY);
    EMBED_CALL(cli_requests_out_hop_internal.head_write, CliRequestsOutHopCtx, .hop = &work_state->hop,
               .address_read = &work_state->address, .out = &head);
    int written = mmgr_line_ok(&head);
    if (!written)
    {
        mmgr_line_put(err_msg, command_line_message("requests-http.request-larger-than-impero"));
    }
    else if (args->connection->tls != EMBED_NULL)
    {
        written = EMBED_CALL(tls_data.written, TlsDataCfg, .tls = args->connection->tls, .data = head.out,
                             .size = head.at, .err_msg = err_msg) &&
                  EMBED_CALL(tls_data.written, TlsDataCfg, .tls = args->connection->tls, .data = work_state->hop.body,
                             .size = work_state->hop.body_size, .err_msg = err_msg);
    }
    else if (!EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &args->connection->socket,
                         .bytes = head.out, .size = head.at) ||
             !EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &args->connection->socket,
                         .bytes = work_state->hop.body, .size = work_state->hop.body_size))
    {
        const char *const value = args->host;
        command_line_message_put(&(MessageCfg){.id = "requests-http.not-sent",
                                               .out = err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = &value,
                                               .count = 1u});
        written = 0;
    }
    // the headers of a request can carry a secret, and the pool leaves a cell as it is
    mmgr_buf_zero(head.out, head.at);
    g_platform_guard->buf_release(head_cell, g_requests_owner);
    return written;
}

// the answer's body read as its head says it comes, its bytes as they came into `raw`, `*size` of them. 1, or 0 with
// why given
EMBED_INLINE int http_body(const RequestsHttpCtx *args)
{
    unsigned long long *size = args->size;
    CliRequestsAnswer *const answer = &args->connection->work_state->answer;
    const unsigned int status = answer->status;
    const int empty =
        (cellul.eq(&(CatenaFinitaCfg){
            .src = args->connection->work_state->hop.method, .other = "HEAD", .cap = CLI_REQUESTS_NAME})) ||
        (status == 204u) || (status == 304u) || ((status >= 100u) && (status < 200u));
    const CliRequestsText *const encoding =
        EMBED_CALL(cli_requests_name_answer_internal.header, CliRequestsNameAnswerCtx, .answer = answer,
                   .name = "Transfer-Encoding");
    const CliRequestsText *const length = EMBED_CALL(cli_requests_name_answer_internal.header, CliRequestsNameAnswerCtx,
                                                     .answer = answer, .name = "Content-Length");
    unsigned long long count = 0ULL;
    int cut = 0;
    int read = 1;
    *size = 0ULL;
    args->connection->work_state->raw.at = 0ULL;
    if (empty)
    {
        read = 1;
    }
    else if ((encoding != EMBED_NULL) &&
             EMBED_CALL(cli_requests_text_size_needle_internal.contains, CliRequestsTextSizeNeedleCtx,
                        .text = answer->head + encoding->at, .size = encoding->size, .needle = "chunked"))
    {
        read = EMBED_CALL(http_chunk, RequestsHttpCtx, .connection = args->connection, .size = size, .cut = &cut,
                          .err_msg = args->err_msg);
    }
    else if ((length != EMBED_NULL) &&
             EMBED_CALL(cli_requests_text_size_base_internal.number, CliRequestsTextSizeBaseCtx,
                        .text = answer->head + length->at, .size = length->size, .base = 10u,
                        .max = 0xffffffffffffffffULL, .value_u64s = &count))
    {
        read = EMBED_CALL(http_exactly, RequestsHttpCtx, .connection = args->connection, .length = count, .size = size,
                          .cut = &cut, .err_msg = args->err_msg);
    }
    else
    {
        read = EMBED_CALL(http_to_end, RequestsHttpCtx, .connection = args->connection, .size = size, .cut = &cut,
                          .err_msg = args->err_msg);
    }
    answer->cut = cut;
    answer->body = (const unsigned char *)args->connection->work_state->raw.out;
    answer->size = *size;
    return read;
}

int cli_requests_once(const CliRequestsErrMsgWorkStateCtx *args)
{
    const unsigned long long began = clock_microseconds();
    CliRequestsWorkState *const work_state = args->work_state;
    const CliRequestsSent *const hop = &work_state->hop;
    CliRequestsAnswer *const answer = &work_state->answer;
    const int taken = EMBED_CALL(cli_requests_err_msg_url_internal.address, CliRequestsErrMsgUrlCtx, .url = hop->url,
                                 .address = &work_state->address, .err_msg = args->err_msg);
    const char *const host = work_state->address.host;
    const int secure = work_state->address.secure;
    // what the reach is for, as the log of the network and its refusal name it
    char purpose[CLI_REQUESTS_NAME + 64u];
    VerbaLinea purpose_line = {purpose, EMBED_SIZEOF(purpose), 0ULL};
    const char *const method = hop->method;
    command_line_message_put(&(MessageCfg){.id = "requests-http.method-request",
                                           .out = &purpose_line,
                                           .names = (const char *const[]){"method"},
                                           .values = &method,
                                           .count = 1u});
    (void)mmgr_line_finish(&purpose_line);
    if (!taken || !EMBED_CALL(net_address.reach, NetAddressCfg, .address = hop->url, .purpose = purpose,
                              .err_msg = args->err_msg))
    {
        return 0;
    }
    answer->status = 0u;
    answer->headers = 0u;
    answer->head_used = 0ULL;
    work_state->raw.at = 0ULL;
    answer->body = (const unsigned char *)work_state->raw.out;
    answer->size = 0ULL;
    answer->cut = 0;
    answer->binary = 0;
    memor.set(&(MemoriaCfg){.dst = &answer->times, .val = 0, .bytes = EMBED_SIZEOF(answer->times)});
    work_state->start = 0ULL;
    work_state->end = 0ULL;
    HttpConnection connection = {{0ULL}, EMBED_NULL, work_state};
    unsigned long long resolved = 0ULL;
    unsigned long long step = clock_microseconds();
    if (!EMBED_CALL(err_msg_internal.socket_connected_time, ErrMsgCtx, .sock_out = &connection.socket, .host = host,
                    .port = work_state->address.port, .milliseconds = CLI_REQUESTS_CONNECTING, .resolved = &resolved,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    answer->times.resolve = EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = resolved);
    answer->times.connect =
        EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = clock_microseconds() - step - resolved);
    EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = &connection.socket, .milliseconds = CLI_REQUESTS_ANSWERING);
    EMBED_CALL(sock_internal.socket_write_wait, SockCtx, .sock = &connection.socket,
               .milliseconds = CLI_REQUESTS_ANSWERING);
    step = clock_microseconds();
    connection.tls = secure ? EMBED_CALL(tls_table.connect, TlsCfg, .socket = &connection.socket, .host = host,
                                         .verify = args->verify, .err_msg = args->err_msg)
                            : EMBED_NULL;
    int done = !secure || (connection.tls != EMBED_NULL);
    answer->times.tls =
        secure ? EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = clock_microseconds() - step) : 0.0;
    step = clock_microseconds();
    done = done &&
           EMBED_CALL(http_write, RequestsHttpCtx, .connection = &connection, .host = host, .err_msg = args->err_msg) &&
           EMBED_CALL(http_head, RequestsHttpCtx, .connection = &connection, .step = step, .err_msg = args->err_msg);
    step = clock_microseconds();
    unsigned long long size = 0ULL;
    done = done &&
           EMBED_CALL(http_body, RequestsHttpCtx, .connection = &connection, .size = &size, .err_msg = args->err_msg);
    answer->times.read = EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = clock_microseconds() - step);
    if (connection.tls != EMBED_NULL)
    {
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = connection.tls);
    }
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &connection.socket);
    if (!done || (!answer->cut && !EMBED_CALL(cli_requests_size_err_msg_internal.decode, CliRequestsSizeErrMsgCtx,
                                              .work_state = work_state, .size = size, .err_msg = args->err_msg)))
    {
        return 0;
    }
    answer->binary = !EMBED_CALL(cli_requests_name_answer_internal.is_text, CliRequestsNameAnswerCtx, .answer = answer);
    answer->times.total = EMBED_CALL(http_millis, RequestsHttpCtx, .microseconds = clock_microseconds() - began);
    answer->at = wall_milliseconds();
    memor.cpy(&(MemoriaCfg){.dst = answer->url, .src = hop->url, .bytes = EMBED_SIZEOF(answer->url)});
    return 1;
}
