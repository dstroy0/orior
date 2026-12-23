// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_drag.c: the drag of a bone in the viewport of the skeleton editor. A press on a bone reads the text
// of the view once. It poses the setup as the bake does, and begins a drag of the bone (edit.h). In animate mode the
// pose is that of the frame on show, with its changes. The read takes its tables and its pose each in a temporary
// cell, and gives both back.
//
// Each move gives the bone its new values. In setup mode the statement of the bone takes them. The statement is a line
// of the text, and the view takes the new line as one replace. In animate mode the values are a change of the bone
// that no key holds (skeleton_editor_pose.c). While Adjust is on, they change the selected keys of the bone in place
// of that (skeleton_editor_adjust.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a statement of a bone that a drag writes at most
#define SKELETON_DRAG_LINE_BYTES 1024u

// The drag that a press began: whether one holds, and whether it is a drag of the Pose tool on a chain. Then come the
// line of the statement of its bone from 0, and the place of the bone. Then come whether a write of it went to the
// view, and the place of the press in the units of the pose. Last comes the drag of the edit
typedef struct
{
    int held;
    int chained;
    unsigned long long line;
    unsigned int bone;
    int written;
    float x;
    float y;
    Reddo2dEditDrag drag;
} SkeletonDrag;

static SkeletonDrag s_skeleton_drag;

// The read of a press: the place of the press in the units of the pose, and the reach of a press. Then the line of the
// statement of the bone, from 0, the place of the bone, and whether the drag began. Last comes whether it is a drag of
// the Pose tool on a chain
typedef struct
{
    float x;
    float y;
    float grip;
    unsigned long long line;
    unsigned int bone;
    int begun;
    int chained;
} SkeletonDragRead;

// The write of a move: the values of the bone and the bits of those that changed, and the line of the statement. Then
// the new line, its length, and the UTF-16 units of the line that it replaces. Last, whether the line changed
typedef struct
{
    const Reddo2dPoseValues *values;
    unsigned int changed;
    unsigned long long line;
    char put[SKELETON_DRAG_LINE_BYTES];
    unsigned long long length;
    unsigned long long units;
    int differs;
} SkeletonDragWrite;

// The pose of `skeleton` that the editor shows, in a temporary cell. The drag of the bone whose statement is at the
// line of the read then begins from that pose, and the pose goes back
static void drag_skeleton_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonDragRead *const read = (SkeletonDragRead *)context;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int bone = REDDO2D_NONE;
    // the lines of a skeleton count from 1
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        bone = ((unsigned long long)skeleton->bones[at].line == read->line + 1ULL) ? at : bone;
    }
    Reddo2dPose *const pose =
        (bone != REDDO2D_NONE) ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner) : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    // the Pose tool translates the bone from a press at its origin, and else turns its chain
    const Reddo2dPoseBone *const posed = &pose->bones[bone];
    const float across = read->x - posed->world_x;
    const float down = read->y - posed->world_y;
    const int posing = editor->tool == R2D_SKELETON_TOOL_POSE;
    const int origin = ((across * across) + (down * down)) <= (read->grip * read->grip);
    read->chained = posing && !origin;
    if (read->chained)
    {
        skeleton_editor_chain_begun(skeleton, pose, bone);
    }
    const unsigned int tool = posing ? REDDO2D_TOOL_TRANSLATE : editor->tool;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = tool, .axes = editor->axes,
               .x = read->x, .y = read->y, .drag = &s_skeleton_drag.drag);
    read->bone = bone;
    read->begun = 1;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the skeleton in the text of the view read, and the drag begun from its setup pose
static void drag_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = drag_skeleton_posed, .context = args->context});
}

int r2d_skeleton_editor_grabbed(const R2dSkeletonEditorCfg *args)
{
    SkeletonDragRead read = {args->x, args->y, args->grip, args->line, REDDO2D_NONE, 0, 0};
    s_skeleton_drag.held = 0;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = drag_text_read,
                     .context = &read);
    s_skeleton_drag.held = read.begun;
    s_skeleton_drag.chained = read.chained;
    s_skeleton_drag.line = args->line;
    s_skeleton_drag.bone = read.bone;
    s_skeleton_drag.written = 0;
    s_skeleton_drag.x = args->x;
    s_skeleton_drag.y = args->y;
    return read.begun;
}

