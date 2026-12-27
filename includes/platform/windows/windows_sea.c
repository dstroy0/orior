// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_sea.c: Node's single executable on Windows. A program's file ends in .exe. A copy of node takes the blob as
// the resource NODE_SEA_BLOB after node's signature comes off
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../develop/sea/sea.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(_WIN32)

typedef struct
{
    QuerySink sink;
    const char *text;
    const char *path;
    const char *how;
    VerbaLinea *err_msg;
} WindowsSeaCtx;

// a line printed through `sink`
EMBED_INLINE void sea_print(const WindowsSeaCtx *args)
{
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// the report that a read or a write of `path` failed
EMBED_INLINE int sea_fail(const WindowsSeaCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = args->how,
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = &args->path,
                                           .count = 1u});
    return 0;
}

const char *sea_program_extension(void)
{
    return "exe";
}

int sea_older_node(const SeaSystemCfg *args)
{
    // a Windows copy of node takes the blob as a resource, whatever node's version
    (void)args;
    return 1;
}

// The copy of node with the blob added, as Windows takes it. Node's signature comes off, the blob goes in as a
// resource, and the fuse turns. The copy goes beside the output, and then moves over it
int sea_copy(const SeaSystemCfg *args)
{
    const unsigned char *program = args->program;
    unsigned long long size = args->size;
    const unsigned char *data = args->data;
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long entry = 0ULL;
    unsigned long long length = size;
    const int cut = EMBED_CALL(sea_err_msg_program.signature, SeaErrMsgProgramCfg, .program = program, .size = size,
                               .entry = &entry, .length = &length, .err_msg = err_msg);
    if (cut < 0)
    {
        return 0;
    }
    if (cut > 0)
    {
        EMBED_CALL(sea_print, WindowsSeaCtx, .sink = args->sink, .text = command_line_message("sea.signature-removed"));
    }
    const FilePiece unsigned_pieces[3] = {{program, (cut > 0) ? entry : length},
                                          {EMBED_NULL, (cut > 0) ? 8ULL : 0ULL},
                                          {program + entry + 8ULL, (cut > 0) ? (length - entry - 8ULL) : 0ULL}};
    if (!EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx, .path = args->output,
                    .pieces = unsigned_pieces, .count = 3u))
    {
        return EMBED_CALL(sea_fail, WindowsSeaCtx, .path = args->output, .how = "files.not-written",
                          .err_msg = err_msg);
    }
    if (!EMBED_CALL(path_err_msg_internal.resource_add, PathErrMsgCtx, .path = args->output, .name = "NODE_SEA_BLOB",
                    .data = data, .size = args->data_size, .err_msg = err_msg))
    {
        return 0;
    }
    char print_line[NAME_MAX_LEN];
    VerbaLinea line = {print_line, EMBED_SIZEOF(print_line), 0ULL};
    const unsigned long long added = args->data_size;
    command_line_message_put(&(MessageCfg){.id = "sea.blob-added",
                                           .out = &line,
                                           .number_names = (const char *const[]){"bytes"},
                                           .numbers = &added,
                                           .number_count = 1u});
    mmgr_line_finish(&line);
    EMBED_CALL(sea_print, WindowsSeaCtx, .sink = args->sink, .text = print_line);
    unsigned long long created_size = 0ULL;
    const unsigned char *const made = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->output,
                                                 .size_pointer = &created_size, .owner = g_sea_owner);
    if (made == EMBED_NULL)
    {
        return EMBED_CALL(sea_fail, WindowsSeaCtx, .path = args->output, .how = "files.not-read", .err_msg = err_msg);
    }
    unsigned long long fuse = 0ULL;
    char fused[PATH_MAX_LEN];
    VerbaLinea fused_line = {fused, EMBED_SIZEOF(fused), 0ULL};
    mmgr_line_put(&fused_line, args->output);
    mmgr_line_put(&fused_line, ".fused");
    static const unsigned char s_turned = '1';
    int done = (mmgr_line_finish(&fused_line) != 0ULL) &&
               EMBED_CALL(sea_err_msg_program_size.fuse_at, SeaErrMsgProgramSizeCfg, .program = made,
                          .size = created_size, .at = &fuse, .err_msg = err_msg);
    if (done)
    {
        const FilePiece pieces[3] = {{made, fuse}, {&s_turned, 1ULL}, {made + fuse + 1, created_size - fuse - 1ULL}};
        done = EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx, .path = fused, .pieces = pieces,
                          .count = 3u);
        if (!done)
        {
            EMBED_CALL(sea_fail, WindowsSeaCtx, .path = fused, .how = "files.not-written", .err_msg = err_msg);
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)made, (g_sea_owner));
    if (done && !EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = fused, .to = args->output))
    {
        return EMBED_CALL(sea_fail, WindowsSeaCtx, .path = args->output, .how = "files.not-replaced",
                          .err_msg = err_msg);
    }
    return done;
}
#endif
