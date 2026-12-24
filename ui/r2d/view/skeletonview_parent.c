// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_parent.c: the new parent of a bone, as Spine takes it with the pointer. A drag of a bone in the tree
// onto another bone puts it under that bone at the release. The row of the new parent has a frame until then.
//
// While Set Parent is on for a bone, a press on a bone in the viewport takes it as the new parent. A press on no bone
// does nothing (skeleton_editor.c)
#include "skeletonview_internal.h"

// how far the pointer goes from the press before a drag begins
#define PARENT_GRIP 4

// The drag. It holds whether a press on a bone is down, the place of the press, and whether the drag began. Last is the
// row of the bone under the pointer, REDDO2D_NONE for none
typedef struct
{
    int held;
    int x;
    int y;
    int moved;
    unsigned int over;
} SkeletonviewParent;

static SkeletonviewParent s_parent = {.over = REDDO2D_NONE};

void skeletonview_parent_pressed(const SkeletonviewCtx *args)
{
    s_parent = (SkeletonviewParent){.held = 1, .x = args->work->x, .y = args->work->y, .over = REDDO2D_NONE};
    skeletonview_tree_drag_begun();
}

void skeletonview_parent_dropped(void)
{
    s_parent = (SkeletonviewParent){.over = REDDO2D_NONE};
    skeletonview_tree_drag_ended();
}

// the row of the bone under the pointer, or REDDO2D_NONE
static unsigned int parent_row_found(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->tree, .x = args->work->x,
                    .y = args->work->y))
    {
        return REDDO2D_NONE;
    }
    // the pointer is inside the tree, and thus its row is not below 0
    const unsigned int place = laid->first + (unsigned int)((args->work->y - laid->tree.y) / laid->row);
    const unsigned int row = (place < shown->seen) ? shown->tree_seen[place] : shown->rows;
    return ((row < shown->rows) && (shown->tree[row].kind == REDDO2D_TREE_BONE)) ? row : REDDO2D_NONE;
}

int skeletonview_parent_moved(const SkeletonviewCtx *args)
{
    if (!s_parent.held)
    {
        return 0;
    }
    const int grip = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = PARENT_GRIP);
    const int across = args->work->x - s_parent.x;
    const int down = args->work->y - s_parent.y;
    const int far = ((across * across) + (down * down)) > (grip * grip);
    s_parent.moved = s_parent.moved || (far && skeletonview_tree_drag_ready());
    EMBED_CALL(skeletonview_tree_drag_followed, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .at = (s_parent.moved != 0) ? 1u : 0u, .start = far);
    s_parent.over = s_parent.moved ? parent_row_found(args) : REDDO2D_NONE;
    return 1;
}

int skeletonview_parent_released(const SkeletonviewCtx *args)
{
    const SkeletonviewParent drag = s_parent;
    skeletonview_parent_dropped();
    if (drag.over != REDDO2D_NONE)
    {
        (void)EMBED_CALL(r2d_skeleton_parent.bone_put, R2dSkeletonEditorCfg, .key = args->shown->key, .at = drag.over);
    }
    return drag.held;
}

unsigned int skeletonview_parent_viewport_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (shown->parenting != R2D_SKELETON_PARENTING_BONE)
    {
        return WORK_PASSED;
    }
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    const unsigned long long line =
        EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .grip = place.grip);
    unsigned int row = 0u;
    while ((row < shown->rows) &&
           ((shown->tree[row].kind != REDDO2D_TREE_BONE) || ((unsigned long long)shown->tree[row].line != line)))
    {
        row += 1u;
    }
    return (EMBED_CALL(r2d_skeleton_parent.bone_put, R2dSkeletonEditorCfg, .key = shown->key, .at = row) != 0u)
               ? WORK_EDITED
               : WORK_TAKEN;
}

void skeletonview_parent_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int place = laid->first;
    while ((s_parent.over != REDDO2D_NONE) && (place < shown->seen) && (shown->tree_seen[place] != s_parent.over))
    {
        place += 1u;
    }
    if ((s_parent.over == REDDO2D_NONE) || (place >= shown->seen))
    {
        return;
    }
    const Rect row = EMBED_CALL(skeletonview_row_rect, SkeletonviewCtx, .laid = laid, .at = place);
    const Rect sides[4] = {{row.x, row.y, row.width, 1},
                           {row.x, row.y + row.height - 1, row.width, 1},
                           {row.x, row.y, 1, row.height},
                           {row.x + row.width - 1, row.y, 1, row.height}};
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = sides[side], .other = laid->tree),
                   .color = work->palette->signal);
    }
}