// The statement at the line of the write found in the text of the view, and its new line written. The view takes the
// line after the walk of its text ends
static void drag_line_written(const EachTextLengthCfg *args)
{
    SkeletonDragWrite *const write = (SkeletonDragWrite *)args->context;
    const char *const end = args->text + args->length;
    const char *from = args->text;
    // the walk jumps from each line end to the next
    for (unsigned long long at = 0ULL; (at < write->line) && (from != NULL); at += 1ULL)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
        from = (next != NULL) ? next + 1 : NULL;
    }
    if (from == NULL)
    {
        return;
    }
    const char *const stop = EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int length = (unsigned int)(((stop != NULL) ? stop : end) - from);
    VerbaLinea out = mmgr_line_over(write->put, sizeof(write->put));
    if (!EMBED_CALL(reddo2d_edit.written, Reddo2dEditCfg, .text = from, .length = length, .values_read = write->values,
                    .changed = write->changed, .out = &out))
    {
        return;
    }
    write->length = out.at;
    write->units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = from, .size = length);
    write->differs = (out.at != length) ||
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = write->put, .other = from, .bytes = length) != 0);
}

int r2d_skeleton_editor_dragged(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_bone_held())
    {
        return skeleton_editor_bone_dragged(args);
    }
    if (skeleton_editor_mesh_held())
    {
        return skeleton_editor_mesh_dragged(args->x, args->y, args->grip, args->keep);
    }
    if (skeleton_editor_paths_new_held())
    {
        return skeleton_editor_paths_new_dragged(args->key, args->x, args->y);
    }
    if (skeleton_editor_origin_held())
    {
        skeleton_editor_origin_dragged(args->x, args->y, args->grip);
        return 0;
    }
    if (skeleton_editor_region_held())
    {
        return skeleton_editor_region_dragged(args);
    }
    if (skeleton_editor_vertices_held())
    {
        return skeleton_editor_vertices_dragged(args->key, args->x, args->y, args->keep);
    }
    // a move that stays at the press writes nothing until the drag writes once
    const int still = !s_skeleton_drag.written && (args->x == s_skeleton_drag.x) && (args->y == s_skeleton_drag.y);
    if (!s_skeleton_drag.held || still)
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &s_skeleton_drag.drag, .x = args->x, .y = args->y,
                   .grip = args->grip, .keep = args->keep, .values_out = &values);
    const unsigned int drag = s_skeleton_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    if (s_skeleton_drag.chained)
    {
        int wrote = 0;
        const int chained = skeleton_editor_chain_dragged(args->key, args->x, args->y, drag, &wrote);
        s_skeleton_drag.written = s_skeleton_drag.written || wrote;
        return chained;
    }
    if ((g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE) &&
        skeleton_editor_adjusted(s_skeleton_drag.bone, &s_skeleton_drag.drag.local, &values, drag))
    {
        s_skeleton_drag.written = 1;
        return 1;
    }
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        int keyed = 0;
        if (!skeleton_editor_compensate_moved(args->key, s_skeleton_drag.bone, &values, changed, drag, &keyed))
        {
            keyed = skeleton_editor_dragged_keyed(s_skeleton_drag.bone, &values, changed, drag);
        }
        s_skeleton_drag.written = s_skeleton_drag.written || keyed;
        // the bones on show follow each move
        return 1;
    }
    int taken = 0;
    if (!skeleton_editor_compensate_moved(args->key, s_skeleton_drag.bone, &values, changed, drag, &taken))
    {
        taken = skeleton_editor_line_written(args->key, s_skeleton_drag.line, &values, changed, drag);
    }
    s_skeleton_drag.written = s_skeleton_drag.written || taken;
    return taken;
}

int skeleton_editor_line_written(const char *key, unsigned long long line, const Reddo2dPoseValues *values,
                                 unsigned int changed, unsigned int drag)
{
    SkeletonDragWrite write = {.values = values, .changed = changed, .line = line};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = drag_line_written, .context = &write);
    if (!write.differs)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write.put,
                                .length = write.length,
                                .from = {line, 0ULL},
                                .to = {line, write.units},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

void r2d_skeleton_editor_released(const R2dSkeletonEditorCfg *args)
{
    s_skeleton_drag.held = 0;
    s_skeleton_drag.chained = 0;
    s_skeleton_drag.written = 0;
    skeleton_editor_values_released();
    skeleton_editor_compensate_released();
    skeleton_editor_bone_released();
    skeleton_editor_picks_released();
    skeleton_editor_vertices_released();
    skeleton_editor_region_released();
    skeleton_editor_origin_released();
    skeleton_editor_paths_new_released();
    skeleton_editor_mesh_released();
    g_skeleton_editor.plot_hold = 0;
    g_skeleton_editor.sheet_hold = 0;
    skeleton_editor_preview_released();
    skeleton_editor_keys_released(args->now_ms);
    skeleton_editor_curve_released();
    skeleton_editor_favor_released();
}
