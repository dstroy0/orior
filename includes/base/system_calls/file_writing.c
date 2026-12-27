// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_writing.c: files written whole through a stage. The call passes each whole stage to the sealed writer
// (ksg_writing.h). It writes the file beside its place, under a name of this process's own. It seals the file where it
// is of a type that ksg seals. Then it puts it in its place once every byte is on the disk. Thus a write that fails
// leaves the old file as it was.
//
// Also a file written as pieces in turn, the same way
#include "../../program/command_line/command_line_base.h"
#include "../pool/pool.h"

// the max bytes of the name that a file has beside its place as the call writes it. That is a dot, this process's id, a
// dot, a count of its own, and `.writing`
#define WRITING_MAX_LEN 64u

int system_calls_file_begin(const PathFileCtx *args)
{
    static embed_atomic_u64 s_count;
    const unsigned long long count = EMBED_ATOMIC_ADD_64(&s_count, 1ULL) + 1ULL;
    char adjacent[WRITING_MAX_LEN];
    VerbaLinea named = {adjacent, EMBED_SIZEOF(adjacent), 0u, EMBED_NULL, EMBED_NULL, 0u};
    mmgr_line_ch(&named, '.');
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '.');
    mmgr_line_decimal(&named, count, 1u);
    mmgr_line_put(&named, ".writing");
    return (mmgr_line_finish(&named) != 0u) && ksg_writing_begun(args->file, args->path, adjacent);
}

int file_write_chunk(void *context, const char *bytes, embed_word size)
{
    return ksg_writing_put(context, bytes, size);
}

int command_line_file_end(const FileCtx *args)
{
    return ksg_writing_ended(args->file, args->whole);
}

VerbaLinea command_line_file_line(const FileStageCtx *args)
{
    const VerbaLinea line = {args->stage, STAGE_BYTES + 1u, 0u, file_write_chunk, args->file, 0u};
    return line;
}

int command_line_file_line_end(const LineCtx *args)
{
    const int whole = (args->line->at == 0u) || mmgr_line_flush(args->line);
    return EMBED_CALL(file_internal.file_end, FileCtx, .file = args->file, .whole = whole && mmgr_line_ok(args->line));
}

// What one write works in: its stage and its file, a cell of the temporary tier that each entry takes and gives back.
// The begin sets each field of the file that the write reads. The write puts each byte of the stage before it reads it.
// Thus the cell needs no fill
typedef struct
{
    char stage[STAGE_BYTES + 1u];
    FileWriting file;
} FileWritingScratch;

typedef struct
{
    const PathPutCtx *put;
    const PathCountCtx *pieces;
    FileWritingScratch *scratch;
} FileWritingCtx;

// the text of the caller's `put` written whole through the cell `scratch`. 1, or 0 where the write failed
static int file_put_write_with(const FileWritingCtx *args)
{
    FileWriting *const file = &args->scratch->file;
    if (!EMBED_CALL(path_file_internal.file_begin, PathFileCtx, .file = file, .path = args->put->path))
    {
        return 0;
    }
    VerbaLinea line =
        EMBED_CALL(file_stage_internal.file_line, FileStageCtx, .file = file, .stage = args->scratch->stage);
    if (!args->put->put(&line, args->put->context))
    {
        (void)EMBED_CALL(file_internal.file_end, FileCtx, .file = file, .whole = 0);
        return 0;
    }
    return EMBED_CALL(line_internal.file_line_end, LineCtx, .file = file, .line = &line);
}

int command_line_file_put_write(const PathPutCtx *args)
{
    FileWritingScratch *const scratch =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*scratch), g_command_line_owner);
    // where the cells cannot meet the call, the write fails and changes no file
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    const int written = EMBED_CALL(file_put_write_with, FileWritingCtx, .put = args, .scratch = scratch);
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return written;
}

// the caller's `pieces` written whole through the cell `scratch`. 1, or 0 where the write failed
static int file_pieces_write_with(const FileWritingCtx *args)
{
    static const char s_zeros[4096] = {0};
    FileWriting *const file = &args->scratch->file;
    if (!EMBED_CALL(path_file_internal.file_begin, PathFileCtx, .file = file, .path = args->pieces->path))
    {
        return 0;
    }
    VerbaLinea line =
        EMBED_CALL(file_stage_internal.file_line, FileStageCtx, .file = file, .stage = args->scratch->stage);
    for (unsigned int at = 0u; at < args->pieces->count; at += 1u)
    {
        if (args->pieces->pieces[at].bytes != EMBED_NULL)
        {
            mmgr_line_put_n(&line, (const char *)args->pieces->pieces[at].bytes, args->pieces->pieces[at].size);
            continue;
        }
        for (unsigned long long left = args->pieces->pieces[at].size; left > 0ULL;)
        {
            const unsigned long long piece = (left < EMBED_SIZEOF(s_zeros)) ? left : EMBED_SIZEOF(s_zeros);
            mmgr_line_put_n(&line, s_zeros, piece);
            left -= piece;
        }
    }
    return EMBED_CALL(line_internal.file_line_end, LineCtx, .file = file, .line = &line);
}

int system_calls_file_pieces_write(const PathCountCtx *args)
{
    FileWritingScratch *const scratch =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*scratch), g_command_line_owner);
    // where the cells cannot meet the call, the write fails and changes no file
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    const int written = EMBED_CALL(file_pieces_write_with, FileWritingCtx, .pieces = args, .scratch = scratch);
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return written;
}
