// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_sea.c: Node's single executable on the POSIX systems. A program's file takes no extension. A copy of node
// takes the blob as the note NODE_SEA_BLOB in a segment of its own. Each system decides whether an older node takes it
// (linux/linux_sea.c, macos/macos_sea.c)
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../develop/sea/sea.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)

typedef struct
{
    QuerySink sink;
    const char *text;
    const char *path;
    const char *how;
    VerbaLinea *err_msg;
} PosixSeaCtx;

// a line printed through `sink`
EMBED_INLINE void sea_print(const PosixSeaCtx *args)
{
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// the report that a read or a write of `path` failed
EMBED_INLINE int sea_fail(const PosixSeaCtx *args)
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
    return EMBED_NULL;
}

// the copy of node with the blob added, as Linux takes it: a note in a segment of its own, the fuse turned
int sea_copy(const SeaSystemCfg *args)
{
    const unsigned char *program = args->program;
    unsigned long long size = args->size;
    unsigned long long data_size = args->data_size;
    VerbaLinea *err_msg = args->err_msg;
    static SeaNote s_note;
    unsigned long long fuse = 0ULL;
    if (!EMBED_CALL(sea_err_msg.note, SeaErrMsgCfg, .program = program, .size = size, .data_size = data_size,
                    .note = &s_note, .err_msg = err_msg) ||
        !EMBED_CALL(sea_err_msg_program_size.fuse_at, SeaErrMsgProgramSizeCfg, .program = program, .size = size,
                    .at = &fuse, .err_msg = err_msg))
    {
        return 0;
    }
    char print_line[NAME_MAX_LEN];
    VerbaLinea line = {print_line, EMBED_SIZEOF(print_line), 0ULL};
    const unsigned long long added = data_size;
    command_line_message_put(&(MessageCfg){.id = "sea.blob-note-added",
                                           .out = &line,
                                           .number_names = (const char *const[]){"bytes"},
                                           .numbers = &added,
                                           .number_count = 1u});
    mmgr_line_finish(&line);
    EMBED_CALL(sea_print, PosixSeaCtx, .sink = args->sink, .text = print_line);
    // the program's head with its header table's place and count set to the new ones
    unsigned char head[64];
    memor.cpy(&(MemoriaCfg){.dst = head, .src = program, .bytes = 64u});
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        // each byte of the table's place, its low eight bits
        head[0x20u + byte] = (unsigned char)(s_note.region >> (8u * byte));
    }
    const unsigned long long count = s_note.table_size / 56ULL;
    // the count of headers, below 65536 as SEA_HEADERS bounds it, its two bytes
    head[0x38] = (unsigned char)count;
    head[0x39] = (unsigned char)(count >> 8u);
    static const unsigned char s_turned = '1';
    const FilePiece pieces[9] = {{head, 64ULL},
                                 {program + 64, fuse - 64ULL},
                                 {&s_turned, 1ULL},
                                 {program + fuse + 1, size - fuse - 1ULL},
                                 {EMBED_NULL, s_note.region - size},
                                 {s_note.table, s_note.table_size},
                                 {EMBED_NULL, s_note.note_at - s_note.region - s_note.table_size},
                                 {s_note.head, s_note.head_size},
                                 {args->data, data_size}};
    static const unsigned char s_pad[4] = {0u, 0u, 0u, 0u};
    const FilePiece padding = {s_pad, (4ULL - (data_size % 4ULL)) % 4ULL};
    FilePiece all[10];
    memor.cpy(&(MemoriaCfg){.dst = all, .src = pieces, .bytes = EMBED_SIZEOF(pieces)});
    all[9] = padding;
    if ((fuse < 64ULL) || !EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx, .path = args->output,
                                      .pieces = all, .count = 10u))
    {
        return EMBED_CALL(sea_fail, PosixSeaCtx, .path = args->output, .how = "files.not-written", .err_msg = err_msg);
    }
    EMBED_CALL(path_file_internal.file_runnable, PathFileCtx, .path = args->output);
    return 1;
}
#endif
