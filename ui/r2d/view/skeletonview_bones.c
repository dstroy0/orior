// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_bones.c: the press in the viewport of the skeleton view, and the box of the bones. A press on a bone
// selects it, puts the cursor of the text on its statement, and begins a drag of it. With Ctrl, the press puts the
// bone into the selection or out of it, and begins no drag. A press with Ctrl on an image or on a vertex of an outline
// does the same with its attachment.
//
// A vertex of the selected path, `boundingbox` or clip takes a press before a bone. A vertex of another outline takes
// a press that finds no bone. Either selects the vertex and puts the cursor on the statement of its attachment.
//
// A press on the image of a region or a mesh then selects it. A drag of the tool begins on it at once, as in Spine.
// Another press in empty space begins a drag of the tool on the selected attachment or bone. With no selection, or with
// Ctrl, it begins a box. The middle button always begins one.
// A press on the end of a handle of Translate, Scale or Shear begins a drag along that axis (skeletonview_handles.c).
//
// With Create, each press makes a bone under the selected bone (skeleton_editor.c). With no bone selected, a press
// selects one. With Rotate, Translate or Scale, a press on the tip of a selected bone takes its length first.
//
// The press picks the row of the bone in the tree too, and so Add to Skin shows while a skin is active. While the mode
// of Add to Skin is on, a press on a bone puts it in the active skin alone.
// With the Pose tool, a press in empty space ends the selection and begins a box, as Spine does. A box follows the
// pointer, and at the release each bone whose origin lies in it becomes selected. With Ctrl, the box adds to the
// selection
#include "../r2d_text.h"
#include "skeletonview_internal.h"
#include "skeletonview_slides.h"

#include "../../../includes/window/input_event.h"

// The row of the record at the line `line`, or the count of the rows. The bones stand before the skins, and so the
// first row of the line is the record itself
static unsigned int bones_row_found(const R2dSkeletonEditorShown *shown, unsigned long long line)
{
    unsigned int found = shown->rows;
    for (unsigned int at = 0u; (found == shown->rows) && (at < shown->rows); at += 1u)
    {
        const unsigned int kind = shown->tree[at].kind;
        const int own = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_ATTACHMENT);
        found = (own && (shown->tree[at].line == line)) ? at : found;
    }
    return found;
}

// a record with no row ends the pick
void skeletonview_line_picked(const SkeletonviewCtx *args)
{
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = bones_row_found(args->shown, args->line));
}

// the line from 1 that holds the cursor of the text, or 0
static unsigned long long bones_cursor_line(const R2dSkeletonEditorShown *shown)
{
    Position cursor = {0ULL, 0ULL};
    const int placed = EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = shown->key, .cursor = &cursor);
    return placed ? (cursor.line + 1ULL) : 0ULL;
}

// the line from 1 of the bone whose statement holds the cursor of the text, or 0
static unsigned long long bones_lit_line(const R2dSkeletonEditorShown *shown)
{
    const unsigned long long cursor = bones_cursor_line(shown);
    unsigned long long lit = 0ULL;
    for (unsigned int at = 0u; at < shown->head->bones; at += 1u)
    {
        const unsigned long long line = shown->head->bone_lines[at];
        lit = (line == cursor) ? line : lit;
    }
    return lit;
}

// The line `line` of a bone or an attachment put into the selection or out of it with `adds` at 1, or selected. The
// cursor of the text then goes to a statement of the selection. The answer is its line, 0 for an empty selection
static unsigned long long bones_line_picked(const R2dSkeletonEditorShown *shown, unsigned long long line, int adds)
{
    const unsigned long long kept =
        adds ? EMBED_CALL(r2d_skeleton_tree.added, R2dSkeletonEditorCfg, .at = bones_row_found(shown, line))
             : EMBED_CALL(r2d_skeleton_bones.picked, R2dSkeletonEditorCfg, .line = line);
    if (kept != 0ULL)
    {
        if (!adds)
        {
            EMBED_CALL(skeletonview_line_picked, SkeletonviewCtx, .shown = shown, .line = kept);
        }
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = kept);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = kept);
    }
    return kept;
}

