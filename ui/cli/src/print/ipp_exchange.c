// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ipp_exchange.c: an ipp:// address read, and a message exchanged with a printer over HTTP/1.1. The call reads its
// answer whole as the printer sends it: by its length, in chunks, or to the end
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "ipp.h"

// the max bytes of a printer's answer, its HTTP head and its body together. Also the bytes that the call writes an
// answer and an encoded request in, and the capacity made for each read of the answer
#define CLI_IPP_ANSWER (1u << 22u)

#define CLI_IPP_REQUEST_CAPACITY (1ULL << 20u)

typedef struct
{
    const char *text;
    const char *prefix;
    const char *from;
    const char *to;
    unsigned int *port;
    unsigned long long length;
    const char *word_text;
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long at;
    unsigned long long *stop;
    const unsigned char *from_bytes;
    const unsigned char *to_bytes;
    unsigned long long *size_pointer;
    const Socket *socket;
    const char *host;
    unsigned int port_value;
    const char *path;
    const CliIppMessage *request;
    const unsigned char *document;
    unsigned long long read;
    int chunked;
    int has_length;
    VerbaLinea *err_msg;
    const char *uri;
    CliIppMessage *answer;
    unsigned char *answer_bytes;
    unsigned char **answer_out;
} IppExchangeCtx;
// the text `prefix` begins `text` with, where it does: what follows it, else EMBED_NULL
EMBED_INLINE const char *cli_after(const IppExchangeCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->prefix, .cap = POOL_BYTES});
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->text, .other_pointer = args->prefix,
                      .size = length)
               ? (args->text + length)
               : EMBED_NULL;
}

// a port as the address writes it: 1, or 0 where it writes none
EMBED_INLINE int cli_port(const IppExchangeCtx *args)
{
    unsigned int *port = args->port;
    unsigned long long value = 0ULL;
    if (args->from == args->to)
    {
        return 0;
    }
    for (const char *at = args->from; at < args->to; at += 1)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]})))
        {
            return 0;
        }
        value = (value * 10ULL) + (unsigned long long)(at[0] - '0');
        if (value > 0xffffULL)
        {
            return 0;
        }
    }
    // checked against the max 16 bits represent above
    *port = (unsigned int)value;
    return 1;
}

// why an address with a host or a path past its room goes unread
EMBED_INLINE void cli_address_long(const IppExchangeCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "ipp-exchange.address-too-long",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"uri"},
                                           .values = (const char *const[]){args->uri},
                                           .count = 1u});
}

int cli_ipp_address(const CliIppErrMsgCfg *args)
{
    unsigned int *port = args->port;
    const char *rest = EMBED_CALL(cli_after, IppExchangeCtx, .text = args->uri, .prefix = "ipp://");
    if ((rest == EMBED_NULL) &&
        (EMBED_CALL(cli_after, IppExchangeCtx, .text = args->uri, .prefix = "ipps://") != EMBED_NULL))
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.takes-only-encrypted-ipp",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"uri"},
                                               .values = (const char *const[]){args->uri},
                                               .count = 1u});
        return 0;
    }
    rest = (rest != EMBED_NULL) ? rest : EMBED_CALL(cli_after, IppExchangeCtx, .text = args->uri, .prefix = "http://");
    if (rest == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.not-ipp-address",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"uri"},
                                               .values = (const char *const[]){args->uri},
                                               .count = 1u});
        return 0;
    }
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES, .byte = '/'});
    const char *const end =
        (slash != EMBED_NULL) ? slash : (rest + cellul.len(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES}));
    // a path that fills its room has no end within it, and the copy would pass it
    if ((slash != EMBED_NULL) && (cellul.len(&(CatenaFinitaCfg){.src = slash, .cap = PATH_MAX_LEN}) == PATH_MAX_LEN))
    {
        EMBED_CALL(cli_address_long, IppExchangeCtx, .uri = args->uri, .err_msg = args->err_msg);
        return 0;
    }
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = args->path, .src = (slash != EMBED_NULL) ? slash : "/", .cap = PATH_MAX_LEN});
    VerbaLinea named = {args->host, PATH_MAX_LEN, 0ULL};
    *port = 631u;
    if (rest[0] == '[')
    {
        const char *close = rest + 1;
        close += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = close, .at = 0ULL,
                            .size = (unsigned long long)(end - close), .set = "]");
        if (close == end)
        {
            command_line_message_put(&(MessageCfg){.id = "ipp-exchange.address-does-not-close",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"uri"},
                                                   .values = (const char *const[]){args->uri},
                                                   .count = 1u});
            return 0;
        }
        mmgr_line_put_n(&named, rest + 1, (unsigned long long)(close - rest - 1));
        mmgr_line_finish(&named);
        if (!mmgr_line_ok(&named))
        {
            EMBED_CALL(cli_address_long, IppExchangeCtx, .uri = args->uri, .err_msg = args->err_msg);
            return 0;
        }
        if (((close + 1) < end) && (close[1] == ':') &&
            !EMBED_CALL(cli_port, IppExchangeCtx, .from = close + 2, .to = end, .port = port))
        {
            *port = 631u;
        }
        return 1;
    }
    const char *colon = EMBED_NULL;
    for (const char *at = rest; at < end; at += 1)
    {
        colon = (at[0] == ':') ? at : colon;
    }
    mmgr_line_put_n(&named, rest, (unsigned long long)(((colon != EMBED_NULL) ? colon : end) - rest));
    mmgr_line_finish(&named);
    if (!mmgr_line_ok(&named))
    {
        EMBED_CALL(cli_address_long, IppExchangeCtx, .uri = args->uri, .err_msg = args->err_msg);
        return 0;
    }
    if ((colon != EMBED_NULL) && !EMBED_CALL(cli_port, IppExchangeCtx, .from = colon + 1, .to = end, .port = port))
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.no-port",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"uri"},
                                               .values = (const char *const[]){args->uri},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// whether `length` bytes at `text` are `word` in ASCII's either case
