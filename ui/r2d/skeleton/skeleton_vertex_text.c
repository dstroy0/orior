// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_text.c: the block of an attachment in the text of a skeleton, written again. The engine writes the
// vertices and the statement (edit.h, edit_mesh.h, edit_vertices.h)
#include "skeleton_vertex_text.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/edit_mesh_place.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/text/text.h"

#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// a block: its text and its length, its first line from 1, and the count of its lines
typedef struct
{
    const char *text;
    size_t length;
    unsigned int line;
    unsigned int lines;
} VertexBlock;

// the use of the read at `context` that takes a parameter first
static void vertex_called(const Reddo2dSkeleton *skeleton, void *context)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)context;
    read->called(read->call, skeleton, context);
}

void r2d_skeleton_vertex_text_read(const EachTextLengthCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    if (args->length >= REDDO2D_FILE_BYTES)
    {
        return;
    }
    read->text = args->text;
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    read->length = (unsigned int)args->length;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = (read->called != NULL) ? vertex_called : read->use, .context = read, .owner = read->run.owner);
}

// the start of the line that is `count` lines after the one at `from` in the text of the read, NULL past its end
static const char *vertex_line(const R2dSkeletonVertexRead *read, const char *from, unsigned long long count)
{
    return EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = from,
                      .end = read->text + read->length, .lines = count);
}

// The write of `bytes` bytes made whole, in the place of the `lines` lines from the line `line` from 1
static void vertex_span_put(const R2dSkeletonVertexTextCfg *args, unsigned int line, unsigned int lines, size_t bytes)
{
    const R2dSkeletonVertexRead *const read = args->read;
    R2dSkeletonVertexWrite *const write = args->write_out;
    const char *const end = read->text + read->length;
    const char *const from = vertex_line(read, read->text, (unsigned long long)line - 1ULL);
    const char *const last = (from != NULL) ? vertex_line(read, from, (unsigned long long)lines - 1ULL) : NULL;
    if (last == NULL)
    {
        return;
    }
    const char *const stop = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = last, .end = end);
    write->first = (unsigned long long)line - 1ULL;
    write->last = write->first + (unsigned long long)lines - 1ULL;
    // the line stops after it starts
    write->units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = last, .size = (size_t)(stop - last));
    write->length = bytes;
    // the span lies inside the text, and so its length is not negative
    write->differs = (bytes != (size_t)(stop - from)) ||
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = write->put, .other = from, .bytes = bytes) != 0);
    write->made = 1;
}

// The block `block` onto the write, with its first line from `head` and the values `values`. 1, or 0 where the line has
// no statement or the room is full
static int vertex_block_put(const R2dSkeletonVertexTextCfg *args, const VertexBlock *block,
                            int (*head)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *values)
{
    const char *const rest = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = block->text,
                                        .end = block->text + block->length);
    VerbaLinea out = mmgr_line_over(args->write_out->put, sizeof(args->write_out->put));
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
    const size_t tail = block->length - (size_t)(rest - block->text);
    if (mmgr_line_put_n(&out, rest, tail) != tail)
    {
        return 0;
    }
    vertex_span_put(args, block->line, block->lines, out.at);
    return 1;
}

int r2d_skeleton_vertex_text_put(const R2dSkeletonVertexTextCfg *args)
{
    const R2dSkeletonVertexRead *const read = args->read;
    // with a head, the block goes into a cell first, as its first line goes onto the write from another text
    char *const cell =
        (args->head != NULL) ? g_platform_guard->temporary_buf_alloc(R2D_SKELETON_BLOCK_BYTES, read->run.owner) : NULL;
    if ((args->head != NULL) && (cell == NULL))
    {
        return 0;
    }
    VerbaLinea out = mmgr_line_over((cell != NULL) ? cell : args->write_out->put, R2D_SKELETON_BLOCK_BYTES);
    unsigned int lines = 0u;
    int put = EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = read->text, .length = read->length,
                         .line = args->line, .skeleton_read = args->skeleton_read, .vertices_read = args->vertices_read,
                         .out = &out, .lines_out = &lines);
    if (put && (cell == NULL))
    {
        vertex_span_put(args, args->line, lines, out.at);
    }
    if (put && (cell != NULL))
    {
        const VertexBlock block = {.text = cell, .length = out.at, .line = args->line, .lines = lines};
        put = vertex_block_put(args, &block, args->head, args->values_read);
    }
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, read->run.owner);
    }
    return put;
}

int r2d_skeleton_vertex_text_stated(const R2dSkeletonVertexTextCfg *args)
{
    static const float s_still[3] = {0.0f, 1.0f, 1.0f};
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const R2dSkeletonVertexRead *const read = args->read;
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    const char *const from = vertex_line(read, read->text, (unsigned long long)read->line - 1ULL);
    const int inherits = args->change == R2D_SKELETON_MESH_INHERITS;
    const unsigned int type = inherits ? REDDO2D_ATTACHMENT_LINKEDMESH : REDDO2D_ATTACHMENT_MESH;
    if ((at == REDDO2D_NONE) || (from == NULL) || (skeleton->attachments[at].type != type))
    {
        return 0;
    }
    const char *const stop =
        EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = from, .end = read->text + read->length);
    const unsigned int turned = inherits ? REDDO2D_ATTACHMENT_TIMELINES : REDDO2D_ATTACHMENT_WIREFRAME;
    const int on = skeleton->attachments[at].value[turned] != 0.0;
    const Reddo2dEditCfg values = {.transform_read = s_still,
                                   .key_word = inherits ? "timelines" : "wireframe",
                                   .value_word = on ? "false" : "true"};
    // the line stops after it starts
    const VertexBlock block = {.text = from, .length = (size_t)(stop - from), .line = read->line, .lines = 1u};
    const int freezes = args->change == R2D_SKELETON_MESH_FREEZES;
    return vertex_block_put(args, &block, freezes ? reddo2d_edit_mesh.transformed : reddo2d_edit.attachment_keyed,
                            &values);
}

// 1 where the `bytes` bytes of the run of the read differ from the lines of the text that they replace
static int vertex_run_differs(const R2dSkeletonVertexRead *read, const unsigned int *places, size_t bytes)
{
    const char *const from = vertex_line(read, read->text, (unsigned long long)places[0] - 1ULL);
    const char *const to = (places[1] != 0u) ? vertex_line(read, read->text, (unsigned long long)places[1] - 1ULL)
                                             : (read->text + read->length);
    // the lines lie inside the text, and so their bytes are not negative
    return (from == NULL) || (to == NULL) || ((size_t)(to - from) != bytes) ||
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read->run.cell, .other = from, .bytes = bytes) != 0);
}

void r2d_skeleton_vertex_text_carried(const R2dSkeletonVertexTextCfg *args)
{
    R2dSkeletonVertexRead *const read = args->read_out;
    const size_t room = EMBED_CALL(reddo2d_mesh_place.vertices_room, Reddo2dMeshPlaceCfg,
                                   .skeleton_read = args->values_read->skeleton_read, .length = read->length,
                                   .vertices_read = args->values_read->vertices_read);
    read->run.text = read->text;
    read->run.length = read->length;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, read->run.owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    Reddo2dEditCfg carried = *args->values_read;
    carried.text = read->text;
    carried.length = read->length;
    carried.out = &out;
    carried.places_out = places;
    carried.lines_out = &line;
    carried.owner = read->run.owner;
    const int changes = reddo2d_edit_vertices.carried(&carried) && vertex_run_differs(read, places, out.at);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = changes ? line : 0u);
}