unsigned int skeletonview_viewport_boxed(const SkeletonviewCtx *args)
{
    if ((args->work->index != R2D_SKELETONVIEW_VIEWPORT) ||
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return WORK_PASSED;
    }
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y,
               .adds = (args->work->mods & MOD_CONTROL) != 0u);
    return WORK_TAKEN;
}

// The press on the attachment whose statement is at the line `line`. With several things selected, a drag of the whole
// selection begins
static unsigned int bones_item_pressed(const SkeletonviewCtx *args, SkeletonviewPlace place, unsigned long long line,
                                       int adds)
{
    // the `slot` takes the press where the filters of the tree take the attachment out
    const unsigned int slot =
        EMBED_CALL(skeletonview_tree_filter_slot, SkeletonviewCtx, .shown = args->shown, .line = line);
    if (slot != REDDO2D_NONE)
    {
        const unsigned int answer = EMBED_CALL(skeletonview_row_press, SkeletonviewCtx, .work = args->work,
                                               .shown = args->shown, .laid = args->laid, .at = slot);
        // a drag in the viewport moves no row
        skeletonview_drawn_dropped();
        return answer;
    }
    if (adds)
    {
        // the press turns the attachment, and a drag of it is a box
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = 1,
                   .grip = place.grip);
    }
    if (bones_line_picked(args->shown, line, adds) == 0ULL)
    {
        return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = args->work);
    }
    if (!adds)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.grabbed, R2dSkeletonEditorCfg, .key = args->shown->key,
                         .line = line - 1ULL, .x = place.x, .y = place.y, .grip = place.grip);
    }
    return WORK_CURSOR;
}

// A drag of the tool begun at `place` on the selection: on the selected attachment, or on the bone of the cursor. 1, or
// 0 where nothing is the selection
static int bones_tooled(const R2dSkeletonEditorShown *shown, SkeletonviewPlace place)
{
    const unsigned long long lit = bones_lit_line(shown);
    const unsigned long long cursor = bones_cursor_line(shown);
    if (shown->shape_slot != REDDO2D_NONE)
    {
        // the whole selection takes the drag, or else the one attachment
        if ((cursor == 0ULL) || !EMBED_CALL(r2d_skeleton_editor.grabbed, R2dSkeletonEditorCfg, .key = shown->key,
                                            .line = cursor - 1ULL, .x = place.x, .y = place.y, .grip = place.grip))
        {
            (void)EMBED_CALL(r2d_skeleton_vertices.tooled, R2dSkeletonEditorCfg, .key = shown->key, .x = place.x,
                             .y = place.y, .grip = place.grip);
        }
        return 1;
    }
    if (lit != 0ULL)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.grabbed, R2dSkeletonEditorCfg, .key = shown->key, .line = lit - 1ULL,
                         .x = place.x, .y = place.y, .grip = place.grip);
    }
    return lit != 0ULL;
}

unsigned int skeletonview_viewport_twice(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (((work->mods & MOD_CONTROL) != 0u) &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        const SkeletonviewPlace place =
            EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
        if (EMBED_CALL(r2d_skeleton_vertices.alike, R2dSkeletonEditorCfg, .x = place.x, .y = place.y,
                       .grip = place.grip))
        {
            return WORK_TAKEN;
        }
    }
    return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = work);
}

// The press of Bind or of Weld at `place`: on a bone, or on an attachment by its vertices or its image
static unsigned int bones_weights_press(const SkeletonviewCtx *args, SkeletonviewPlace place)
{
    const char *const key = args->shown->key;
    unsigned long long line = 0ULL;
    if (args->shown->weights.mode == R2D_SKELETON_WEIGHTS_BONES)
    {
        line = EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = place.x, .y = place.y,
                          .grip = place.bone_grip);
    }
    else
    {
        // with `adds`, the two find the attachment and change no selection
        line = EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = key, .x = place.x, .y = place.y,
                          .grip = place.grip, .adds = 1, .at = 1u);
        line = (line != 0ULL) ? line
                              : EMBED_CALL(r2d_skeleton_vertices.imaged, R2dSkeletonEditorCfg, .key = key, .x = place.x,
                                           .y = place.y, .grip = place.grip, .adds = 1);
    }
    return EMBED_CALL(skeletonview_weights_line_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .line = line);
}

