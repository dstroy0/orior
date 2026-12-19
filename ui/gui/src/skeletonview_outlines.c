// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_outlines.c: the outlines of the frame on show, drawn over it as the editor of Spine draws them. Each
// takes the color of its attachment. A `boundingbox` and a clip draw each edge of their polygon, and the last vertex
// joins the first.
//
// A path draws each of its cubic curves. A knot has three vertices: the handle before it, the knot, and the handle
// after it. A curve goes from a knot through its handle after, and the handle before the next knot, to that knot. A
// closed path adds the curve from the last knot to the first
#include "skeletonview_internal.h"

// the straight lines of each curve of a path, enough for a smooth curve at the zoom of the viewport
#define OUTLINES_STEPS 16u

// a color 0xRRGGBBAA of an attachment as a color of the raster, alpha first
static Color outlines_color(unsigned int color)
{
    return (Color)((color >> 8u) | (color << 24u));
}

// the line from the place x0, y0 to the place x1, y1 of the frame, in the color `color`
static void outlines_line(const SkeletonviewCtx *args, float x0, float y0, float x1, float y1, Color color)
{
    const SkeletonviewLaid *const laid = args->laid;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->work->raster,
               .x0 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = x0, .start = laid->box.x),
               .y0 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = y0, .start = laid->box.y),
               .x1 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = x1, .start = laid->box.x),
               .y1 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = y1, .start = laid->box.y),
               .color = color, .clip = laid->viewport);
}

// The cubic curve through the four vertices `at` of `places`: a knot, its handle after, the handle before the next
// knot, and that knot. It draws in straight lines
static void outlines_curve(const SkeletonviewCtx *args, const float *places, const unsigned int *at, Color color)
{
    const float *const p0 = &places[2u * at[0]];
    const float *const p1 = &places[2u * at[1]];
    const float *const p2 = &places[2u * at[2]];
    const float *const p3 = &places[2u * at[3]];
    float last_x = p0[0];
    float last_y = p0[1];
    for (unsigned int step = 1u; step <= OUTLINES_STEPS; step += 1u)
    {
        // a step of the curve is a small whole number, and a float holds it whole
        const float share = (float)step / (float)OUTLINES_STEPS;
        const float rest = 1.0f - share;
        const float first = rest * rest * rest;
        const float second = 3.0f * rest * rest * share;
        const float third = 3.0f * rest * share * share;
        const float fourth = share * share * share;
        const float x = (first * p0[0]) + (second * p1[0]) + (third * p2[0]) + (fourth * p3[0]);
        const float y = (first * p0[1]) + (second * p1[1]) + (third * p2[1]) + (fourth * p3[1]);
        outlines_line(args, last_x, last_y, x, y, color);
        last_x = x;
        last_y = y;
    }
}

// the outline `outline`, with its vertices in `places`
static void outlines_one(const SkeletonviewCtx *args, const Reddo2dBakeOutline *outline, const float *places)
{
    const Color color = outlines_color(outline->color);
    const float *const own = places + (2u * outline->first);
    const unsigned int count = outline->count;
    if (outline->type != REDDO2D_ATTACHMENT_PATH)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
            outlines_line(args, own[2u * at], own[(2u * at) + 1u], own[2u * next], own[(2u * next) + 1u], color);
        }
        return;
    }
    const unsigned int knots = count / 3u;
    const unsigned int curves = (outline->closed != 0u) ? knots : ((knots != 0u) ? (knots - 1u) : 0u);
    for (unsigned int knot = 0u; knot < curves; knot += 1u)
    {
        const unsigned int next = ((knot + 1u) < knots) ? (knot + 1u) : 0u;
        const unsigned int at[4] = {(3u * knot) + 1u, (3u * knot) + 2u, 3u * next, (3u * next) + 1u};
        outlines_curve(args, own, at, color);
    }
}

void skeletonview_outlines_draw(const SkeletonviewCtx *args)
{
    const CliSkeletonEditorShown *const shown = args->shown;
    for (unsigned int at = 0u; at < shown->outline_count; at += 1u)
    {
        outlines_one(args, &shown->outlines[at], shown->outline_places);
    }
}