EMBED_INLINE int executables_same(const IppExchangeCtx *args)
{
    return EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .size = args->length, .one = args->text,
                      .other_pointer = args->word_text);
}

// the line of the answer from `at`, its end into `stop` with its spaces after it left off. Where the next starts, or
// the answer's size where it has no end
EMBED_INLINE unsigned long long cli_line(const IppExchangeCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long at = args->at;
    unsigned long long *stop = args->stop;
    unsigned long long end = at;
    end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)args->bytes, .at = end,
                     .size = size, .set = "\n");
    *stop = end;
    *stop = (at + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                             .text = (const char *)(args->bytes + at), .at = *stop - at, .set = "\r \t"));
    return (end < size) ? (end + 1ULL) : size;
}

// a number of hex digits from `from` to `to`, up to a `;`: 1, or 0 where it writes none
EMBED_INLINE int cli_chunk_size(const IppExchangeCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned long long value = 0ULL;
    const unsigned char *at = args->from_bytes;
    at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)at, .at = 0ULL,
                     .size = (unsigned long long)(args->to_bytes - at), .set = " \t");
    const unsigned char *const digits = at;
    for (; (at < args->to_bytes) && (at[0] != ';') && (at[0] != ' '); at += 1)
    {
        unsigned int digit;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]}))
        {
            digit = (unsigned int)(at[0] - '0');
        }
        else if ((at[0] >= 'a') && (at[0] <= 'f'))
        {
            digit = (unsigned int)(at[0] - 'a') + 10u;
        }
        else if ((at[0] >= 'A') && (at[0] <= 'F'))
        {
            digit = (unsigned int)(at[0] - 'A') + 10u;
        }
        else
        {
            digit = 16u;
        }
        if ((digit == 16u) || (value > (CLI_IPP_ANSWER >> 4u)))
        {
            return 0;
        }
        value = (value << 4u) | digit;
    }
    *size = value;
    return at != digits;
}

// The request sent: the HTTP head, the message, and the document. 1, or 0 where the call could not write to the printer
EMBED_INLINE int cli_send(const IppExchangeCtx *args)
{
    unsigned long long size = args->size;
    PlatformText body;
    platform_text_begun(&body, CLI_IPP_REQUEST_CAPACITY, platform_place_g_print_owner, PLATFORM_TIER_TEMPORARY);
    if (body.cell == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_ipp_message_out_verba_linea.encode, CliIppMessageOutVerbaLineaCfg, .message_read = args->request,
               .out_verba_linea_pointer = &body.line);
    if (!mmgr_line_ok(&body.line))
    {
        platform_text_ended(&body);
        return 0;
    }
    const unsigned long long body_size = platform_text_size(&body);
    char head[PATH_MAX_LEN * 3u];
    VerbaLinea line = {head, EMBED_SIZEOF(head), 0ULL};
    mmgr_line_put(&line, "POST ");
    mmgr_line_put(&line, args->path);
    mmgr_line_put(&line, " HTTP/1.1\r\nHost: ");
    const int bracketed =
        cellul.chr(&(CatenaFinitaCfg){.src = args->host, .cap = POOL_BYTES, .byte = ':'}) != EMBED_NULL;
    mmgr_line_put(&line, bracketed ? "[" : "");
    mmgr_line_put(&line, args->host);
    mmgr_line_put(&line, bracketed ? "]:" : ":");
    mmgr_line_decimal(&line, args->port_value, 1u);
    mmgr_line_put(&line, "\r\nContent-Type: application/ipp\r\nContent-Length: ");
    mmgr_line_decimal(&line, body_size + size, 1u);
    mmgr_line_put(&line, "\r\nConnection: close\r\nUser-Agent: orior\r\n\r\n");
    // The host and the path each hold PATH_MAX_LEN bytes at most, and the head holds three times that. Thus the
    // head always fits
    const int sent = mmgr_line_ok(&line) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                     EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket, .bytes = head,
                                .size = line.at) &&
                     EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket,
                                .bytes = body.cell, .size = body_size) &&
                     ((size == 0ULL) || EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket,
                                                   .bytes = args->document, .size = size));
    platform_text_ended(&body);
    return sent;
}

