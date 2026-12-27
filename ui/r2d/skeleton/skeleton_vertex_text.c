// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_text.c: the block of an attachment in the text of a skeleton, written again. The engine writes the
// vertices and the statement (edit.h, edit_mesh.h, edit_vertices.h)
#include "skeleton_vertex_text.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/text/text.h"

#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// A block: its text and its length, its first line from 1, and the count of its lines. `from` is the text that the
// lines have before the write, with its length
typedef struct
{
    const char *text;
    embed_word length;
    unsigned int line;
    unsigned int lines;
    const char *from;
    unsigned long long from_length;
} VertexBlock;

// the use of the read at `context` that takes a parameter first
static void vertex_called(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    read->called(read->call, skeleton, context);
}

void r2d_skeleton_vertex_text_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    if (read->called != EMBED_NULL)
    {
        vertex_called(skeleton, context);
    }
    else
    {
        read->use(skeleton, context);
    }
}

// The write of `bytes` bytes made whole, in the place of the lines of `block`
static void vertex_span_put(const R2dSkeletonVertexTextCfg *args, const VertexBlock *block, embed_word bytes)
{
    R2dSkeletonVertexWrite *const write = args->write_out;
    const char *const end = block->from + block->from_length;
    const char *const last = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = block->from,
                                        .end = end, .lines = (unsigned long long)block->lines - 1ULL);
    if (last == EMBED_NULL)
    {
        return;
    }
    const char *const stop = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = last, .end = end);
    write->first = (unsigned long long)block->line - 1ULL;
    write->last = write->first + (unsigned long long)block->lines - 1ULL;
    // the line stops after it starts
    write->units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = last, .size = (embed_word)(stop - last));
    write->length = bytes;
    // the span lies inside the text, and so its length is not negative
    write->differs = (bytes != (embed_word)(stop - block->from)) ||
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = write->put, .other = block->from, .bytes = bytes) != 0);
    write->made = 1;
}

// The block `block` onto the write, with its first line from `head` and the values `values`. 1, or 0 where the line has
// no statement or the room is full
static int vertex_block_put(const R2dSkeletonVertexTextCfg *args, const VertexBlock *block,
                            int (*head)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *values)
{
    const char *const rest = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = block->text,
                                        .end = block->text + block->length);
    VerbaLinea out = mmgr_line_over(args->write_out->put, EMBED_SIZEOF(args->write_out->put));
    Reddo2dEditCfg line = *values;
    line.text = block->text;
    // the first line of a block of a text under REDDO2D_FILE_BYTES fits an unsigned int
    line.length = (unsigned int)(rest - block->text);
    line.out = &out;
    if (!head(&line))
    {
        return 0;
    }
    // the rest of the block lies inside it
    const embed_word tail = block->length - (embed_word)(rest - block->text);
    if (mmgr_line_put_n(&out, rest, tail) != tail)
    {
        return 0;
    }
    vertex_span_put(args, block, out.at);
    return 1;
}

// The lines of the block of the attachment `at` of `skeleton` into `block`, from the run of the read. The cell of the
// text is the answer, and the caller gives it back. EMBED_NULL where the lines do not read
static char *vertex_block_taken(const R2dSkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, unsigned int at,
                                VertexBlock *block)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    // the call only reads the run
    R2dSkeletonRun run = read->run;
    block->line = attachment->line;
    block->lines = (attachment->end_line - attachment->line) + 1u;
    char *const cell = EMBED_CALL(r2d_skeleton_run.taken, R2dSkeletonRunCfg, .run = &run, .line = attachment->line,
                                  .last = attachment->end_line, .length_out = &block->from_length);
    block->from = cell;
    return cell;
}

