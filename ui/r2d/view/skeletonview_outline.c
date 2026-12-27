// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_outline.c: the floating Outline pane of the skeleton view (skeletonview_panes.c), as the Outline view of
// Spine. It shows the pose of the viewport with no bones and no selection, through a camera of its own.
//
// The wheel zooms round the pointer, and a drag with the right button pans. The slider and the two buttons under the
// frame zoom too. A click on the frame puts that place at the middle of the viewport. An orange rectangle then shows
// for a moment what the viewport shows. With its check off, the pane shows no ghosts
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane and the height of its frame at the scale 1
#define OUTLINE_WIDTH 340
#define OUTLINE_FRAME_HEIGHT 240
// the bytes of the word and the value of the slider
#define OUTLINE_BYTES 32u

static const char s_outline_ghosting[] = "Ghosting";

// The frame of the pane as a viewport of its own, with the box of the skeleton through the camera of the pane
static void outline_port(const SkeletonviewCtx *args, SkeletonviewLaid *port)
{
    port->viewport = args->laid->panes[R2D_SKELETON_PANE_OUTLINE][R2D_SKELETONVIEW_OUTLINE_FRAME];
    EMBED_CALL(skeletonview_camera_boxed, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid_out = port,
               .at = R2D_SKELETON_CAMERA_OUTLINE);
}

void skeletonview_outline_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_OUTLINE];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = OUTLINE_WIDTH);
    const int framed = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = OUTLINE_FRAME_HEIGHT);
    const int high = bar - (2 * gap);
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_OUTLINE,
                                    .rect = {0, 0, width, framed + gap + high});
    const int row = content.y + framed + gap;
    const int word = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_outline_ghosting);
    const int buttons = content.x + content.width - ((2 * high) + gap);
    const int slider = content.x + word + gap;
    parts[R2D_SKELETONVIEW_OUTLINE_FRAME] = (Rect){content.x, content.y, content.width, framed};
    parts[R2D_SKELETONVIEW_OUTLINE_GHOSTING] = (Rect){content.x, row, word, high};
    parts[R2D_SKELETONVIEW_OUTLINE_SLIDER] = (Rect){slider, row, buttons - gap - slider, high};
    parts[R2D_SKELETONVIEW_OUTLINE_ACTUAL] = (Rect){buttons, row, high, high};
    parts[R2D_SKELETONVIEW_OUTLINE_FIT] = (Rect){buttons + high + gap, row, high, high};
}

// The place under the pointer put at the middle of the viewport, which keeps its zoom. The rectangle then shows
static void outline_centered(const SkeletonviewCtx *args, const SkeletonviewLaid *port)
{
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port->box) ||
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return;
    }
    // a place in the view is a few thousand pixels, far inside a float
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = args->laid->units,
               .x = (float)(args->work->x - port->box.x) / port->units,
               .y = (float)(args->work->y - port->box.y) / port->units);
    EMBED_CALL(r2d_skeleton_outline.shone, R2dSkeletonEditorCfg, .now_ms = clock_milliseconds());
}

