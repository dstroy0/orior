// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_url.c: an address of a request taken apart, and the address that a redirect names, read from the one it came
// from. Also a header of an answer found by its name, and the integers that a head writes, read as Rust reads them
#include "embed_types.h"
#include "requests_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

typedef struct
{
    char character;
    const char *url;
    const char *authority;
    unsigned long long size;
    CliRequestsAddress *address;
    VerbaLinea *err_msg;
} RequestsUrlCtx;

// a character in ASCII's lower case
EMBED_INLINE char url_lower(const RequestsUrlCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)args->character});
}

int cli_requests_number(const CliRequestsTextSizeBaseCtx *args)
{
    unsigned long long *value = args->value_u64s;
    unsigned long long at = ((args->size > 1u) && (args->text[0] == '+')) ? 1u : 0u;
    *value = 0ULL;
    if (at == args->size)
    {
        return 0;
    }
    for (; at < args->size; at += 1u)
    {
        const char character = EMBED_CALL(url_lower, RequestsUrlCtx, .character = args->text[at]);
        unsigned int digit;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character}))
        {
            digit = (unsigned int)(character - '0');
        }
        else if ((args->base == 16u) && (character >= 'a') && (character <= 'f'))
        {
            digit = (unsigned int)(character - 'a' + 10);
        }
        else
        {
            digit = 16u;
        }
        if ((digit >= args->base) || (*value > (args->max - digit) / args->base))
        {
            return 0;
        }
        *value = (*value * args->base) + digit;
    }
    return 1;
}

int cli_requests_contains(const CliRequestsTextSizeNeedleCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->needle, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at + length <= args->size; at += 1ULL)
    {
        unsigned long long same = 0ULL;
        while ((same < length) &&
               (EMBED_CALL(url_lower, RequestsUrlCtx, .character = args->text[at + same]) == args->needle[same]))
        {
            same += 1ULL;
        }
        if (same == length)
        {
            return 1;
        }
    }
    return 0;
}

// the host and the port of an address's authority into `address`, after its user: 1, or 0 with why given
EMBED_INLINE int url_host(const RequestsUrlCtx *args)
{
    unsigned long long size = args->size;
    const char *port = EMBED_NULL;
    unsigned long long port_size = 0ULL;
    const char *host = args->authority;
    unsigned long long host_size = 0ULL;
    if ((size > 0u) && (args->authority[0] == '['))
    {
        const char *const close =
            memor.chr(&(MemoriaCfg){.src = args->authority, .val = ']', .bytes = (embed_word)size});
        if (close == EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "requests-url.address-does-not-close",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"url"},
                                                   .values = (const char *const[]){args->url},
                                                   .count = 1u});
            return 0;
        }
        host = args->authority + 1;
        host_size = (unsigned long long)(close - host);
        const int has_port = (close + 1 < args->authority + size) && (close[1] == ':');
        port = has_port ? (close + 2) : EMBED_NULL;
        port_size = has_port ? (unsigned long long)(args->authority + size - port) : 0ULL;
    }
    else
    {
        const char *const colon =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = args->authority, .length_value = size, .byte = ':');
        host_size = size;
        port_size = 0ULL;
        if (colon != EMBED_NULL)
        {
            port = colon + 1;
            host_size = (unsigned long long)(colon - args->authority);
            port_size = (unsigned long long)(args->authority + size - port);
        }
    }
    unsigned long long number = args->address->secure ? 443u : 80u;
    if ((port != EMBED_NULL) &&
        !EMBED_CALL(cli_requests_text_size_base_internal.number, CliRequestsTextSizeBaseCtx, .text = port,
                    .size = port_size, .base = 10u, .max = 65535u, .value_u64s = &number))
    {
        char port_text[NAME_MAX_LEN];
        VerbaLinea port_line = {port_text, EMBED_SIZEOF(port_text), 0ULL};
        (void)mmgr_line_put_n(&port_line, port, port_size);
        (void)mmgr_line_finish(&port_line);
        command_line_message_put(&(MessageCfg){.id = "requests-url.port-not-valid",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"port"},
                                               .values = (const char *const[]){port_text},
                                               .count = 1u});
        return 0;
    }
    // a port read is at max 65535
    args->address->port = (unsigned int)number;
    if (host_size == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "requests-url.no-host",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url"},
                                               .values = (const char *const[]){args->url},
                                               .count = 1u});
        return 0;
    }
    VerbaLinea host_line = {args->address->host, EMBED_SIZEOF(args->address->host), 0ULL};
    mmgr_line_put_n(&host_line, host, host_size);
    if (mmgr_line_finish(&host_line) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-history.request-larger-than-impero"));
        return 0;
    }
    return 1;
}

