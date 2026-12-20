// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_vertices.c: the selected path, `boundingbox` or clip of the skeleton editor, and the drag of its
// vertices. A press on a vertex of an outline selects its attachment and the vertex. With Ctrl, the press puts the
// vertex into the selection or out of it. A press on the row of the attachment in the tree selects it too.
//
// In setup mode, a press without Ctrl begins a drag of the selected vertices (edit.h). Each move reads the text of the
// view once and poses its setup. The block of the attachment then takes its new lines of `vertices` as one replace,
// and the writes of one drag undo as one step.
//
// Closed and Constant Speed of Spine turn the keys `closed` and `constantSpeed` of the statement of a path. The
// selection holds its `slot`, and each read of the tree follows the attachment that the `slot` shows
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the block of an attachment that a write puts at most
#define SKELETON_VERTEX_BLOCK_BYTES (64u * 1024u)

// The drag that a press began: whether one holds, and whether a write of it went to the view. The line of the
// statement of the attachment from 1 follows, with the place of the press. The drag of the edit and the vertices of a
// move end the record
typedef struct
{
    int held;
    int written;
    unsigned int line;
    float x;
    float y;
    Reddo2dEditVertexDrag drag;
    Reddo2dEditVertices made;
} SkeletonVertexDrag;

// The write of a block: whether it is whole, and whether it changes the text. Its first and its last line from 0
// follow, with the UTF-16 units of its last line. Its length and its bytes end the record
typedef struct
{
    int made;
    int differs;
    unsigned long long first;
    unsigned long long last;
    unsigned long long units;
    unsigned long long length;
    char put[SKELETON_VERTEX_BLOCK_BYTES];
} SkeletonVertexWrite;

static SkeletonVertexDrag s_vertex_drag;
static SkeletonVertexWrite s_vertex_write;

// the keys of the statement of a path that Closed and Constant Speed turn, in the order of CLI_SKELETON_SHAPE_*
static const char *const s_shape_keys[CLI_SKELETON_SHAPE_KEYS] = {"closed", "constantSpeed"};
static const unsigned int s_shape_values[CLI_SKELETON_SHAPE_KEYS] = {REDDO2D_ATTACHMENT_CLOSED,
                                                                     REDDO2D_ATTACHMENT_CONSTANT_SPEED};

// the attachment of a path, a `boundingbox` or a clip
static int vertices_typed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING);
}

void skeleton_editor_shape_cleared(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->shape = 0u;
    editor->path_editing = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->vertex_picks, .val = 0, .bytes = sizeof(editor->vertex_picks));
}

// the `slot` `slot` selected, with no vertex selected where the selection changes
static void vertices_shaped(unsigned int slot)
{
    if (g_skeleton_editor.shape != (slot + 1u))
    {
        skeleton_editor_shape_cleared();
        g_skeleton_editor.shape = slot + 1u;
    }
}

Reddo2dPose *skeleton_editor_vertices_posed(const Reddo2dSkeleton *skeleton)
{
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose != NULL)
    {
        skeleton_editor_posed(skeleton, pose);
    }
    return pose;
}

unsigned int skeleton_editor_vertices_shown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const unsigned int slot = g_skeleton_editor.shape - 1u;
    return ((g_skeleton_editor.shape != 0u) && (slot < skeleton->count.slots)) ? pose->slots[slot].attachment
                                                                               : REDDO2D_NONE;
}

// the type of the attachment `attachment` of the selection kept, and whether a path closes and has a constant speed
static void vertices_kept(const Reddo2dAttachment *attachment)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->shape_type = attachment->type;
    editor->shape_closed = (attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0) ? 1u : 0u;
    editor->shape_constant = (attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0) ? 1u : 0u;
}

void skeleton_editor_shape_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->shape == 0u)
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    const unsigned int at = (pose != NULL) ? skeleton_editor_vertices_shown(skeleton, pose) : REDDO2D_NONE;
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if ((at == REDDO2D_NONE) || !vertices_typed(skeleton->attachments[at].type))
    {
        skeleton_editor_shape_cleared();
        return;
    }
    vertices_kept(&skeleton->attachments[at]);
}

