// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_vertices.c: the selected path, `boundingbox`, clip or mesh of the skeleton editor, and the drag of
// its vertices. A press on a vertex of an outline selects its attachment and the vertex. With Ctrl, the press puts the
// vertex into the selection or out of it. A press on the row of the attachment in the tree selects it too.
//
// A press without Ctrl begins a drag of the selected vertices (edit.h). Each move reads the text of the view once and
// poses it. In setup mode, the block of the attachment then takes its new lines of `vertices` as one replace. In
// animate mode, the attachment takes a deform (skeleton_editor_deform.c). The writes of one drag undo as one step.
//
// The selection holds its `slot`, and each read of the tree follows the attachment that the `slot` shows. A region is a
// selection too, with no vertices, and its drag changes its statement (skeleton_editor_region.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// The drag that a press began: whether one holds, and whether a write of it went to the view. The line of the
// statement of the attachment from 1 follows. Where that is the parent of a selected linked mesh, the line of the
// linked mesh comes next, else 0. Then comes the place of the press.
//
// Then come whether the drag is of a tool on
// the whole selection, whether it left the press, and the reach of the press. The tool, the axes, and the origin of a
// tool that a number moves come after it. The rotation and the scale of a mesh at
// the press follow. The drag of the edit and the vertices of a move come next. The paste ends the record, NULL for a
// drag
typedef struct
{
    int held;
    int written;
    unsigned int line;
    unsigned long long linked;
    float x;
    float y;
    int tooled;
    int moved;
    float grip;
    unsigned int tool;
    unsigned int axes;
    float center[2];
    float transform[3];
    Reddo2dEditVertexDrag drag;
    Reddo2dEditVertices made;
    const SkeletonVertexPaste *paste;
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

// the attachment of a path, a `boundingbox`, a clip, a mesh, a linked mesh or a region
static int vertices_typed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING) || (type == REDDO2D_ATTACHMENT_MESH) ||
           (type == REDDO2D_ATTACHMENT_LINKEDMESH) || (type == REDDO2D_ATTACHMENT_REGION);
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
    // a linked mesh has the vertices of its parent, and the tools take it as a mesh
    editor->shape_type =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? REDDO2D_ATTACHMENT_MESH : attachment->type;
    editor->shape_closed = (attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0) ? 1u : 0u;
    editor->shape_constant = (attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0) ? 1u : 0u;
}

void skeleton_editor_shape_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    skeleton_editor_camera_followed(skeleton);

    skeleton_editor_mesh_followed(skeleton);
    skeleton_editor_resize_followed(skeleton);
    if (editor->shape == 0u)
    {
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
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
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
        return;
    }
    vertices_kept(&skeleton->attachments[at]);
    skeleton_editor_wires_read(skeleton, at);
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

const char *skeleton_editor_lines_jumped(const SkeletonVertexRead *read, const char *from, unsigned long long count)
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

