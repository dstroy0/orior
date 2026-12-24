// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_picture.c: the image preview of the tree, as in Spine. The editor takes the row under the pointer. After
// a rest it shows the image of a `slot`, a region or a mesh (skeleton_editor.c). The image stands in a
// panel beside the tree, at the height of its row
#include "skeletonview_internal.h"

void skeletonview_picture_pointed(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    const int inside =
        (args->at == 0u) && (laid.row > 0) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.tree, .x = work->x, .y = work->y);
    // the place is inside the tree, and the row under it is not negative
    const unsigned int place = inside ? (laid.first + (unsigned int)((work->y - laid.tree.y) / laid.row)) : shown.seen;
    EMBED_CALL(r2d_skeleton_picture.pointed, R2dSkeletonEditorCfg,
               .at = (place < shown.seen) ? shown.tree_seen[place] : REDDO2D_NONE, .on = inside,
               .now_ms = clock_milliseconds());
}

void skeletonview_picture_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSheetFrame *const picture = &args->shown->picture;
    if ((picture->width == 0u) || (picture->height == 0u))
    {
        return;
    }
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    // the sides of the image are a few hundred pixels at most
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)picture->width);
    const int height = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)picture->height);
    const unsigned int place =
        EMBED_CALL(skeletonview_row_place, SkeletonviewCtx, .shown = args->shown, .at = args->shown->picture_row);
    // the row is under the pointer, and thus on show
    const int middle = laid->tree.y + ((int)(place - laid->first) * laid->row) + (laid->row / 2);
    const Rect whole = work->rect;
    const int right = laid->tree.x + laid->tree.width + pad;
    const int fits = (right + width + (2 * pad)) <= (whole.x + whole.width);
    const int x = fits ? right : (laid->tree.x - width - (3 * pad));
    const int low = whole.y + whole.height - height - (2 * pad);
    const int over = middle - (height / 2) - pad;
    const int y = (over < whole.y) ? whole.y : ((over > low) ? low : over);
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work,
               .rect = (Rect){x, y, width + (2 * pad), height + (2 * pad)});
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = work->raster,
               .place = (Rect){x + pad, y + pad, width, height}, .clip = whole,
               .source = (WindowImage){picture->page, picture->x, picture->y, picture->width, picture->height},
               .row = r2d_skeleton_editor_row);
}