unsigned int skeletonview_viewport_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return WORK_TAKEN;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
    // the mode of Add to Skin takes each press, and a press on no bone does nothing
    if (shown->skin_adding != 0u)
    {
        const unsigned long long added = EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = place.x,
                                                    .y = place.y, .grip = place.bone_grip);
        if (added == 0ULL)
        {
            return WORK_TAKEN;
        }
        EMBED_CALL(skeletonview_line_picked, SkeletonviewCtx, .shown = shown, .line = added);
        return EMBED_CALL(r2d_skeleton_editor.skin_linked, R2dSkeletonEditorCfg, .key = shown->key) ? WORK_EDITED
                                                                                                    : WORK_TAKEN;
    }
    if (shown->weights.mode != R2D_SKELETON_WEIGHTS_IDLE)
    {
        return bones_weights_press(args, place);
    }
    if (shown->tool == R2D_SKELETON_TOOL_WEIGHTS)
    {
        return skeletonview_weights_tool_press(args);
    }
    const int adds = (work->mods & MOD_CONTROL) != 0u;
    if (!adds && (shown->tool == R2D_SKELETON_TOOL_CREATE))
    {
        const unsigned int keep = (((work->mods & MOD_ALT) != 0u) ? R2D_SKELETON_CREATE_AGAIN : 0u) |
                                  (((work->mods & MOD_SHIFT) != 0u) ? R2D_SKELETON_CREATE_KEEPS : 0u);
        if (EMBED_CALL(r2d_skeleton_bone.created, R2dSkeletonEditorCfg, .key = shown->key, .x = place.x, .y = place.y,
                       .grip = place.grip, .keep = keep) != 0ULL)
        {
            // the tree has no row of the new bone until its next read
            EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = shown->rows);
            return WORK_EDITED;
        }
    }
    // the crosshair of Rotate and Scale stands over the vertices
    if (!adds &&
        EMBED_CALL(r2d_skeleton_origin.pressed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .grip = place.grip))
    {
        return WORK_TAKEN;
    }
    if (!adds &&
        EMBED_CALL(r2d_skeleton_bone.tipped, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .grip = place.grip))
    {
        return WORK_TAKEN;
    }
    // a handle of the tool stands over the bones and the vertices
    const unsigned int handle =
        adds ? 0u
             : EMBED_CALL(skeletonview_handle_found, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid);
    if ((handle != 0u) && EMBED_CALL(r2d_skeleton_handle.pressed, R2dSkeletonEditorCfg, .at = handle))
    {
        (void)bones_tooled(shown, place);
        return WORK_TAKEN;
    }
    const int flips = adds && ((work->mods & MOD_ALT) != 0u);
    const unsigned long long own =
        EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = shown->key, .x = place.x, .y = place.y,
                   .grip = place.grip, .adds = adds, .flips = flips, .at = 0u);
    if (own != 0ULL)
    {
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = own);
        return WORK_CURSOR;
    }
    // a press with Ctrl puts things of each kind into the selection
    const int bones = adds || ((shown->takes & R2D_SKELETON_TAKES_BONES) != 0u);
    const int attachments = adds || ((shown->takes & R2D_SKELETON_TAKES_ATTACHMENTS) != 0u);
    const unsigned long long line = bones ? EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = place.x,
                                                       .y = place.y, .grip = place.bone_grip)
                                          : 0ULL;
    if (line == 0ULL)
    {
        const unsigned long long shape =
            attachments ? EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = shown->key,
                                     .x = place.x, .y = place.y, .grip = place.grip, .adds = adds, .at = 1u)
                        : 0ULL;
        if (shape != 0ULL)
        {
            return bones_item_pressed(args, place, shape, adds);
        }
        if (shown->tool < R2D_SKELETON_TOOL_POSE)
        {
            const unsigned long long image =
                attachments ? EMBED_CALL(r2d_skeleton_vertices.imaged, R2dSkeletonEditorCfg, .key = shown->key,
                                         .x = place.x, .y = place.y, .grip = place.grip, .adds = adds)
                            : 0ULL;
            if (image != 0ULL)
            {
                return bones_item_pressed(args, place, image, adds);
            }
            if (adds || !bones_tooled(shown, place))
            {
                // the box takes the vertices of a selected mesh, and else the bones
                EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = adds,
                           .flips = flips);
            }
            return WORK_TAKEN;
        }
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = adds);
        return adds ? WORK_TAKEN : EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = work);
    }
    if (adds)
    {
        // the press turns the bone, and a drag of it is a box
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = 1,
                   .grip = place.grip);
    }
    if (bones_line_picked(shown, line, adds) == 0ULL)
    {
        return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = work);
    }
    // Create moves no bone
    if (!adds && (shown->tool != R2D_SKELETON_TOOL_CREATE))
    {
        (void)EMBED_CALL(r2d_skeleton_editor.grabbed, R2dSkeletonEditorCfg, .key = shown->key, .line = line - 1ULL,
                         .x = place.x, .y = place.y, .grip = place.grip);
    }
    return WORK_CURSOR;
}