void skeleton_editor_vertices_span_kept(const SkeletonVertexRead *read, unsigned int line, unsigned int lines,
                                        const VerbaLinea *out)
{
    SkeletonVertexWrite *const write = &s_vertex_write;
    const char *const end = read->text + read->length;
    const char *const from = skeleton_editor_lines_jumped(read, read->text, (unsigned long long)line - 1ULL);
    const char *const last =
        (from != NULL) ? skeleton_editor_lines_jumped(read, from, (unsigned long long)lines - 1ULL) : NULL;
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

VerbaLinea skeleton_editor_vertices_write_over(void)
{
    return mmgr_line_over(s_vertex_write.put, sizeof(s_vertex_write.put));
}

void skeleton_editor_vertices_write_emptied(void)
{
    s_vertex_write.made = 0;
}

Reddo2dEditVertices *skeleton_editor_vertices_made(void)
{
    return &s_vertex_drag.made;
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
    const int linked = s_vertex_drag.held && (s_vertex_drag.linked != 0ULL);
    if (linked && (s_vertex_drag.linked > write->first))
    {
        // the linked mesh after its parent takes a new line where the block of the parent has a new count of lines
        unsigned long long ends = 0ULL;
        unsigned long long units = 0ULL;
        skeleton_editor_text_end(write->put, write->length, &ends, &units);
        s_vertex_drag.linked += ends - (write->last - write->first);
    }
    // the cursor stays on the statement of the attachment, and its row in the tree stays lit
    const ViewInput placed = {
        .type = VIEW_POSITION, .row = linked ? (s_vertex_drag.linked - 1ULL) : write->first, .column = 0ULL};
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

    if (read->begins && (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION))
    {
        (void)skeleton_editor_region_grabbed(skeleton, pose, at, read->x, read->y);
    }
    else if (read->begins && (at != REDDO2D_NONE))
    {
        s_vertex_drag.held = EMBED_CALL(
            reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = pose, .slot = g_skeleton_editor.shape - 1u,
            .vertex_picks = g_skeleton_editor.vertex_picks, .places_read = skeleton_editor_origin_given(), .x = read->x,
            .y = read->y, .vertex_drag = &s_vertex_drag.drag);
        // the vertices of a linked mesh go to its parent
        const Reddo2dAttachment *const source = &skeleton->attachments[s_vertex_drag.drag.press.attachment];
        s_vertex_drag.line = source->line;
        s_vertex_drag.linked = (source->line != read->found) ? read->found : 0u;
        const double *const value = source->value;
        // the rotation and the scale of a mesh are far inside the range of a float
        s_vertex_drag.transform[0] = (float)value[REDDO2D_ATTACHMENT_ROTATION];
        s_vertex_drag.transform[1] = (float)value[REDDO2D_ATTACHMENT_SCALE_X];
        s_vertex_drag.transform[2] = (float)value[REDDO2D_ATTACHMENT_SCALE_Y];
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The nearest vertex to the place of `args` inside its grip, among the vertices of each outline on show. Where `own`
// is 1, only the outline of the selection counts. A mesh shows its vertices to a press only while it is the selection,
// and a region has none.
// The `slot` and the vertex go into `slot_out` and `vertex_out`
static void vertices_nearest(const R2dSkeletonEditorCfg *args, int own, unsigned int *slot_out,
                             unsigned int *vertex_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    float nearest = args->grip * args->grip;
    // hidden outlines, and outlines with their selection off, take a press only as the selection
    const int passed = !skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SELECT) ||
                       !skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_SHOW);
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        const int selected = editor->shape == (outline->slot + 1u);
        if ((outline->attachment == REDDO2D_NONE) || (outline->type == REDDO2D_ATTACHMENT_REGION) ||
            (!selected && (own || passed || (outline->type == REDDO2D_ATTACHMENT_MESH))))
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

// The drag at the press `x`, `y`, with no vertex in it yet. With `written` at 1, its first move joins the last write
static void vertices_drag_put(float x, float y, int written)
{
    skeleton_editor_region_released();
    s_vertex_drag.held = 0;
    s_vertex_drag.tooled = 0;
    s_vertex_drag.moved = 0;
    s_vertex_drag.written = written;
    s_vertex_drag.tool = g_skeleton_editor.tool;
    s_vertex_drag.axes = g_skeleton_editor.axes;
    s_vertex_drag.x = x;
    s_vertex_drag.y = y;
}

// The image at the place of the read becomes the selection, and a drag of the tool begins on it. An image that is the
// selection already changes nothing
static void vertices_imaged(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = skeleton_editor_image_found(skeleton, pose, read->x, read->y);
    const unsigned int at = (slot != REDDO2D_NONE) ? pose->slots[slot].attachment : REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if ((at != REDDO2D_NONE) && read->finds)
    {
        read->found = skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && skeleton_editor_picks_several() && skeleton_editor_slot_picked(slot))
    {
        // the drag of the whole selection begins with this attachment
        vertices_shaped(slot);
        vertices_kept(&skeleton->attachments[at]);
        read->found = skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && ((slot + 1u) != g_skeleton_editor.shape))
    {
        vertices_shaped(slot);
        vertices_kept(&skeleton->attachments[at]);
        skeleton_editor_wires_read(skeleton, at);
        vertices_begun(skeleton, context);
    }
}

unsigned long long r2d_skeleton_vertices_imaged(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the edit of the vertices of an attachment keeps its selection, and Shear and the Pose tool take bones alone
    if ((editor->tool >= REDDO2D_TOOL_SHEAR) || editor->path_editing || (skeleton_editor_mesh_editing() != 0u))
    {
        return 0ULL;
    }
    vertices_drag_put(args->x, args->y, 0);
    SkeletonVertexRead read = {.use = vertices_imaged, .x = args->x, .y = args->y, .begins = 1, .finds = args->adds};
    skeleton_editor_vertices_each(args->key, &read);
    s_vertex_drag.tooled = s_vertex_drag.held;
    s_vertex_drag.grip = args->grip;
    return read.found;
}

// The line from 1 of the statement of the selected attachment, read from the text of the view `key`. Where `begins`
// is 1, a drag of the selected vertices begins at `x`, `y`. With `written` at 1, its first move joins the last write
static unsigned long long vertices_grabbed(const char *key, float x, float y, int begins, int written)
{
    SkeletonVertexRead read = {.use = vertices_begun, .x = x, .y = y, .begins = begins};
    vertices_drag_put(x, y, written);
    skeleton_editor_vertices_each(key, &read);
    return read.found;
}

unsigned long long r2d_skeleton_vertices_pressed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    const int several = skeleton_editor_picks_several();
    // the vertices of one attachment alone take a press first
    if (several && (args->at == 0u))
    {
        return 0ULL;
    }
    vertices_nearest(args, args->at == 0u, &slot, &vertex);
    if ((vertex == REDDO2D_NONE) || (vertex >= REDDO2D_EDIT_VERTICES))
    {
        return 0ULL;
    }
    if ((args->at != 0u) && (args->adds || (several && skeleton_editor_slot_picked(slot))))
    {
        // the view puts the attachment into the selection, or drags the whole selection
        return skeleton_editor_slot_line(slot);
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
    skeleton_editor_order_followed();
    return vertices_grabbed(args->key, args->x, args->y, !args->adds, 0);
}

int r2d_skeleton_vertices_alike(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long *const marks = skeleton_editor_deform_marks();
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    if (marks != NULL)
    {
        vertices_nearest(args, 1, &slot, &vertex);
    }
    if (vertex >= REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        count = (editor->outlines[at].slot == slot) ? editor->outlines[at].count : count;
    }
    // the words turn where the vertex has no mark, and a bit past the last vertex stays 0
    const int deformed = ((marks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
    const unsigned long long turn = deformed ? 0ULL : ~0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        const unsigned int before = word * 64u;
        const unsigned int left = (count > before) ? (count - before) : 0u;
        const unsigned long long own = (left >= 64u) ? ~0ULL : ((1ULL << left) - 1ULL);
        editor->vertex_picks[word] = (marks[word] ^ turn) & own;
    }
    skeleton_editor_order_followed();
    return 1;
}

int r2d_skeleton_vertices_tooled(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // an attachment takes no shear, and a press of the Pose tool in empty space begins a box
    if ((editor->shape == 0u) || (editor->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    float x = args->x;
    float y = args->y;
    skeleton_editor_handle_placed(&x, &y);
    (void)vertices_grabbed(args->key, x, y, 1, 0);
    s_vertex_drag.tooled = s_vertex_drag.held;
    s_vertex_drag.grip = args->grip;
    return s_vertex_drag.held || skeleton_editor_region_held();
}

void skeleton_editor_vertices_grabbed(const char *key, float x, float y)
{
    (void)vertices_grabbed(key, x, y, 1, 1);
}

int skeleton_editor_vertices_held(void)
{
    return s_vertex_drag.held;
}

// The write of the mesh of the drag, whose tool changed the transform at the press by `turn`: the degrees and the two
// shares. A tool on the whole mesh changes its rotation and its scale, and a tool on some vertices does not
static void vertices_mesh_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, const float *turn)
{
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= s_vertex_drag.drag.picks[word];
    }
    const int whole = s_vertex_drag.tooled && (picked == 0ULL);
    const float *const from = s_vertex_drag.transform;
    const float degrees = from[0] + (whole ? turn[0] : 0.0f);
    const float under = (degrees > 180.0f) ? (degrees - 360.0f) : degrees;
    const float transform[3] = {(under <= -180.0f) ? (under + 360.0f) : under, from[1] * (whole ? turn[1] : 1.0f),
                                from[2] * (whole ? turn[2] : 1.0f)};
    skeleton_editor_mesh_shape_put(read, skeleton, &s_vertex_drag.made, s_vertex_drag.line, transform);
}

// the places of the paste put onto the vertices of the press, and each other vertex stays
static void vertices_paste_put(const Reddo2dPose *pose)
{
    const SkeletonVertexPaste *const paste = s_vertex_drag.paste;
    const Reddo2dEditVertices *const press = &s_vertex_drag.drag.press;
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[press->slot].bone];
    float places[2u * REDDO2D_EDIT_VERTICES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = places, .src = press->world, .bytes = sizeof(places));
    for (unsigned int at = 0u; at < paste->count; at += 1u)
    {
        const unsigned int vertex = paste->vertex[at];
        if (vertex >= press->vertices)
        {
            continue;
        }
        const float x = paste->places[2u * at];
        const float y = paste->places[(2u * at) + 1u];
        places[2u * vertex] = paste->world ? x : ((bone->a * x) + (bone->b * y) + bone->world_x);
        places[(2u * vertex) + 1u] = paste->world ? y : ((bone->c * x) + (bone->d * y) + bone->world_y);
    }
    EMBED_CALL(reddo2d_edit_transform.vertices, Reddo2dEditCfg, .vertex_drag_read = &s_vertex_drag.drag,
               .pose_read = pose, .places_read = places, .vertices_out = &s_vertex_drag.made);
}

// The selected vertices moved to the place of the read, or changed by the tool of the drag. The block of their
// attachment is the write
static void vertices_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    float turn[3] = {0.0f, 1.0f, 1.0f};
    void (*const change)(const Reddo2dEditCfg *) =
        s_vertex_drag.tooled ? reddo2d_edit_vertices.transformed : reddo2d_edit.vertices_moved;
    if (s_vertex_drag.paste != NULL)
    {
        vertices_paste_put(pose);
    }
    else
    {
        EMBED_CALL(change, Reddo2dEditCfg, .vertex_drag_read = &s_vertex_drag.drag, .pose_read = pose, .x = read->x,
                   .y = read->y, .keep = read->keep, .tool = s_vertex_drag.tool, .axes = s_vertex_drag.axes,
                   .grip = s_vertex_drag.grip, .vertices_out = &s_vertex_drag.made, .transform_out = turn);
    }
    const int animate = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    if (animate)
    {
        skeleton_editor_deform_moved(skeleton, pose, &s_vertex_drag.made);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (animate)
    {
        return;
    }
    if (s_vertex_drag.made.type == REDDO2D_ATTACHMENT_MESH)
    {
        vertices_mesh_put(read, skeleton, turn);
        return;
    }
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
        skeleton_editor_vertices_span_kept(read, line, lines, &out);
    }
}

int skeleton_editor_vertices_dragged(const char *key, float x, float y, unsigned int keep)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!s_vertex_drag.written && (x == s_vertex_drag.x) && (y == s_vertex_drag.y))
    {
        return 0;
    }
    s_vertex_drag.moved = 1;
    if (!s_vertex_drag.tooled || (s_vertex_drag.tool == REDDO2D_TOOL_TRANSLATE))
    {
        skeleton_editor_origin_dropped();
    }
    SkeletonVertexRead read = {.use = vertices_moved, .x = x, .y = y, .keep = keep};
    s_vertex_write.made = 0;
    skeleton_editor_vertices_each(key, &read);
    const unsigned int drag = s_vertex_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // in animate mode the viewport shows the deform at each move, and Auto Key keys it
    const int animate = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int taken = animate ? skeleton_editor_deform_automatic(drag) : skeleton_editor_vertices_replaced(key, drag);
    s_vertex_drag.written = s_vertex_drag.written || taken;
    return animate || taken;
}

