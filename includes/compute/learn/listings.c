// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// listings.c: the vendor's listing of each code that the engine answered. The engine files the code of each kernel
// into the run, and then writes the row of the kernel in `engine.tsv`. The call takes the code of each answered row.
// The vendor's disassembler reads all the codes in one start.
//
// The call files the listing of each code beside it as `<number>.dis`. The codes stay in the run until the run ends.
// Thus the call reads the run, and never the disk
#include "../../base/system_calls/query_loops.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

typedef struct
{
    const char *folder;
    const char *text;
    embed_word length;
    QueryPaths *codes;
    QueryContext *context;
    const QueryRun *run;
    const char *pattern;
    const char *prefix;
    const char *architecture;
    VerbaLinea *err_msg;
} ListingsCtx;

// The answered rows of `text`, each `<number>\tanswered\t...`, counted in `codes->count`. Where `codes` has a cell of
// paths, the call also puts the code `<folder>/<number>.bin` of each row in it, in the order of the rows. The call
// returns 1. It returns 0 with why where the path of a code is longer than QUERY_PATH_MAX_LEN
EMBED_INLINE int query_codes_answered(const ListingsCtx *args)
{
    const char *const text = args->text;
    const embed_word length = args->length;
    QueryPaths *const codes = args->codes;
    embed_word at = 0u;
    while (at < length)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = &text[at], .cap = length - at, .byte = '\n'});
        const embed_word line_end = (end != EMBED_NULL) ? (embed_word)(end - text) : length;
        const char *const tab = cellul.chr(&(CatenaFinitaCfg){.src = &text[at], .cap = line_end - at, .byte = '\t'});
        if ((tab != EMBED_NULL) &&
            cellul.starts(&(CatenaFinitaCfg){
                .src = tab + 1, .other = "answered\t", .cap = (embed_word)(&text[line_end] - (tab + 1))}))
        {
            if (codes->path != EMBED_NULL)
            {
                VerbaLinea code = {codes->path[codes->count], QUERY_PATH_MAX_LEN, 0ULL};
                mmgr_line_put(&code, args->folder);
                mmgr_line_ch(&code, '/');
                mmgr_line_put_max(&code, &text[at], (embed_word)(tab - &text[at]));
                mmgr_line_put(&code, ".bin");
                if (mmgr_line_finish(&code) == 0ULL)
                {
                    mmgr_line_put(args->err_msg, command_line_message("stick.codes-vendor-reads-could"));
                    return 0;
                }
            }
            codes->count += 1u;
        }
        at = line_end + 1u;
    }
    return 1;
}

// The codes, a line each, passed to the run as `cubin_listing_codes.txt`. The call returns 1, or 0 with why
EMBED_INLINE int query_codes_dispatch(const ListingsCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        size += cellul.len(&(CatenaFinitaCfg){.src = args->codes->path[at], .cap = QUERY_PATH_MAX_LEN}) + 1u;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_query_owner);
    if (text == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("stick.codes-vendor-reads-could"));
        return 0;
    }
    VerbaLinea list = {text, size + 1ULL, 0ULL};
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        mmgr_line_put(&list, args->codes->path[at]);
        mmgr_line_ch(&list, '\n');
    }
    // The cell holds each code and its newline with a 0 after them, and the list never passes it. The coverage report
    // drops the test of the list
    const int transferred = mmgr_line_ok(&list) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                            EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx,
                                       .writer = &args->run->writer, .name = "cubin_listing_codes.txt", .bytes = text,
                                       .size = list.at, .priority = QRY_ORDINARY, .err_msg = err_msg);
    g_platform_guard->buf_release(text, g_query_owner);
    return transferred;
}

