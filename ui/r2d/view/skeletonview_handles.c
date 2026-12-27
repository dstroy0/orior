// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_handles.c: the X and Y handles of Translate, Scale and Shear drawn in the viewport. X has the color red,
// and Y has green, as in Spine. A handle of Translate ends in an arrow, one of Scale in a square, and one of Shear in a
// bar across it. A press takes a handle at its end, and thus the rest of its line leaves the press to the bones
#include "skeletonview_internal.h"

// the pixels of a handle from the origin to its end, and those of the mark at its end, at the scale 100
#define HANDLES_LENGTH 56
#define HANDLES_MARK 6

// the end of the handle `at` from 1, in the units of the frame, into `x` and `y`
static void handles_end(const SkeletonviewCtx *args, unsigned int at, float *x, float *y)
{
    const float *const shown = args->shown->handles;
    const float units = (args->laid->units > 0.0f) ? args->laid->units : 1.0f;
    // the length of a handle is a few dozen pixels
    const float length =
        (float)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = HANDLES_LENGTH) / units;
    *x = shown[0] + (shown[2u * at] * length);
    *y = shown[1] + (shown[(2u * at) + 1u] * length);
}

unsigned int skeletonview_handle_found(const SkeletonviewCtx *args)
{
    if ((args->shown->handles == EMBED_NULL) ||
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return 0u;
    }
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    float nearest = place.grip * place.grip;
    unsigned int found = 0u;
    for (unsigned int at = 1u; at <= 2u; at += 1u)
    {
        float x = 0.0f;
        float y = 0.0f;
        handles_end(args, at, &x, &y);
        const float far = ((x - place.x) * (x - place.x)) + ((y - place.y) * (y - place.y));
        found = (far <= nearest) ? at : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

// A line of three pixels from the place `from` to the place `to` of the frame, in the color `color`. It stands clear on
// an image, and on the thinner line of a bone
static void handles_line(const SkeletonviewCtx *args, const float *from, const float *to, Color color)
{
    // the line itself, and then the line one pixel to each of the four sides, which leaves no gap in a slanted line
    static const float s_sides[5][2] = {{0.0f, 0.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}};
    const float units = (args->laid->units > 0.0f) ? args->laid->units : 1.0f;
    for (unsigned int side = 0u; side < 5u; side += 1u)
    {
        const float across = s_sides[side][0] / units;
        const float down = s_sides[side][1] / units;
        skeletonview_frame_line(args, from[0] + across, from[1] + down, to[0] + across, to[1] + down, color);
    }
}

void skeletonview_handles_draw(const SkeletonviewCtx *args)
{
    const float *const shown = args->shown->handles;
    const Palette *const palette = args->work->palette;
    if (shown == EMBED_NULL)
    {
        return;
    }
    const float units = (args->laid->units > 0.0f) ? args->laid->units : 1.0f;
    const int mark = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = HANDLES_MARK);
    // the size of a mark is a few pixels
    const float size = (float)mark / units;
    for (unsigned int at = 1u; at <= 2u; at += 1u)
    {
        const Color own = (at == 1u) ? palette->dot_failed : palette->dot_up;
        const Color color = (args->shown->handle_lit == at) ? palette->text : own;
        const float way_x = shown[2u * at];
        const float way_y = shown[(2u * at) + 1u];
        float end[2];
        handles_end(args, at, &end[0], &end[1]);
        handles_line(args, shown, end, color);
        if (args->shown->tool == REDDO2D_TOOL_SCALE)
        {
            skeletonview_frame_mark(args, end, 0u, (mark / 2) + 1, color);
            continue;
        }
        // the two ends of the mark stand to each side of the line. Those of an arrow stand behind its point
        const float back = (args->shown->tool == REDDO2D_TOOL_TRANSLATE) ? size : 0.0f;
        const float foot[2] = {end[0] - (way_x * back), end[1] - (way_y * back)};
        const float left[2] = {foot[0] - (way_y * size), foot[1] + (way_x * size)};
        const float right[2] = {foot[0] + (way_y * size), foot[1] - (way_x * size)};
        handles_line(args, end, left, color);
        handles_line(args, end, right, color);
    }
}
