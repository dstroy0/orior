// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_bone_shape.c: the shape of a bone in the viewport, as Spine draws it. It is a point at the origin, wide
// a short way along, and a point at the tip. Its size is in the pixels of the window, and thus a zoom changes its
// length alone. A bone that a constraint moves is hollow: it has the lines of the shape and no fill
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the corners of the shape: the origin, one side, the tip, and the other side
#define SHAPE_CORNERS 4u
// The most pixels from the middle line to a side, and from the origin to the sides. A short bone has each as a share
// of its length
#define SHAPE_SIDE 5
#define SHAPE_AHEAD 12
#define SHAPE_SIDE_SHARE 0.12f
#define SHAPE_AHEAD_SHARE 0.2f

// a corner in the pixels of the window
typedef struct
{
    int x;
    int y;
} ShapeCorner;

// the pixels `most` of the design at the scale of the window and at Bone scale, or the share `share` of `length` where
// that is less
static float shape_reach(const SkeletonviewCtx *args, int most, float share, float length)
{
    // a few pixels at the scale of the window fit a float
    const float whole =
        (float)EMBED_CALL(skeletonview_bone_scaled, SkeletonviewCtx, .work = args->work, .pixels = most);
    const float part = share * length;
    return (part < whole) ? part : whole;
}

// the part of the row `y` inside the shape, filled. The shape has no hollow side, and thus a row has one part
static void shape_row_fill(const SkeletonviewCtx *args, const ShapeCorner *corners, int y)
{
    float left = 0.0f;
    float right = -1.0f;
    int any = 0;
    for (unsigned int at = 0u; at < SHAPE_CORNERS; at += 1u)
    {
        const ShapeCorner from = corners[at];
        const ShapeCorner to = corners[(at + 1u) % SHAPE_CORNERS];
        const int low = (from.y < to.y) ? from.y : to.y;
        const int high = (from.y < to.y) ? to.y : from.y;
        // a level side lies in a row that the two sides beside it reach
        if ((y < low) || (y > high) || (low == high))
        {
            continue;
        }
        // places in a window are far inside the whole numbers of a float
        const float share = (float)(y - from.y) / (float)(to.y - from.y);
        const float x = (float)from.x + (share * (float)(to.x - from.x));
        left = (!any || (x < left)) ? x : left;
        right = (!any || (x > right)) ? x : right;
        any = 1;
    }
    if (any)
    {
        // the two places are in the window or a few thousand pixels past it
        const int first = (int)left;
        const Rect row = {first, y, (int)right - first + 1, 1};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->work->raster,
                   .rect =
                       EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = row, .other = args->laid->viewport),
                   .color = args->color);
    }
}

void skeletonview_bone_shape_draw(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const Reddo2dBakeBone *const bone = &args->shown->bones[args->at];
    const ShapeCorner origin = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x0, .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y0, .start = laid->box.y)};
    const ShapeCorner tip = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x1, .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y1, .start = laid->box.y)};
    // places in a window are far inside the whole numbers of a float
    const float across = (float)(tip.x - origin.x);
    const float down = (float)(tip.y - origin.y);
    const float length = arith_hypot_f32(across, down);
    // a bone with no length has its mark alone
    if (length < 1.0f)
    {
        return;
    }
    const float side = shape_reach(args, SHAPE_SIDE, SHAPE_SIDE_SHARE, length) / length;
    const float ahead = shape_reach(args, SHAPE_AHEAD, SHAPE_AHEAD_SHARE, length) / length;
    const float middle_x = (float)origin.x + (ahead * across);
    const float middle_y = (float)origin.y + (ahead * down);
    // a side is a few pixels from the bone, and its place fits an int
    const ShapeCorner corners[SHAPE_CORNERS] = {
        origin,
        {(int)arith_round_f32(middle_x - (side * down)), (int)arith_round_f32(middle_y + (side * across))},
        tip,
        {(int)arith_round_f32(middle_x + (side * down)), (int)arith_round_f32(middle_y - (side * across))}};
    // `lit` is 1 for a hollow shape
    if (args->lit == 0ULL)
    {
        const int foot = laid->viewport.y + laid->viewport.height;
        int top = corners[0].y;
        int bottom = corners[0].y;
        for (unsigned int at = 1u; at < SHAPE_CORNERS; at += 1u)
        {
            top = (corners[at].y < top) ? corners[at].y : top;
            bottom = (corners[at].y > bottom) ? corners[at].y : bottom;
        }
        top = (top < laid->viewport.y) ? laid->viewport.y : top;
        bottom = (bottom >= foot) ? (foot - 1) : bottom;
        for (int y = top; y <= bottom; y += 1)
        {
            shape_row_fill(args, corners, y);
        }
    }
    for (unsigned int at = 0u; at < SHAPE_CORNERS; at += 1u)
    {
        const ShapeCorner from = corners[at];
        const ShapeCorner to = corners[(at + 1u) % SHAPE_CORNERS];
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->work->raster, .x0 = from.x, .y0 = from.y,
                   .x1 = to.x, .y1 = to.y, .color = args->color, .clip = laid->viewport);
    }
}