int skeleton_editor_vertices_tool_moved(const char *key, unsigned int tool, const float *press, const float *place,
                                        int continues)
{
    if (!continues || !s_vertex_drag.held)
    {
        (void)vertices_grabbed(key, 0.0f, 0.0f, 1, 0);
        if (!s_vertex_drag.held)
        {
            return 0;
        }
        const Reddo2dEditVertexDrag *const drag = &s_vertex_drag.drag;
        float *const center = s_vertex_drag.center;
        (void)EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = drag->press.world,
                         .count = drag->press.vertices, .options = drag->press.type, .vertex_picks = drag->picks,
                         .transform_out = center);
        center[0] = (drag->origin_given != 0u) ? drag->origin[0] : center[0];
        center[1] = (drag->origin_given != 0u) ? drag->origin[1] : center[1];
    }
    const float *const center = s_vertex_drag.center;
    s_vertex_drag.tooled = 1;
    // a number moves the vertices also where it is the number at the press, and the release keeps the selection
    s_vertex_drag.moved = 1;
    s_vertex_drag.tool = tool;
    s_vertex_drag.axes = REDDO2D_AXES_LOCAL;
    s_vertex_drag.grip = 0.0f;
    s_vertex_drag.drag.from_x = center[0] + press[0];
    s_vertex_drag.drag.from_y = center[1] + press[1];
    s_vertex_drag.x = s_vertex_drag.drag.from_x;
    s_vertex_drag.y = s_vertex_drag.drag.from_y;
    return skeleton_editor_vertices_dragged(key, center[0] + place[0], center[1] + place[1], 0u);
}