// the text of the view given to the use of the read, through its skeleton
static void vertices_text_read(const EachTextLengthCfg *args)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)args->context;
    if (args->length >= REDDO2D_FILE_BYTES)
    {
        return;
    }
    read->text = args->text;
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    read->length = (unsigned int)args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = read->use, .context = read});
}

// the place after the `count` line ends that follow `from` in the text of the read, NULL past its end
static const char *vertices_lines_jumped(const SkeletonVertexRead *read, const char *from, unsigned long long count)
{
    const char *const end = read->text + read->length;
    // the walk jumps from each line end to the next
    for (unsigned long long at = 0ULL; (at < count) && (from != NULL); at += 1ULL)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
        from = (next != NULL) ? next + 1 : NULL;
    }
    return from;
}

// The `lines` lines from the line `line`, from 1, that the write of `out` replaces, kept on the write
static void vertices_span_kept(const SkeletonVertexRead *read, unsigned int line, unsigned int lines,
                               const VerbaLinea *out)
{
    SkeletonVertexWrite *const write = &s_vertex_write;
    const char *const end = read->text + read->length;
    const char *const from = vertices_lines_jumped(read, read->text, (unsigned long long)line - 1ULL);
    const char *const last =
        (from != NULL) ? vertices_lines_jumped(read, from, (unsigned long long)lines - 1ULL) : NULL;
    if (last == NULL)
    {
        return;
    }
    const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = last, .val = '\n', .bytes = (size_t)(end - last));
    const char *const stop = (next != NULL) ? next : end;
    write->first = (unsigned long long)line - 1ULL;
    write->last = write->first + (unsigned long long)lines - 1ULL;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned long long
    write->units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = last, .size = (size_t)(stop - last));
    write->length = out->at;
    // the span lies inside the text, below REDDO2D_FILE_BYTES
    const unsigned long long span = (unsigned long long)(stop - from);
    write->differs = (out->at != span) ||
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = write->put, .other = from, .bytes = out->at) != 0);
    write->made = 1;
}

void skeleton_editor_vertices_each(const char *key, SkeletonVertexRead *read)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = vertices_text_read, .context = read);
}

int skeleton_editor_vertices_replaced(const char *key, unsigned int drag)
{
    SkeletonVertexWrite *const write = &s_vertex_write;
    const int made = write->made;
    // the write goes to the view once
    write->made = 0;
    if (!made || !write->differs)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write->put,
                                .length = write->length,
                                .from = {write->first, 0ULL},
                                .to = {write->last, write->units},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    if (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) == 0)
    {
        return 0;
    }
    // the cursor stays on the statement of the attachment, and its row in the tree stays lit
    const ViewInput placed = {.type = VIEW_POSITION, .row = write->first, .column = 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
    return 1;
}

// The line of the statement of the attachment of the selection found, and the drag begun where the read asks
static void vertices_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    read->found = (at != REDDO2D_NONE) ? skeleton->attachments[at].line : 0u;
    if (at != REDDO2D_NONE)
    {
        vertices_kept(&skeleton->attachments[at]);
    }
    if (read->begins && (at != REDDO2D_NONE))
    {
        s_vertex_drag.held =
            EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = pose,
                       .slot = g_skeleton_editor.shape - 1u, .vertex_picks = g_skeleton_editor.vertex_picks,
                       .x = read->x, .y = read->y, .vertex_drag = &s_vertex_drag.drag);
        s_vertex_drag.line = read->found;
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The nearest vertex to the place of `args` inside its grip, among the vertices of each outline on show. Where `own`
// is 1, only the outline of the selection counts. The `slot` and the vertex go into `slot_out` and `vertex_out`
static void vertices_nearest(const CliSkeletonEditorCfg *args, int own, unsigned int *slot_out,
                             unsigned int *vertex_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    float nearest = args->grip * args->grip;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        if ((outline->attachment == REDDO2D_NONE) || (own && (editor->shape != (outline->slot + 1u))))
        {
            continue;
        }
        const float *const places = &editor->outline_places[2u * outline->first];
        for (unsigned int vertex = 0u; vertex < outline->count; vertex += 1u)
        {
            const float across = places[2u * vertex] - args->x;
            const float down = places[(2u * vertex) + 1u] - args->y;
            const float far = (across * across) + (down * down);
            *slot_out = (far <= nearest) ? outline->slot : *slot_out;
            *vertex_out = (far <= nearest) ? vertex : *vertex_out;
            nearest = (far <= nearest) ? far : nearest;
        }
    }
}