// The answer's body put together in place from what the call read past its head, from `at` on. That is by its length,
// in chunks each moved down over the chunk sizes before it, or to the end. Its size into `size`. 1, or 0 with why given
EMBED_INLINE int cli_body(const IppExchangeCtx *args)
{
    unsigned long long at = args->at;
    unsigned long long *size = args->size_pointer;
    if (!args->chunked)
    {
        const unsigned long long reserved = args->has_length ? args->length : (args->read - at);
        if ((at + reserved) > args->read)
        {
            mmgr_line_put(args->err_msg, command_line_message("ipp.printer-response-ends-too"));
            return 0;
        }
        *size = reserved;
        return 1;
    }
    const unsigned long long body = at;
    unsigned long long put = 0ULL;
    for (;;)
    {
        unsigned long long stop = 0ULL;
        const unsigned long long next = EMBED_CALL(cli_line, IppExchangeCtx, .bytes = args->answer_bytes,
                                                   .size = args->read, .at = at, .stop = &stop);
        unsigned long long chunk = 0ULL;
        if (!EMBED_CALL(cli_chunk_size, IppExchangeCtx, .from_bytes = args->answer_bytes + at,
                        .to_bytes = args->answer_bytes + stop, .size_pointer = &chunk))
        {
            command_line_message_put(&(MessageCfg){.id = "ipp-exchange.sent-chunk-impero-cannot",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"host"},
                                                   .values = (const char *const[]){args->host},
                                                   .count = 1u});
            return 0;
        }
        if (chunk == 0ULL)
        {
            break;
        }
        if ((next + chunk) > args->read)
        {
            mmgr_line_put(args->err_msg, command_line_message("ipp.printer-response-ends-too"));
            return 0;
        }
        // a chunk's bytes follow its size's line: where they go is at or below where they are
        memor.move_down(
            &(MemoriaCfg){.dst = args->answer_bytes + body + put, .src = args->answer_bytes + next, .bytes = chunk});
        put += chunk;
        at = EMBED_CALL(cli_line, IppExchangeCtx, .bytes = args->answer_bytes, .size = args->read, .at = next + chunk,
                        .stop = &stop);
    }
    *size = put;
    return 1;
}

