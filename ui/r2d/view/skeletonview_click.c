// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_click.c: a click in empty room of the Dopesheet or of the Graph, as in Spine. The press there begins a
// box or a drag, and a release with no move makes it a click. A click puts the frame under it on show where Jump to
// frame is on. In the Graph with Drag to edit on, it ends the selection
#include "skeletonview_internal.h"

// the most pixels that the pointer moves in a click, from the press
#define CLICK_STILL 3

// the press that can be a click: 1 while it is one, what it does, and its place in the window
typedef struct
{
    int held;
    unsigned int does;
    int x;
    int y;
} SkeletonviewClick;

static SkeletonviewClick s_click;

void skeletonview_click_held(const SkeletonviewCtx *args, unsigned int does)
{
    s_click = (SkeletonviewClick){.held = 1, .does = does, .x = args->work->x, .y = args->work->y};
}

int skeletonview_click_still(const SkeletonviewCtx *args)
{
    const int still = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = CLICK_STILL);
    // a move in the view is a few thousand pixels, far inside a float
    const float across = arith_abs_f32((float)(args->work->x - s_click.x));
    const float down = arith_abs_f32((float)(args->work->y - s_click.y));
    s_click.held = s_click.held && (arith_max_f32(across, down) <= (float)still);
    return s_click.held;
}

void skeletonview_click_released(const SkeletonviewCtx *args)
{
    const SkeletonviewClick click = s_click;
    s_click.held = 0;
    if (!click.held || (click.does == 0u))
    {
        return;
    }
    if ((click.does & SKELETONVIEW_CLICK_DROPS) != 0u)
    {
        // a box with no size takes no key, and the release that follows ends it
        EMBED_CALL(r2d_skeleton_graph.boxed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    if ((click.does & (SKELETONVIEW_CLICK_SHEET | SKELETONVIEW_CLICK_PLOT)) == 0u)
    {
        return;
    }
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &shown, .laid_out = &laid);
    const int plot = (click.does & SKELETONVIEW_CLICK_PLOT) != 0u;
    // a frame of the plot stands in the middle of its column
    const float column = plot ? (EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = &shown, .laid = &laid,
                                            .x = click.x, .y = click.y)
                                     .frame +
                                 0.5f)
                              : EMBED_CALL(skeletonview_sheet_column, SkeletonviewCtx, .laid = &laid, .x = click.x);
    (void)EMBED_CALL(r2d_skeleton_timeline.held, R2dSkeletonEditorCfg,
                     .at = plot ? R2D_SKELETON_TIMELINE_PLOT : R2D_SKELETON_TIMELINE_SHEET, .place = column,
                     .on = (args->work->mods & MOD_SHIFT) != 0u);
}
