// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_boxes.c: the kept boxes of the Dopesheet, as Spine draws them. A kept box covers the columns from its
// first frame to its last frame, over its rows. Its left and right
// edges are bars that a press finds within the reach of a press
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the half width of a bar of an edge in pixels
#define BOXES_EDGE 1

// the place across the room of the keys of the frame `place`, where a frame stands in the middle of its column
static int boxes_x(const SkeletonviewLaid *laid, float place)
{
    // a frame's place is a few thousand pixels from the ruler at most, far inside an int
    return laid->ruler.x + (int)arith_floor_f32((place + 0.5f - laid->from) * laid->step);
}

// the place down the rows of the Dopesheet of the row `place`
static int boxes_y(const SkeletonviewLaid *laid, const R2dSkeletonEditorShown *shown, float place)
{
    // a row's place is a few thousand pixels from the top of the rows at most, far inside an int
    return laid->names.y + (int)arith_floor_f32((place - (float)shown->sheet_first) * (float)laid->foot_row);
}

// the rectangle of the kept box `at`
static Rect boxes_rect(const SkeletonviewCtx *args)
{
    const float *const box = &args->shown->sheet_boxes[args->at * 4u];
    const int left = boxes_x(args->laid, box[0] - 0.5f);
    const int right = boxes_x(args->laid, box[2] + 0.5f);
    const int top = boxes_y(args->laid, args->shown, box[1]);
    const int bottom = boxes_y(args->laid, args->shown, box[3]);
    return (Rect){left, top, right - left, bottom - top};
}

int skeletonview_boxes_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int reach = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GRIP);
    // a later box stands over an earlier one, and so the search goes from the last box
    for (unsigned int at = args->shown->sheet_box_count; at > 0u; at -= 1u)
    {
        const Rect rect = boxes_rect(&(SkeletonviewCtx){.shown = args->shown, .laid = args->laid, .at = at - 1u});
        const int down = (work->y >= rect.y) && (work->y < rect.y + rect.height);
        for (unsigned int side = 0u; down && (side < 2u); side += 1u)
        {
            // the side 1 is the right edge, and the side 0 the left edge
            const int edge = rect.x + ((int)side * rect.width);
            const int apart = (work->x > edge) ? (work->x - edge) : (edge - work->x);
            if (apart <= reach)
            {
                *work->index_out = R2D_SKELETONVIEW_BOX_EDGES + ((at - 1u) * 2u) + side;
                return 1;
            }
        }
    }
    return 0;
}

void skeletonview_boxes_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    for (unsigned int at = 0u; at < args->shown->sheet_box_count; at += 1u)
    {
        const Rect rect = boxes_rect(&(SkeletonviewCtx){.shown = args->shown, .laid = laid, .at = at});
        const Rect sides[4] = {{rect.x, rect.y, rect.width, 1},
                               {rect.x, rect.y + rect.height - 1, rect.width, 1},
                               {rect.x - BOXES_EDGE, rect.y, (2 * BOXES_EDGE) + 1, rect.height},
                               {rect.x + rect.width - BOXES_EDGE, rect.y, (2 * BOXES_EDGE) + 1, rect.height}};
        for (unsigned int side = 0u; side < 4u; side += 1u)
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                       .rect =
                           EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = sides[side], .other = laid->keys),
                       .color = work->palette->link);
        }
    }
}