int skeleton_editor_vertices_pasted(const char *key, const SkeletonVertexPaste *paste)
{
    (void)vertices_grabbed(key, 0.0f, 0.0f, 1, 0);
    if (!s_vertex_drag.held)
    {
        skeleton_editor_region_released();
        return 0;
    }
    s_vertex_drag.paste = paste;
    // the paste gives the places, and a place off the press makes the move
    const int taken = skeleton_editor_vertices_dragged(key, 1.0f, 0.0f, 0u);
    s_vertex_drag.paste = NULL;
    skeleton_editor_vertices_released();
    return taken;
}

void skeleton_editor_vertices_released(void)
{
    // a press in empty space that no drag follows deselects the vertices, and keeps the attachment
    if (s_vertex_drag.held && s_vertex_drag.tooled && !s_vertex_drag.moved)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = g_skeleton_editor.vertex_picks, .val = 0,
                   .bytes = sizeof(g_skeleton_editor.vertex_picks));
    }
    s_vertex_drag.tooled = 0;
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
        skeleton_editor_wires_read(skeleton, REDDO2D_NONE);
        return;
    }
    vertices_shaped(found);
    vertices_kept(&skeleton->attachments[kept]);
    skeleton_editor_wires_read(skeleton, kept);
}

void r2d_skeleton_vertices_shaped(const R2dSkeletonEditorCfg *args)
{
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    SkeletonVertexRead read = {.use = vertices_row_shaped, .line = (unsigned int)args->line};
    skeleton_editor_vertices_each(args->key, &read);
}