int cli_requests_address(const CliRequestsErrMsgUrlCtx *args)
{
    const char *const scheme_end =
        cellul.find(&(CatenaFinitaCfg){.src = args->url, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES});
    if (scheme_end == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "requests-url.no-scheme",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url"},
                                               .values = (const char *const[]){args->url},
                                               .count = 1u});
        return 0;
    }
    const unsigned long long scheme = (unsigned long long)(scheme_end - args->url);
    args->address->secure =
        (scheme == 5u) && EMBED_CALL(cli_requests_text_size_needle_internal.contains, CliRequestsTextSizeNeedleCtx,
                                     .text = args->url, .size = 5u, .needle = "https");
    if (!args->address->secure &&
        !((scheme == 4u) && EMBED_CALL(cli_requests_text_size_needle_internal.contains, CliRequestsTextSizeNeedleCtx,
                                       .text = args->url, .size = 4u, .needle = "http")))
    {
        char scheme_text[NAME_MAX_LEN];
        VerbaLinea scheme_line = {scheme_text, EMBED_SIZEOF(scheme_text), 0ULL};
        for (unsigned long long at = 0ULL; at < scheme; at += 1ULL)
        {
            mmgr_line_ch(&scheme_line, EMBED_CALL(url_lower, RequestsUrlCtx, .character = args->url[at]));
        }
        (void)mmgr_line_finish(&scheme_line);
        command_line_message_put(&(MessageCfg){.id = "requests-url.scheme-not-http",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"scheme"},
                                               .values = (const char *const[]){scheme_text},
                                               .count = 1u});
        return 0;
    }
    const char *const rest = scheme_end + 3;
    const unsigned long long authority_end = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = rest, .set = "/?#");
    const char *authority = rest;
    for (const char *at = rest; at < rest + authority_end; at += 1)
    {
        authority = (*at == '@') ? (at + 1) : authority;
    }
    const char *const target = rest + authority_end;
    const unsigned long long target_size = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = target, .set = "#");
    VerbaLinea target_line = {args->address->target, EMBED_SIZEOF(args->address->target), 0ULL};
    mmgr_line_put(&target_line, ((target_size == 0u) || (target[0] == '?')) ? "/" : "");
    mmgr_line_put_n(&target_line, target, target_size);
    if (mmgr_line_finish(&target_line) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-history.request-larger-than-impero"));
        return 0;
    }
    return EMBED_CALL(url_host, RequestsUrlCtx, .url = args->url, .authority = authority,
                      .size = (unsigned long long)(rest + authority_end - authority), .address = args->address,
                      .err_msg = args->err_msg);
}

void cli_requests_join(const CliRequestsOutBaseCtx *args)
{
    if (cellul.find(&(CatenaFinitaCfg){
            .src = args->location, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES}) != EMBED_NULL)
    {
        mmgr_line_put(args->out, args->location);
        return;
    }
    const char *const scheme_end = cellul.find(
        &(CatenaFinitaCfg){.src = args->base_text, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES});
    const char *const rest = (scheme_end != EMBED_NULL) ? (scheme_end + 3) : args->base_text;
    if (scheme_end != EMBED_NULL)
    {
        mmgr_line_put_n(args->out, args->base_text, (unsigned long long)(scheme_end - args->base_text));
    }
    else
    {
        mmgr_line_put(args->out, "http");
    }
    mmgr_line_put(args->out, "://");
    if ((args->location[0] == '/') && (args->location[1] == '/'))
    {
        mmgr_line_put(args->out, args->location + 2);
        return;
    }
    const unsigned long long authority = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = rest, .set = "/?#");
    mmgr_line_put_n(args->out, rest, authority);
    if (args->location[0] != '/')
    {
        const char *const path = rest + authority;
        const unsigned long long path_size = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = path, .set = "?#");
        unsigned long long folder = 0ULL;
        for (unsigned long long at = 0ULL; at < path_size; at += 1ULL)
        {
            folder = (path[at] == '/') ? (at + 1u) : folder;
        }
        if (folder == 0u)
        {
            mmgr_line_ch(args->out, '/');
        }
        mmgr_line_put_n(args->out, path, folder);
    }
    mmgr_line_put(args->out, args->location);
}

const CliRequestsText *cli_requests_header(const CliRequestsNameAnswerCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    for (unsigned int at = 0u; at < args->answer->headers; at += 1u)
    {
        const CliRequestsText *const name_at = &args->answer->header_name[at];
        unsigned long long same = 0ULL;
        while ((name_at->size == length) && (same < length) &&
               (EMBED_CALL(url_lower, RequestsUrlCtx, .character = args->answer->head[name_at->at + same]) ==
                EMBED_CALL(url_lower, RequestsUrlCtx, .character = args->name[same])))
        {
            same += 1ULL;
        }
        if ((name_at->size == length) && (same == length))
        {
            return &args->answer->header_value[at];
        }
    }
    return EMBED_NULL;
}