// The vendor's listing of each code of `codes`, read and filed. The call returns 1, or 0 with why
EMBED_INLINE int query_codes_list(const ListingsCtx *args)
{
    QueryContext *context = args->context;
    const QueryRun *run = args->run;
    VerbaLinea *err_msg = args->err_msg;
    static char s_listing[QUERY_PATH_MAX_LEN];
    static char s_nvdisasm[QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_cubin_listing", .binary = s_listing, .err_msg = err_msg) ||
        !EMBED_CALL(context->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                    .context = context->programs->context, .role = QUERY_ROLE_NVDISASM, .path = s_nvdisasm,
                    .capacity = QUERY_PATH_MAX_LEN, .err_msg = err_msg) ||
        !EMBED_CALL(query_codes_dispatch, ListingsCtx, .run = run, .codes = args->codes, .err_msg = err_msg))
    {
        return 0;
    }
    const char *const words[7] = {
        s_listing, args->pattern, args->prefix, args->architecture, s_nvdisasm, "cubin_listing_codes.txt", EMBED_NULL};
    long long code = -1LL;
    if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                    .context = context, .run = run, .name = "orior_cubin_listing", .words = words, .code = &code,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (code != 0LL)
    {
        mmgr_line_put(err_msg, command_line_message("stick.vendor-did-not-read"));
        return 0;
    }
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        // the code's number, its file name's stem, and its listing's blob `<number>.dis`
        const char *const inner_code = args->codes->path[at];
        const embed_word code_length = cellul.len(&(CatenaFinitaCfg){.src = inner_code, .cap = QUERY_PATH_MAX_LEN});
        // Each code's path is its folder, a slash and its name (query_codes_answered). The coverage report drops the
        // arm of a path with no slash
        const char *name =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = inner_code, .length_value = code_length, .byte = '/');
        name = (name != EMBED_NULL) ? (name + 1) : inner_code; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        char blob[QUERY_PATH_MAX_LEN];
        char dis[QUERY_PATH_MAX_LEN];
        VerbaLinea blob_line = {blob, EMBED_SIZEOF(blob), 0ULL};
        mmgr_line_put_max(&blob_line, name, code_length - (embed_word)(name - inner_code) - 4u);
        mmgr_line_put(&blob_line, ".dis");
        mmgr_line_finish(&blob_line);
        VerbaLinea dis_line = {dis, EMBED_SIZEOF(dis), 0ULL};
        mmgr_line_put_max(&dis_line, inner_code, code_length - 4u);
        mmgr_line_put(&dis_line, ".dis");
        mmgr_line_finish(&dis_line);
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &run->writer,
                        .name = blob, .bytes_u8s = &bytes, .size_pointer = &size))
        {
            command_line_message_put(&(MessageCfg){.id = "stick.run-contains-no",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){blob},
                                                   .count = 1u});
            return 0;
        }
        if (!EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &run->writer,
                        .path = dis, .bytes = bytes, .size = size, .err_msg = err_msg))
        {
            return 0;
        }
    }
    return 1;
}

int query_listings_read(const QueryLoopsContextFolderCfg *args)
{
    char table[QUERY_PATH_MAX_LEN];
    VerbaLinea table_line = {table, EMBED_SIZEOF(table), 0ULL};
    mmgr_line_put(&table_line, args->folder);
    mmgr_line_put(&table_line, "/engine.tsv");
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    // A run with no table of the engine holds no answered kernel, and the call lists nothing
    if ((mmgr_line_finish(&table_line) == 0ULL) ||
        !EMBED_CALL(query_count_name_internal.writer_current, QueryCountNameCtx, .writer = &args->run->writer,
                    .path = table, .bytes_u8s = &bytes, .size_pointer = &size))
    {
        return 1;
    }
    // The run's blob of a file is at most the buffer's bytes, which an embed_word counts. The call counts the rows
    // first. It then takes the cell of their codes at that count and fills it
    QueryPaths codes = {EMBED_NULL, 0u, 0u};
    const ListingsCtx rows = {
        .folder = args->folder, .text = (const char *)bytes, .length = (embed_word)size, .codes = &codes};
    (void)query_codes_answered(&rows);
    if (codes.count == 0u)
    {
        return 1;
    }
    const unsigned int count = codes.count;
    codes.path = g_platform_guard->temporary_buf_alloc((unsigned long long)count * QUERY_PATH_MAX_LEN, g_query_owner);
    codes.count = 0u;
    codes.capacity = count;
    if (codes.path == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("stick.codes-vendor-reads-could"));
        return 0;
    }
    const int read = EMBED_CALL(query_codes_answered, ListingsCtx, .folder = args->folder, .text = (const char *)bytes,
                                .length = (embed_word)size, .codes = &codes, .err_msg = args->err_msg) &&
                     EMBED_CALL(query_codes_list, ListingsCtx, .context = args->context, .run = args->run,
                                .pattern = args->pattern, .prefix = args->prefix, .architecture = args->architecture,
                                .codes = &codes, .err_msg = args->err_msg);
    g_platform_guard->buf_release(codes.path, g_query_owner);
    return read;
}
