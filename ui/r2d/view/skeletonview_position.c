// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_position.c: the position handle of the selected path in the viewport, as in Spine. The handle is a disc
// in the color of the first bone of its constraint. Dashed lines show where an open path goes on past its ends. With
// Ctrl a press passes the handle, and takes a knot or a handle of the path under it
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/window/input_event.h"
#include "../../../includes/window/work.h"

// the radius of the handle and the length of a dash, in pixels at the scale 100, and the most dashes of one line
#define POSITION_RADIUS 5
#define POSITION_DASH 4
#define POSITION_DASHES 512.0f

// The line from the place `from` to the place `to` in dashes of the color `color`
static void position_dashed(const SkeletonviewCtx *args, const float *from, const float *to, Color color)
{
    const float across = to[0] - from[0];
    const float down = to[1] - from[1];
    const float pixels = arith_hypot_f32(across, down) * args->laid->units;
    // a dash is a few pixels, which a float holds whole
    const float dash =
        (float)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = POSITION_DASH);
    const float count = arith_clamp_f32(arith_round_f32(pixels / (2.0f * dash)), 1.0f, POSITION_DASHES);
    for (float at = 0.0f; at < count; at += 1.0f)
    {
        const float first = at / count;
        const float last = (at + 0.5f) / count;
        skeletonview_frame_line(args, from[0] + (across * first), from[1] + (down * first), from[0] + (across * last),
                                from[1] + (down * last), color);
    }
}

// a disc of `radius` pixels about the pixel `x`, `y`, a fill for each of its rows
static void position_disc(const SkeletonviewCtx *args, int x, int y, int radius, Color color)
{
    for (int row = -radius; row <= radius; row += 1)
    {
        // the square of a radius of a few pixels, which a float holds whole
        const int half = (int)arith_round_f32(arith_root_f32((float)((radius * radius) - (row * row))));
        const Rect line = {x - half, y + row, (2 * half) + 1, 1};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->work->raster,
                   .rect =
                       EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->laid->viewport),
                   .color = color);
    }
}

void skeletonview_position_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const Palette *const palette = args->work->palette;
    const int radius = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = POSITION_RADIUS);
    for (unsigned int at = 0u; at < shown->position_count; at += 1u)
    {
        const R2dSkeletonPosition *const handle = &shown->positions[at];
        const Color color = (handle->bone < shown->bone_look_count)
                                ? (0xff000000u | (shown->bone_looks[handle->bone].color >> 8u))
                                : palette->link;
        if (handle->open)
        {
            position_dashed(args, &handle->places[4], &handle->places[2], color);
            position_dashed(args, &handle->places[6], &handle->places[8], color);
        }
        const int x = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = handle->places[0],
                                 .start = laid->box.x);
        const int y = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = handle->places[1],
                                 .start = laid->box.y);
        position_disc(args, x, y, radius + 1, palette->well);
        position_disc(args, x, y, radius, color);
    }
}

unsigned int skeletonview_position_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    // New and Delete of Edit Path and the Create tool take the place of the press for their own work
    const int tooled = (shown->tool == R2D_SKELETON_TOOL_CREATE) ||
                       ((shown->path_editing != 0u) && (shown->path_tool != R2D_SKELETON_PATH_CREATE));
    if (tooled || ((work->mods & MOD_CONTROL) != 0u) || (shown->position_count == 0u))
    {
        return WORK_PASSED;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
    return EMBED_CALL(r2d_skeleton_position.pressed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y,
                      .grip = place.grip)
               ? WORK_TAKEN
               : WORK_PASSED;
}
