// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_written.c: a file of requests read and written as serde writes its requests and variables. Also the key that
// its answers go under
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "requests_internal.h"

typedef struct
{
    const CliRequestsParsed *parsed;
    CliRequestsText text;
    VerbaLinea *out;
    const CliRequestsText *names;
    const CliRequestsText *values;
    unsigned int count;
    const CliRequest *request;
} RequestsWrittenCtx;

// a text of the pool written as a JSON string
EMBED_INLINE void parse_quote(const RequestsWrittenCtx *args)
{
    CliRequestsText text = args->text;
    VerbaLinea *out = args->out;
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
               .text = args->parsed->text + text.at, .length = text.size);
}

// pairs of the pool written as a JSON array of arrays of two strings
EMBED_INLINE void parse_pairs(const RequestsWrittenCtx *args)
{
    mmgr_line_ch(args->out, '[');
    for (unsigned int index = 0u; index < args->count; index += 1u)
    {
        mmgr_line_put(args->out, (index > 0u) ? ",[" : "[");
        EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->names[index],
                   .out = args->out);
        mmgr_line_ch(args->out, ',');
        EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->values[index],
                   .out = args->out);
        mmgr_line_ch(args->out, ']');
    }
    mmgr_line_ch(args->out, ']');
}

// a request written as serde writes its struct
EMBED_INLINE void parse_request_write(const RequestsWrittenCtx *args)
{
    mmgr_line_put(args->out, "{\"name\":");
    EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->request->name, .out = args->out);
    mmgr_line_put(args->out, ",\"start\":");
    mmgr_line_decimal(args->out, args->request->start, 1u);
    mmgr_line_put(args->out, ",\"end\":");
    mmgr_line_decimal(args->out, args->request->end, 1u);
    mmgr_line_put(args->out, ",\"line\":");
    mmgr_line_decimal(args->out, args->request->line, 1u);
    mmgr_line_put(args->out, ",\"method\":");
    EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->request->method,
               .out = args->out);
    mmgr_line_put(args->out, ",\"url\":");
    EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->request->url, .out = args->out);
    mmgr_line_put(args->out, ",\"headers\":");
    EMBED_CALL(parse_pairs, RequestsWrittenCtx, .parsed = args->parsed, .names = args->request->header_name,
               .values = args->request->header_value, .count = args->request->headers, .out = args->out);
    mmgr_line_put(args->out, ",\"body\":");
    if (args->request->has_body)
    {
        EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->request->body,
                   .out = args->out);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, ",\"body_file\":");
    if (args->request->has_body_file)
    {
        EMBED_CALL(parse_quote, RequestsWrittenCtx, .parsed = args->parsed, .text = args->request->body_file,
                   .out = args->out);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, args->request->redirect ? ",\"redirect\":true}" : ",\"redirect\":false}");
}

// the reason why the call did not read a file of requests whole
void cli_requests_full_err(const CliRequestsTextCtx *args)
{
    mmgr_line_put(args->err_msg, command_line_message("requests-written.file-requests-larger-than"));
}

int cli_requests_on_parse(const CliRequestsTextCfg *args)
{
    // the file of this call, parsed
    CliRequestsParsed parsed_file;
    memor.set(&(MemoriaCfg){.dst = &parsed_file, .val = 0, .bytes = EMBED_SIZEOF(parsed_file)});
    const CliRequestsParsed *const parsed = &parsed_file;
    const int whole = EMBED_CALL(cli_requests_text_size_parsed_internal.parse, CliRequestsTextSizeParsedCtx,
                                 .text = args->text, .size = args->size, .parsed = &parsed_file);
    if (whole)
    {
        mmgr_line_put(args->out, "{\"requests\":[");
        for (unsigned int index = 0u; index < parsed->count; index += 1u)
        {
            mmgr_line_put(args->out, (index > 0u) ? "," : "");
            EMBED_CALL(parse_request_write, RequestsWrittenCtx, .parsed = parsed, .request = &parsed->requests[index],
                       .out = args->out);
        }
        mmgr_line_put(args->out, "],\"variables\":");
        EMBED_CALL(parse_pairs, RequestsWrittenCtx, .parsed = parsed, .names = parsed->variable_name,
                   .values = parsed->variable_value, .count = parsed->variables, .out = args->out);
        mmgr_line_ch(args->out, '}');
    }
    g_platform_guard->buf_release(parsed_file.requests, g_requests_owner);
    g_platform_guard->buf_release(parsed_file.text, g_requests_owner);
    parsed_file.requests = EMBED_NULL;
    parsed_file.requests_capacity = 0u;
    parsed_file.text = EMBED_NULL;
    parsed_file.text_capacity = 0ULL;
    parsed_file.count = 0u;
    parsed_file.variables = 0u;
    parsed_file.used = 0ULL;
    parsed_file.full = 0;
    if (!whole)
    {
        EMBED_CALL(cli_requests_text_internal.full_err, CliRequestsTextCtx, .err_msg = args->err_msg);
    }
    return whole;
}

void cli_requests_key(const CliRequestsParsedCtx *args)
{
    if (args->request->name.size > 0u)
    {
        mmgr_line_put_n(args->out, args->parsed_read->text + args->request->name.at, args->request->name.size);
        return;
    }
    mmgr_line_put_n(args->out, args->parsed_read->text + args->request->method.at, args->request->method.size);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put_n(args->out, args->parsed_read->text + args->request->url.at, args->request->url.size);
}

int cli_requests_key_at(const CliRequestsTextCfg *args)
{
    // the file of this call, parsed
    CliRequestsParsed parsed_file;
    memor.set(&(MemoriaCfg){.dst = &parsed_file, .val = 0, .bytes = EMBED_SIZEOF(parsed_file)});
    const int whole = EMBED_CALL(cli_requests_text_size_parsed_internal.parse, CliRequestsTextSizeParsedCtx,
                                 .text = args->text, .size = args->size, .parsed = &parsed_file);
    const CliRequest *const request = whole ? EMBED_CALL(cli_requests_internal.at, CliRequestsCtx,
                                                         .parsed_read = &parsed_file, .line_u64 = args->line)
                                            : EMBED_NULL;
    if (request != EMBED_NULL)
    {
        EMBED_CALL(cli_requests_parsed_internal.key, CliRequestsParsedCtx, .parsed_read = &parsed_file,
                   .request = request, .out = args->out);
    }
    g_platform_guard->buf_release(parsed_file.requests, g_requests_owner);
    g_platform_guard->buf_release(parsed_file.text, g_requests_owner);
    parsed_file.requests = EMBED_NULL;
    parsed_file.requests_capacity = 0u;
    parsed_file.text = EMBED_NULL;
    parsed_file.text_capacity = 0ULL;
    parsed_file.count = 0u;
    parsed_file.variables = 0u;
    parsed_file.used = 0ULL;
    parsed_file.full = 0;
    if (!whole)
    {
        EMBED_CALL(cli_requests_text_internal.full_err, CliRequestsTextCtx, .err_msg = args->err_msg);
    }
    else if (request == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-ready.file-contains-no-request"));
    }
    return request != EMBED_NULL;
}