unsigned int skeletonview_outline_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->at;
    if (part == R2D_SKELETONVIEW_OUTLINE_GHOSTING)
    {
        EMBED_CALL(r2d_skeleton_outline.ghosted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    SkeletonviewLaid port = {0};
    outline_port(args, &port);
    if ((part == R2D_SKELETONVIEW_OUTLINE_FRAME) &&
        !EMBED_CALL(skeletonview_camera_key_press, SkeletonviewCtx, .work = args->work, .laid = &port,
                    .at = R2D_SKELETON_CAMERA_OUTLINE))
    {
        outline_centered(args, &port);
    }
    else if (part == R2D_SKELETONVIEW_OUTLINE_FRAME)
    {
        return WORK_TAKEN;
    }
    else if (part == R2D_SKELETONVIEW_OUTLINE_SLIDER)
    {
        EMBED_CALL(skeletonview_camera_slid, SkeletonviewCtx, .work = args->work, .laid = &port,
                   .at = R2D_SKELETON_CAMERA_OUTLINE,
                   .rect = args->laid->panes[R2D_SKELETON_PANE_OUTLINE][R2D_SKELETONVIEW_OUTLINE_SLIDER]);
    }
    else
    {
        EMBED_CALL(skeletonview_camera_buttoned, SkeletonviewCtx, .laid = &port, .at = R2D_SKELETON_CAMERA_OUTLINE,
                   .start = part == R2D_SKELETONVIEW_OUTLINE_ACTUAL);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_outline_right_press(const SkeletonviewCtx *args)
{
    if (args->at == R2D_SKELETONVIEW_OUTLINE_FRAME)
    {
        SkeletonviewLaid port = {0};
        outline_port(args, &port);
        EMBED_CALL(skeletonview_camera_right_press, SkeletonviewCtx, .work = args->work, .laid = &port,
                   .at = R2D_SKELETON_CAMERA_OUTLINE);
    }
    return WORK_TAKEN;
}

int skeletonview_outline_wheel(const SkeletonviewCtx *args)
{
    SkeletonviewLaid port = {0};
    outline_port(args, &port);
    return EMBED_CALL(skeletonview_camera_wheel, SkeletonviewCtx, .work = args->work, .laid = &port,
                      .at = R2D_SKELETON_CAMERA_OUTLINE);
}

int skeletonview_outline_dragged(const SkeletonviewCtx *args)
{
    SkeletonviewLaid port = {0};
    outline_port(args, &port);
    return EMBED_CALL(skeletonview_camera_moved, SkeletonviewCtx, .work = args->work, .laid = &port,
                      .at = R2D_SKELETON_CAMERA_OUTLINE,
                      .rect = args->laid->panes[R2D_SKELETON_PANE_OUTLINE][R2D_SKELETONVIEW_OUTLINE_SLIDER]);
}

// the rectangle of what the viewport shows, in the units of the frame
static void outline_rectangle_draw(const SkeletonviewCtx *args, const SkeletonviewLaid *port)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a place in the view is a few thousand pixels, far inside a float
    const float left = (float)(laid->viewport.x - laid->box.x) / laid->units;
    const float top = (float)(laid->viewport.y - laid->box.y) / laid->units;
    const float right = left + ((float)laid->viewport.width / laid->units);
    const float foot = top + ((float)laid->viewport.height / laid->units);
    const float corners[4][2] = {{left, top}, {right, top}, {right, foot}, {left, foot}};
    const SkeletonviewCtx drawn = {.work = args->work, .laid = port};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const float *const from = corners[at];
        const float *const to = corners[(at + 1u) % 4u];
        skeletonview_frame_line(&drawn, from[0], from[1], to[0], to[1], args->work->palette->dot_stopping);
    }
}

void skeletonview_outline_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_OUTLINE];
    const R2dSkeletonOutlineShown *const outline = &args->shown->outline;
    SkeletonviewLaid port = {0};
    outline_port(args, &port);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = port.viewport, .color = work->palette->well);
    const int framed = !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port.box);
    if (framed)
    {
        EMBED_CALL(skeletonview_frame_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = &port,
                   .at = outline->ghosts ? 1u : 0u);
    }
    if (framed && outline->shines)
    {
        outline_rectangle_draw(args, &port);
    }
    // a flag is 1 or 0
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_OUTLINE_GHOSTING],
               .text = s_outline_ghosting, .lit = (unsigned long long)outline->ghosts);
    char text[OUTLINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "Zoom ");
    // a zoom is 64 at most, and its percentage is far inside an unsigned int
    mmgr_line_decimal(&line, framed ? (unsigned int)arith_round_f32(port.units * 100.0f) : 100u, 1u);
    mmgr_line_put(&line, "%");
    const SkeletonviewSlider slider = {.rect = parts[R2D_SKELETONVIEW_OUTLINE_SLIDER],
                                       .text = text,
                                       .length = line.at,
                                       .share = skeletonview_camera_share(framed ? port.units : 1.0f),
                                       .held = skeletonview_camera_slides(R2D_SKELETON_CAMERA_OUTLINE)};
    skeletonview_slider_draw(work, &slider);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_OUTLINE_ACTUAL],
               .text = "search", .lit = 0ULL);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_OUTLINE_FIT],
               .text = "maximize", .lit = 0ULL);
}