// The line from 1 of the statement of the selected attachment, read from the text of the view `key`. Where `begins`
// is 1, a drag of the selected vertices begins at `x`, `y`. With `written` at 1, its first move joins the last write
static unsigned long long vertices_grabbed(const char *key, float x, float y, int begins, int written)
{
    SkeletonVertexRead read = {.use = vertices_begun, .x = x, .y = y, .begins = begins};
    s_vertex_drag.held = 0;
    s_vertex_drag.written = written;
    s_vertex_drag.x = x;
    s_vertex_drag.y = y;
    skeleton_editor_vertices_each(key, &read);
    return read.found;
}

unsigned long long cli_skeleton_vertices_pressed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    vertices_nearest(args, args->at == 0u, &slot, &vertex);
    if ((vertex == REDDO2D_NONE) || (vertex >= REDDO2D_EDIT_VERTICES))
    {
        return 0ULL;
    }
    vertices_shaped(slot);
    unsigned long long *const word = &editor->vertex_picks[vertex / 64u];
    const unsigned long long bit = 1ULL << (vertex % 64u);
    const int picked = (*word & bit) != 0ULL;
    if (!args->adds && !picked)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->vertex_picks, .val = 0, .bytes = sizeof(editor->vertex_picks));
    }
    *word = args->adds ? (*word ^ bit) : (*word | bit);
    return vertices_grabbed(args->key, args->x, args->y, !args->adds && (editor->mode == CLI_SKELETON_EDITOR_SETUP), 0);
}

void skeleton_editor_vertices_grabbed(const char *key, float x, float y)
{
    (void)vertices_grabbed(key, x, y, 1, 1);
}

int skeleton_editor_vertices_held(void)
{
    return s_vertex_drag.held;
}

// The selected vertices moved to the place of the read, and the block of their attachment written
static void vertices_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    EMBED_CALL(reddo2d_edit.vertices_moved, Reddo2dEditCfg, .vertex_drag_read = &s_vertex_drag.drag, .pose_read = pose,
               .x = read->x, .y = read->y, .keep = read->keep, .vertices_out = &s_vertex_drag.made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    skeleton_editor_vertices_put(read, skeleton, &s_vertex_drag.made, s_vertex_drag.line);
}

void skeleton_editor_vertices_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                  const Reddo2dEditVertices *made, unsigned int line)
{
    VerbaLinea out = mmgr_line_over(s_vertex_write.put, sizeof(s_vertex_write.put));
    unsigned int lines = 0u;
    if (EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = read->text, .length = read->length,
                   .line = line, .skeleton_read = skeleton, .vertices_read = made, .out = &out, .lines_out = &lines))
    {
        vertices_span_kept(read, line, lines, &out);
    }
}

int skeleton_editor_vertices_dragged(const char *key, float x, float y, unsigned int keep)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!s_vertex_drag.written && (x == s_vertex_drag.x) && (y == s_vertex_drag.y))
    {
        return 0;
    }
    SkeletonVertexRead read = {.use = vertices_moved, .x = x, .y = y, .keep = keep};
    s_vertex_write.made = 0;
    skeleton_editor_vertices_each(key, &read);
    const int taken = skeleton_editor_vertices_replaced(key, s_vertex_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_vertex_drag.written = s_vertex_drag.written || taken;
    return taken;
}

void skeleton_editor_vertices_released(void)
{
    s_vertex_drag.held = 0;
    s_vertex_drag.written = 0;
}