int r2d_skeleton_vertex_text_put(const R2dSkeletonVertexTextCfg *args)
{
    const R2dSkeletonVertexRead *const read = args->read;
    const unsigned int at =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton_read,
                   .kind = REDDO2D_LINE_ATTACHMENT, .line = args->line);
    VertexBlock block = {.line = args->line};
    char *const from = (at != REDDO2D_NONE) ? vertex_block_taken(read, args->skeleton_read, at, &block) : EMBED_NULL;
    if (from == EMBED_NULL)
    {
        return 0;
    }
    // with a head, the block goes into a cell first, as its first line goes onto the write from another text
    char *const cell = (args->head != EMBED_NULL)
                           ? g_platform_guard->temporary_buf_alloc(R2D_SKELETON_BLOCK_BYTES, read->run.owner)
                           : EMBED_NULL;
    unsigned int lines = 0u;
    int put = 0;
    if ((args->head == EMBED_NULL) || (cell != EMBED_NULL))
    {
        VerbaLinea out = mmgr_line_over((cell != EMBED_NULL) ? cell : args->write_out->put, R2D_SKELETON_BLOCK_BYTES);
        put = EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = from,
                         // a block of a text under REDDO2D_FILE_BYTES fits an unsigned int
                         .length = (unsigned int)block.from_length, .line = 1u, .skeleton_read = args->skeleton_read,
                         .vertices_read = args->vertices_read, .out = &out, .lines_out = &lines);
        block.text = cell;
        block.length = out.at;
        block.lines = lines;
    }
    if (put && (cell == EMBED_NULL))
    {
        vertex_span_put(args, &block, block.length);
    }
    else if (put)
    {
        put = vertex_block_put(args, &block, args->head, args->values_read);
    }
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, read->run.owner);
    }
    g_platform_guard->buf_release(from, read->run.owner);
    return put;
}

int r2d_skeleton_vertex_text_stated(const R2dSkeletonVertexTextCfg *args)
{
    static const float s_still[3] = {0.0f, 1.0f, 1.0f};
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const R2dSkeletonVertexRead *const read = args->read;
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    const int inherits = args->change == R2D_SKELETON_MESH_INHERITS;
    const unsigned int type = inherits ? REDDO2D_ATTACHMENT_LINKEDMESH : REDDO2D_ATTACHMENT_MESH;
    VertexBlock block = {.line = read->line};
    char *const from = ((at != REDDO2D_NONE) && (skeleton->attachments[at].type == type))
                           ? vertex_block_taken(read, skeleton, at, &block)
                           : EMBED_NULL;
    if (from == EMBED_NULL)
    {
        return 0;
    }
    const char *const stop =
        EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = from, .end = from + block.from_length);
    const unsigned int turned = inherits ? REDDO2D_ATTACHMENT_TIMELINES : REDDO2D_ATTACHMENT_WIREFRAME;
    const int on = skeleton->attachments[at].value[turned] != 0.0;
    const Reddo2dEditCfg values = {.transform_read = s_still,
                                   .key_word = inherits ? "timelines" : "wireframe",
                                   .value_word = on ? "false" : "true"};
    // the line stops after it starts
    block.text = from;
    block.length = (embed_word)(stop - from);
    block.lines = 1u;
    const int freezes = args->change == R2D_SKELETON_MESH_FREEZES;
    const int put = vertex_block_put(args, &block,
                                     freezes ? reddo2d_edit_mesh.transformed : reddo2d_edit.attachment_keyed, &values);
    g_platform_guard->buf_release(from, read->run.owner);
    return put;
}

// 1 where a piece of the run differs from the lines of the text that it replaces
static int vertex_run_differs(const R2dSkeletonRun *run)
{
    int differs = 0;
    for (unsigned long long each = 0ULL; !differs && (each < run->pieces.count); each += 1ULL)
    {
        Reddo2dSkeletonPiece piece = {0u, 0u, 0u, 0u};
        (void)platform_array_read(&run->pieces, each, &piece);
        // the call only reads the run
        R2dSkeletonRun read = *run;
        unsigned long long length = 0ULL;
        char *const from = EMBED_CALL(r2d_skeleton_run.taken, R2dSkeletonRunCfg, .run = &read, .line = piece.line,
                                      .last = piece.line + piece.out - 1u, .length_out = &length);
        // the last line of a piece has its line end, and the lines of the text come with none
        differs = (from == EMBED_NULL) || (piece.bytes != ((embed_word)length + 1u)) ||
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = run->cell + piece.from, .other = from,
                              .bytes = (embed_word)length) != 0);
        if (from != EMBED_NULL)
        {
            g_platform_guard->buf_release(from, run->owner);
        }
    }
    return differs;
}

void r2d_skeleton_vertex_text_carried(const R2dSkeletonVertexTextCfg *args)
{
    R2dSkeletonRun *const run = &args->read_out->run;
    if (EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = run, .way = REDDO2D_PIECES_RENAME,
                   .edit = reddo2d_edit_vertices.carried, .values_read = args->values_read) &&
        !vertex_run_differs(run))
    {
        run->line = 0u;
    }
}