void skeletonview_row_revealed(const SkeletonviewCtx *args)
{
    Position cursor = {0ULL, 0ULL};
    if (!EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = args->key, .cursor = &cursor))
    {
        return;
    }
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    const unsigned int place = EMBED_CALL(r2d_skeleton_fold.revealed, R2dSkeletonEditorCfg, .line = cursor.line + 1ULL);
    const int row = (args->laid->row > 0) ? args->laid->row : 1;
    // the height of the tree is not negative
    const unsigned int held = (unsigned int)(args->laid->tree.height / row);
    const int outside = (place < args->laid->first) || (place >= (args->laid->first + held));
    if ((place != REDDO2D_NONE) && outside)
    {
        args->work->work->scroll = place;
    }
}

unsigned int skeletonview_bone_dragged(const SkeletonviewCtx *args)
{
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    // Alt of Spine moves a handle alone, and Shift keeps its angle
    const unsigned int keep = (((args->work->mods & MOD_ALT) != 0u) ? REDDO2D_EDIT_ALONE : 0u) |
                              (((args->work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u);
    return EMBED_CALL(r2d_skeleton_editor.dragged, R2dSkeletonEditorCfg, .key = args->shown->key, .x = place.x,
                      .y = place.y, .grip = place.grip, .keep = keep)
               ? WORK_EDITED
               : WORK_TAKEN;
}

void skeletonview_tree_scrolled(const SkeletonviewCtx *args)
{
    // the rows on show are the tree's height over the height of a row, not negative
    const unsigned int seen = (unsigned int)(args->laid->tree.height / ((args->laid->row > 0) ? args->laid->row : 1));
    const unsigned int most = (args->shown->seen > seen) ? (args->shown->seen - seen) : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long asked = (long long)args->laid->first + (long long)args->work->rows;
    const long long scroll = (asked < 0LL) ? 0LL : ((asked > (long long)most) ? (long long)most : asked);
    // the scroll lies between 0 and `most`, inside an unsigned int
    args->work->work->scroll = (unsigned int)scroll;
    EMBED_CALL(skeletonview_slides.moved, SkeletonviewSlidesCfg, .at = SKELETONVIEW_SLIDE_TREE,
               .rows = scroll - (long long)args->laid->first, .row = args->laid->row);
}

int skeletonview_bones_swept(const SkeletonviewCtx *args)
{
    // the box does not show before its grip, and it takes each move from the press
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    return EMBED_CALL(r2d_skeleton_bones.swept, R2dSkeletonEditorCfg, .x = place.x, .y = place.y);
}

void skeletonview_bones_box_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const float *const box = args->shown->bone_box;
    if (!args->shown->bone_boxing || EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box))
    {
        return;
    }
    const int from_x =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = box[0], .start = laid->box.x);
    const int from_y =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = box[1], .start = laid->box.y);
    const int to_x =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = box[2], .start = laid->box.x);
    const int to_y =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = box[3], .start = laid->box.y);
    const int left = (from_x < to_x) ? from_x : to_x;
    const int top = (from_y < to_y) ? from_y : to_y;
    const int width = ((from_x < to_x) ? to_x : from_x) - left + 1;
    const int height = ((from_y < to_y) ? to_y : from_y) - top + 1;
    const Rect sides[4] = {{left, top, width, 1},
                           {left, top + height - 1, width, 1},
                           {left, top, 1, height},
                           {left + width - 1, top, 1, height}};
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                   .rect =
                       EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = sides[side], .other = laid->viewport),
                   .color = work->palette->link);
    }
}