// The selection found from the row of the tree at the line of the read: the attachment of a row whose `slot` shows
// it. A row of another kind ends the selection
static void vertices_row_shaped(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    unsigned int found = REDDO2D_NONE;
    unsigned int kept = REDDO2D_NONE;
    for (unsigned int at = 0u; (pose != NULL) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int shown = (attachment->line == read->line) && vertices_typed(attachment->type) &&
                          (pose->slots[attachment->slot].attachment == at);
        found = shown ? attachment->slot : found;
        kept = shown ? at : kept;
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if (found == REDDO2D_NONE)
    {
        skeleton_editor_shape_cleared();
        return;
    }
    vertices_shaped(found);
    vertices_kept(&skeleton->attachments[kept]);
}

void cli_skeleton_vertices_shaped(const CliSkeletonEditorCfg *args)
{
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    SkeletonVertexRead read = {.use = vertices_row_shaped, .line = (unsigned int)args->line};
    skeleton_editor_vertices_each(args->key, &read);
}

// The block `block` of `length` bytes and `lines` lines, at the line `line` from 1, kept on the write. Its first line
// takes the key `key` of CLI_SKELETON_SHAPE_* at the value `value`
static void vertices_block_keyed(const SkeletonVertexRead *read, const char *block, size_t length, unsigned int lines,
                                 unsigned int line, unsigned int key, unsigned int value)
{
    const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = block, .val = '\n', .bytes = length);
    const char *const rest = (next != NULL) ? next : block + length;
    VerbaLinea out = mmgr_line_over(s_vertex_write.put, sizeof(s_vertex_write.put));
    // the first line of a block under SKELETON_VERTEX_BLOCK_BYTES fits an unsigned int
    const unsigned int header = (unsigned int)(rest - block);
    if (!EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = block, .length = header,
                    .key_word = s_shape_keys[key], .value_word = (value != 0u) ? "true" : "false", .out = &out))
    {
        return;
    }
    // the rest of the block lies inside it
    const size_t tail = length - (size_t)(rest - block);
    if (mmgr_line_put_n(&out, rest, tail) != tail)
    {
        return;
    }
    vertices_span_kept(read, line, lines, &out);
    // the strip shows the new value before the next bake of the text
    unsigned int *const shown[CLI_SKELETON_SHAPE_KEYS] = {&g_skeleton_editor.shape_closed,
                                                          &g_skeleton_editor.shape_constant};
    *shown[key] = value;
}

void skeleton_editor_vertices_keyed_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                        const Reddo2dEditVertices *made, unsigned int line, unsigned int key)
{
    char *const block = (key < CLI_SKELETON_SHAPE_KEYS)
                            ? g_platform_guard->temporary_buf_alloc(SKELETON_VERTEX_BLOCK_BYTES, g_skeleton_owner)
                            : NULL;
    if (block == NULL)
    {
        return;
    }
    const unsigned int values[CLI_SKELETON_SHAPE_KEYS] = {made->closed, made->constant};
    VerbaLinea whole = mmgr_line_over(block, SKELETON_VERTEX_BLOCK_BYTES);
    unsigned int lines = 0u;
    if (EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = read->text, .length = read->length,
                   .line = line, .skeleton_read = skeleton, .vertices_read = made, .out = &whole, .lines_out = &lines))
    {
        vertices_block_keyed(read, block, whole.at, lines, line, key, values[key]);
    }
    g_platform_guard->buf_release(block, g_skeleton_owner);
}

// The block of the selected path written again with the key of the read turned. A path whose speed is not constant
// takes its `lengths` again, as Spine measures them with the new key. The selection keeps the new value
static void vertices_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = &s_vertex_drag.made;
    const int taken = (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_PATH) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = g_skeleton_editor.shape - 1u, .vertices_out = made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const int on = attachment->value[s_shape_values[read->at]] != 0.0;
    unsigned int *const values[CLI_SKELETON_SHAPE_KEYS] = {&made->closed, &made->constant};
    *values[read->at] = on ? 0u : 1u;
    skeleton_editor_vertices_keyed_put(read, skeleton, made, attachment->line, read->at);
}

int cli_skeleton_vertices_keyed(const CliSkeletonEditorCfg *args)
{
    if (args->at >= CLI_SKELETON_SHAPE_KEYS)
    {
        return 0;
    }
    SkeletonVertexRead read = {.use = vertices_keyed, .at = args->at};
    s_vertex_write.made = 0;
    skeleton_editor_vertices_each(args->key, &read);
    return skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE);
}