EMBED_INLINE int cli_exchange(const IppExchangeCtx *args)
{
    const char *uri = args->uri;
    unsigned long long size = args->size;
    VerbaLinea *err_msg = args->err_msg;
    char host[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int port = 631u;
    if (!EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = uri, .host = host, .port = &port, .path = path,
                    .err_msg = err_msg))
    {
        return 0;
    }
    Socket socket = {0ULL};
    if (!EMBED_CALL(err_msg_internal.socket_connect, ErrMsgCtx, .sock_out = &socket, .host = host, .port = port,
                    .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = &socket, .milliseconds = 30000u);
    if (!EMBED_CALL(cli_send, IppExchangeCtx, .socket = &socket, .host = host, .port_value = port, .path = path,
                    .request = args->request, .document = args->document, .size = size))
    {
        EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &socket);
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.job-did-not-go",
                                               .out = err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){host},
                                               .count = 1u});
        return 0;
    }
    unsigned long long read = 0ULL;
    char *const answer_cell = g_platform_guard->temporary_buf_alloc(CLI_IPP_ANSWER, g_print_owner);
    int read_state = answer_cell != EMBED_NULL;
    while (read_state && (read < CLI_IPP_ANSWER))
    {
        const long long got = EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &socket,
                                         .bytes_out = answer_cell + read, .capacity = CLI_IPP_ANSWER - read);
        read_state = got > 0LL;
        // a count read is below the capacity requested
        read += read_state ? (unsigned long long)got : 0ULL;
    }
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &socket);
    // Explicit cast reads the read answer as bytes. The entry holds the cell and gives it back
    unsigned char *const answer = (unsigned char *)answer_cell;
    *args->answer_out = answer;
    if (answer == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("ipp-exchange.not-enough-memory-response"));
        return 0;
    }
    unsigned long long stop = 0ULL;
    unsigned long long at =
        EMBED_CALL(cli_line, IppExchangeCtx, .bytes = answer, .size = read, .at = 0ULL, .stop = &stop);
    // the status line's second word, the code
    unsigned long long word_text = 0ULL;
    word_text = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)answer,
                           .at = word_text, .size = stop, .set = " ");
    word_text = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)answer,
                           .at = word_text, .size = stop, .set = " ");
    unsigned long long code = 0ULL;
    unsigned long long digits = 0ULL;
    unsigned long long end = word_text;
    code = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = (const char *)answer, .at = word_text, .size = stop,
                      .end = &end);
    digits = ((end - word_text) <= 5ULL) ? (end - word_text) : 0ULL;
    if ((digits == 0ULL) || (((word_text + digits) < stop) && (answer[word_text + digits] != ' ')))
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.did-not-answer-printer",
                                               .out = err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){host},
                                               .count = 1u});
        mmgr_line_put_n(err_msg, (const char *)answer, stop);
        return 0;
    }
    unsigned long long length = 0ULL;
    int has_length = 0;
    int chunked = 0;
    for (;;)
    {
        const unsigned long long line_start = at;
        at = EMBED_CALL(cli_line, IppExchangeCtx, .bytes = answer, .size = read, .at = at, .stop = &stop);
        // A line that the read ends at once is empty, and so its stop is its start too
        if ((stop == line_start) || (at == line_start)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        {
            break;
        }
        unsigned long long colon = line_start;
        colon = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)answer, .at = colon,
                           .size = stop, .set = ":");
        unsigned long long key_end = colon;
        key_end = (line_start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                           .text = (const char *)(answer + line_start), .at = key_end - line_start,
                                           .set = " "));
        unsigned long long value = colon + 1ULL;
        value = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)answer,
                           .at = value, .size = stop, .set = " ");
        const char *const key = (const char *)(answer + line_start);
        if ((colon < stop) && EMBED_CALL(executables_same, IppExchangeCtx, .text = key, .length = key_end - line_start,
                                         .word_text = "content-length"))
        {
            length = 0ULL;
            has_length = value < stop;
            for (unsigned long long digit = value; digit < stop; digit += 1ULL)
            {
                // Explicit cast reads the byte as its code point
                has_length =
                    has_length && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)answer[digit]});
                length = (length * 10ULL) + (unsigned long long)(answer[digit] - '0');
            }
        }
        else if ((colon < stop) &&
                 EMBED_CALL(executables_same, IppExchangeCtx, .text = key, .length = key_end - line_start,
                            .word_text = "transfer-encoding") &&
                 EMBED_CALL(executables_same, IppExchangeCtx, .text = (const char *)(answer + value),
                            .length = stop - value, .word_text = "chunked"))
        {
            chunked = 1;
        }
    }
    if (code == 401ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.requires-user-name-accepts",
                                               .out = err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){host},
                                               .count = 1u});
        return 0;
    }
    if (code != 200ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "ipp-exchange.answered-http",
                                               .out = err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){host},
                                               .count = 1u,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(code)},
                                               .number_count = 1u});
        return 0;
    }
    unsigned long long body = 0ULL;
    return EMBED_CALL(cli_body, IppExchangeCtx, .answer_bytes = answer, .host = host, .at = at, .read = read,
                      .chunked = chunked, .has_length = has_length, .length = length, .size_pointer = &body,
                      .err_msg = err_msg) &&
           EMBED_CALL(cli_ipp_message.decode, CliIppMessageCfg, .bytes = answer + at, .size = body,
                      .message = args->answer, .err_msg = err_msg);
}

int cli_ipp_exchange(const CliIppSizeCfg *args)
{
    // the read answer, a cell that the exchange puts its body together in, in place. EMBED_NULL until the exchange
    // takes it
    unsigned char *answer = EMBED_NULL;
    const int done =
        EMBED_CALL(cli_exchange, IppExchangeCtx, .uri = args->uri, .request = args->request, .document = args->document,
                   .size = args->size, .answer = args->answer, .err_msg = args->err_msg, .answer_out = &answer);
    // the answer's own texts are in its bytes, and a document after them goes in the read answer, which the call gives
    // back
    args->answer->data = EMBED_NULL;
    args->answer->data_length = 0ULL;
    g_platform_guard->buf_release(answer, g_print_owner);
    return done;
}
