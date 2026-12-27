// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_ready.c: the request at a line of a file of requests, made ready to go. Its address, headers and body take
// the variables of the file over those of the chosen environment. An address with no scheme goes over http. The call
// reads a body named by `< path` from beside the file
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "requests_internal.h"

typedef struct
{
    VerbaLinea *err_msg;
    const CliRequestsParsed *parsed;
    CliRequestsText text;
    char *out;
    unsigned long long capacity;
    const char *root;
    const char *path;
    const char *name;
    VerbaLinea *body;
    unsigned long long *size;
    const CliRequest *request;
    const char *env;
    CliRequestsSent *sent;
    CliRequestsValues *values_stored;
} RequestsReadyCtx;
// the reason a request did not fit what impero supports
EMBED_INLINE void ready_full_err(const RequestsReadyCtx *args)
{
    mmgr_line_put(args->err_msg, command_line_message("requests-history.request-larger-than-impero"));
}

// a text of the parse filled into `out`, sized for `capacity`, its end closed: 1, or 0 with why given
EMBED_INLINE int ready_fill(const RequestsReadyCtx *args)
{
    CliRequestsText text = args->text;
    char *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    VerbaLinea line = {out, args->capacity, 0ULL};
    if (!EMBED_CALL(cli_requests_text_size_internal.fill, CliRequestsTextSizeCtx, .text = args->parsed->text + text.at,
                    .size = text.size, .values_read = args->values_stored, .out = &line, .err_msg = err_msg))
    {
        return 0;
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        EMBED_CALL(ready_full_err, RequestsReadyCtx, .values_stored = args->values_stored, .err_msg = err_msg);
        return 0;
    }
    return 1;
}

// the file `name`, beside the file at `path`, read whole into `body`, a line: its size into `size`: 1, or 0 with why
// given
EMBED_INLINE int ready_body_file(const RequestsReadyCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    unsigned long long *size = args->size;
    VerbaLinea *err_msg = args->err_msg;
    char inside[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = path, .joined = inside,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = inside, .out = folder))
    {
        mmgr_line_put(err_msg, command_line_message("requests-ready.file-no-folder"));
        return 0;
    }
    char adjacent[PATH_MAX_LEN];
    VerbaLinea line = {adjacent, EMBED_SIZEOF(adjacent), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    unsigned long long length = 0ULL;
    const unsigned char *const bytes = (mmgr_line_finish(&line) != 0ULL)
                                           ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = adjacent,
                                                        .size_pointer = &length, .owner = g_requests_owner)
                                           : EMBED_NULL;
    const int whole = (bytes != EMBED_NULL) && EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg,
                                                          .bytes = (const char *)bytes, .size = length);
    if (whole)
    {
        mmgr_line_put_n(args->body, (const char *)bytes, length);
    }
    const int fits = whole && mmgr_line_ok(args->body);
    if (fits)
    {
        *size = length;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_requests_owner);
    if (!whole)
    {
        command_line_message_put(&(MessageCfg){.id = "requests-ready.cannot-read",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    else if (!fits)
    {
        command_line_message_put(&(MessageCfg){.id = "archive.larger-than-impero-supports",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    return fits;
}

// the request made ready and the file read: 1, or 0 with why given
EMBED_INLINE int ready_init(const RequestsReadyCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    const char *env = args->env;
    VerbaLinea *body = args->body;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_requests_err_msg_root_internal.values, CliRequestsErrMsgRootCtx, .root = root, .path = path,
                    .env = env, .values = args->values_stored, .err_msg = err_msg))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->parsed->variables; at += 1u)
    {
        const CliRequestsText name = args->parsed->variable_name[at];
        const CliRequestsText value = args->parsed->variable_value[at];
        if (!EMBED_CALL(cli_requests_name_internal.value_append, CliRequestsNameCtx, .values = args->values_stored,
                        .name = args->parsed->text + name.at, .name_size = name.size,
                        .value = args->parsed->text + value.at, .value_size = value.size))
        {
            EMBED_CALL(ready_full_err, RequestsReadyCtx, .values_stored = args->values_stored, .err_msg = err_msg);
            return 0;
        }
    }
    if ((args->request->method.size >= EMBED_SIZEOF(args->sent->method)) ||
        !EMBED_CALL(ready_fill, RequestsReadyCtx, .values_stored = args->values_stored, .parsed = args->parsed,
                    .text = args->request->url, .out = args->sent->url, .capacity = EMBED_SIZEOF(args->sent->url),
                    .err_msg = err_msg))
    {
        if (args->request->method.size >= EMBED_SIZEOF(args->sent->method))
        {
            EMBED_CALL(ready_full_err, RequestsReadyCtx, .values_stored = args->values_stored, .err_msg = err_msg);
        }
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->sent->method,
                            .src = args->parsed->text + args->request->method.at,
                            .bytes = (embed_word)args->request->method.size + 1u});
    if (cellul.find(&(CatenaFinitaCfg){
            .src = args->sent->url, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES}) == EMBED_NULL)
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->sent->url, .cap = POOL_BYTES});
        // the call reaches a program on this machine in the clear, and any other over TLS
        const int here =
            cellul.starts(&(CatenaFinitaCfg){.src = args->sent->url, .other = "localhost", .cap = POOL_BYTES}) ||
            cellul.starts(&(CatenaFinitaCfg){.src = args->sent->url, .other = "127.", .cap = POOL_BYTES}) ||
            cellul.starts(&(CatenaFinitaCfg){.src = args->sent->url, .other = "[::1]", .cap = POOL_BYTES});
        const char *const scheme = here ? "http://" : "https://"; // NOSONAR
        const embed_word scheme_size = cellul.len(&(CatenaFinitaCfg){.src = scheme, .cap = POOL_BYTES});
        if (length + scheme_size + 1u > EMBED_SIZEOF(args->sent->url))
        {
            EMBED_CALL(ready_full_err, RequestsReadyCtx, .values_stored = args->values_stored, .err_msg = err_msg);
            return 0;
        }
        memor.move_up(
            &(MemoriaCfg){.dst = args->sent->url + scheme_size, .src = args->sent->url, .bytes = length + 1u});
        memor.cpy(&(MemoriaCfg){.dst = args->sent->url, .src = scheme, .bytes = scheme_size});
    }
    args->sent->headers = args->request->headers;
    for (unsigned int at = 0u; at < args->request->headers; at += 1u)
    {
        if (!EMBED_CALL(ready_fill, RequestsReadyCtx, .values_stored = args->values_stored, .parsed = args->parsed,
                        .text = args->request->header_name[at], .out = args->sent->header_name[at],
                        .capacity = EMBED_SIZEOF(args->sent->header_name[at]), .err_msg = err_msg) ||
            !EMBED_CALL(ready_fill, RequestsReadyCtx, .values_stored = args->values_stored, .parsed = args->parsed,
                        .text = args->request->header_value[at], .out = args->sent->header_value[at],
                        .capacity = EMBED_SIZEOF(args->sent->header_value[at]), .err_msg = err_msg))
        {
            return 0;
        }
    }
    args->sent->body_size = 0ULL;
    args->sent->redirect = args->request->redirect;
    body->at = 0ULL;
    int made = 1;
    if (args->request->has_body)
    {
        made = EMBED_CALL(cli_requests_text_size_internal.fill, CliRequestsTextSizeCtx,
                          .text = args->parsed->text + args->request->body.at, .size = args->request->body.size,
                          .values_read = args->values_stored, .out = body, .err_msg = err_msg);
        if (made && !mmgr_line_ok(body))
        {
            EMBED_CALL(ready_full_err, RequestsReadyCtx, .values_stored = args->values_stored, .err_msg = err_msg);
            made = 0;
        }
        args->sent->body_size = made ? body->at : 0ULL;
    }
    else if (args->request->has_body_file)
    {
        made = EMBED_CALL(ready_body_file, RequestsReadyCtx, .values_stored = args->values_stored, .root = root,
                          .path = path, .name = args->parsed->text + args->request->body_file.at, .body = body,
                          .size = &args->sent->body_size, .err_msg = err_msg);
    }
    // the body's cell is the cell that it ended in, as a line moves as it fills
    args->sent->body = body->out;
    return made;
}

