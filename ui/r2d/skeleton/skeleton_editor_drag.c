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

// The drag that a press began: whether one holds, and whether it is a drag of the Pose tool on a chain. Then come
// whether a write of it went to the
// view, and the place of the press in the units of the pose. Last comes the drag of the edit
typedef struct
{
    int held;
    int chained;
    int written;
    float x;
    float y;
    Reddo2dEditDrag drag;
} SkeletonDrag;

static SkeletonDrag s_skeleton_drag;
// the change of the last move, for each bone of the drag
static SkeletonEditorBones s_skeleton_drag_set;

// The read of a press: the place of the press in the units of the pose, and the reach of a press. Then the line of the
// statement of the bone, from 0, and whether the drag began. Last comes whether it is a drag of
// the Pose tool on a chain
typedef struct
{
    float x;
    float y;
    float grip;
    unsigned long long line;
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
    // an attachment takes the drag here only with others of the selection
    const int shaped = (bone == REDDO2D_NONE) && (editor->shape != 0u) && skeleton_editor_picks_several() &&
                       (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (editor->tool < REDDO2D_TOOL_SHEAR);
    Reddo2dPose *const pose = ((bone != REDDO2D_NONE) || shaped)
                                  ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner)
                                  : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    SkeletonEditorPress press = {.skeleton = skeleton,
                                 .pose = pose,
                                 .bone = bone,
                                 .attachment = REDDO2D_NONE,
                                 // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                 .line = (unsigned int)read->line + 1u,
                                 .tool = editor->tool,
                                 .axes = editor->axes,
                                 .x = read->x,
                                 .y = read->y};
    if (shaped)
    {
        press.attachment = skeleton_editor_item_begun(&press, editor->shape - 1u, &s_skeleton_drag.drag);
        read->begun = press.attachment != REDDO2D_NONE;
        skeleton_editor_bones_begun(&press);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
        return;
    }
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
    // the Pose tool translates the dragged bone alone
    press.alone = posing;
    press.tool = posing ? REDDO2D_TOOL_TRANSLATE : editor->tool;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = press.tool,
               .axes = editor->axes, .x = read->x, .y = read->y, .drag = &s_skeleton_drag.drag);
    skeleton_editor_bones_begun(&press);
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
    SkeletonDragRead read = {args->x, args->y, args->grip, args->line, 0, 0};
    skeleton_editor_handle_placed(&read.x, &read.y);
    s_skeleton_drag.held = 0;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = drag_text_read,
                     .context = &read);
    s_skeleton_drag.held = read.begun;
    s_skeleton_drag.chained = read.chained;
    s_skeleton_drag.written = 0;
    s_skeleton_drag.x = read.x;
    s_skeleton_drag.y = read.y;
    return read.begun;
}

// the move of the pointer to the place of `args` given to what the press holds, 1 where the view changed
static int drag_moved(const R2dSkeletonEditorCfg *args);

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
    // a handle under a press keeps the pointer on its line
    R2dSkeletonEditorCfg placed = *args;
    skeleton_editor_handle_placed(&placed.x, &placed.y);
    return drag_moved(&placed);
}

static int drag_moved(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_editor_bone_held())
    {
        return skeleton_editor_bone_dragged(args);
    }
    if (skeleton_editor_position_held())
    {
        return skeleton_editor_position_dragged(args);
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
    SkeletonEditorBones *const set = &s_skeleton_drag_set;
    const int chained = s_skeleton_drag.chained;
    if (chained)
    {
        skeleton_editor_chain_dragged(args->x, args->y, set);
    }
    else
    {
        skeleton_editor_bones_moved(set, &(SkeletonEditorMove){.drag = &s_skeleton_drag.drag,
                                                               .values = &values,
                                                               .changed = changed,
                                                               .grip = args->grip,
                                                               .keep = args->keep});
    }
    const int animate = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int adjusted = animate && !chained && skeleton_editor_adjusted(set, drag);
    // the turns of a chain reach the pointer with each bone under the one before it, and take no Compensation
    int (*const change)(const char *, const SkeletonEditorBones *, unsigned int) =
        chained ? skeleton_editor_bones_written : skeleton_editor_bones_changed;
    const int taken = adjusted || change(args->key, set, drag);
    s_skeleton_drag.written = s_skeleton_drag.written || taken;
    // the bones on show follow each move of animate mode, also where no key takes it
    return animate || taken;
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
    skeleton_editor_bone_color_released();
    skeleton_editor_split_released();
    s_skeleton_drag.held = 0;
    s_skeleton_drag.chained = 0;
    s_skeleton_drag.written = 0;
    skeleton_editor_values_released();
    skeleton_editor_compensate_released();
    skeleton_editor_bone_released();
    skeleton_editor_position_released();
    skeleton_editor_picks_released();
    skeleton_editor_vertices_released();
    skeleton_editor_region_released();
    skeleton_editor_origin_released();
    skeleton_editor_handle_released();
    skeleton_editor_paths_new_released();
    skeleton_editor_mesh_released();
    g_skeleton_editor.plot_hold = 0;
    g_skeleton_editor.sheet_hold = 0;
    skeleton_editor_preview_released();
    skeleton_editor_keys_released(args->now_ms);
    skeleton_editor_curve_released();
    skeleton_editor_favor_released();
}
