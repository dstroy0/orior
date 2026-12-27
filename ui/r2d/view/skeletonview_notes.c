// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_notes.c: the annotations of the tree, as Spine has them, at the left of the visibility dots. A bone that
// a constraint moves has a link, and the target of a constraint has a crosshair. A row has an icon for each such
// constraint, and a press on an icon selects its constraint
#include "skeletonview_internal.h"

// the place of the annotation `at` of the row `rect`, the first one next to the visibility dot
static Rect notes_place(const SkeletonviewCtx *args)
{
    const Rect dot = EMBED_CALL(skeletonview_row_clip, SkeletonviewCtx, .rect = args->rect);
    // a row has a few annotations, and their count fits an int
    const int steps = (int)args->at + 1;
    return (Rect){dot.x - (steps * (dot.width + (dot.width / 3))), dot.y, dot.width, dot.height};
}

void skeletonview_notes_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonTreeRow *const row = &args->shown->tree[args->at];
    for (unsigned int at = 0u; (EMBED_CALL(window_icons.ready, IconsCfg)) && (at < row->note_count); at += 1u)
    {
        const Rect place = EMBED_CALL(notes_place, SkeletonviewCtx, .rect = args->rect, .at = at);
        const int target = (row->notes[at] & R2D_SKELETON_NOTE_TARGET) != 0u;
        // the side of a row button is far inside an int and stays positive at any scale
        const RasterMask *const icon =
            EMBED_CALL(window_icons.icon, IconsCfg, .name = target ? "bone_ik" : "link",
                       .size = (unsigned int)place.width, .stroke = ICON_STROKE * (float)place.width / ICON_UNITS);
        if (icon != EMBED_NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                       .x = place.x, .y = place.y, .color = work->palette->text_2, .clip = work->rect);
        }
    }
}

int skeletonview_notes_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonTreeRow *const row = &args->shown->tree[args->at];
    for (unsigned int at = 0u; at < row->note_count; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(notes_place, SkeletonviewCtx, .rect = args->rect, .at = at), .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_NOTES + (args->at * R2D_SKELETON_NOTES) + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_notes_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if ((args->work->index < R2D_SKELETONVIEW_NOTES) ||
        (args->work->index >= (R2D_SKELETONVIEW_NOTES + (R2D_SKELETON_EDITOR_TREE_ROWS * R2D_SKELETON_NOTES))))
    {
        return WORK_PASSED;
    }
    const unsigned int place = args->work->index - R2D_SKELETONVIEW_NOTES;
    const unsigned int row = EMBED_CALL(r2d_skeleton_constraint.noted, R2dSkeletonEditorCfg,
                                        .at = place / R2D_SKELETON_NOTES, .to = place % R2D_SKELETON_NOTES);
    if (row >= shown->rows)
    {
        return WORK_TAKEN;
    }
    // the pick of a row can change the rows on show, and thus the line comes first
    const unsigned int line = shown->tree[row].line;
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = line);
    if (args->lit == 0ULL)
    {
        R2dSkeletonEditorShown after;
        SkeletonviewLaid laid;
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &after, .laid_out = &laid);
        EMBED_CALL(skeletonview_row_followed, SkeletonviewCtx, .work = args->work, .shown = &after, .laid = &laid);
    }
    return WORK_CURSOR;
}