int cli_requests_ready(const CliRequestsTextCtx *args)
{
    // the values that the call makes the request ready with
    CliRequestsValues values;
    memor.set(&(MemoriaCfg){.dst = &values, .val = 0, .bytes = EMBED_SIZEOF(values)});
    CliRequestsValues *const values_stored = &values;
    // the file of this call, parsed
    CliRequestsParsed parsed_file;
    memor.set(&(MemoriaCfg){.dst = &parsed_file, .val = 0, .bytes = EMBED_SIZEOF(parsed_file)});
    const CliRequestsParsed *const parsed = &parsed_file;
    const int whole = EMBED_CALL(cli_requests_text_size_parsed_internal.parse, CliRequestsTextSizeParsedCtx,
                                 .text = args->text, .size = args->size, .parsed = &parsed_file);
    const CliRequest *const request =
        whole ? EMBED_CALL(cli_requests_internal.at, CliRequestsCtx, .parsed_read = parsed, .line_u64 = args->line_u64)
              : EMBED_NULL;
    int ready = 0;
    if (!whole)
    {
        cli_requests_text_internal.full_err(args);
    }
    else if (request == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("requests-ready.file-contains-no-request"));
    }
    else
    {
        ready = EMBED_CALL(ready_init, RequestsReadyCtx, .values_stored = values_stored, .root = args->root,
                           .path = args->path, .parsed = parsed, .request = request, .env = args->env,
                           .sent = args->sent_out, .body = args->body, .err_msg = args->err_msg);
        g_platform_guard->buf_release(values_stored->text, g_requests_owner);
        values_stored->text = EMBED_NULL;
        values_stored->capacity = 0ULL;
        values_stored->used = 0ULL;
        values_stored->count = 0u;
        if (ready && (args->key != EMBED_NULL))
        {
            EMBED_CALL(cli_requests_parsed_internal.key, CliRequestsParsedCtx, .parsed_read = parsed,
                       .request = request, .out = args->key);
        }
    }
    // the call copied what it sends out of the read file. Thus it gives back the read file here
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
    return ready;
}
