// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slide.c: the way that the rows of a list still have to go after a scroll (skeleton_slide.h)
#include "skeleton_slide.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/window/scroll_ease.h"

void r2d_skeleton_slide_moved(const R2dSkeletonSlideCfg *args)
{
    if (args->rows == 0LL)
    {
        return;
    }
    // a list has a few thousand rows of a few pixels, which a double holds whole
    args->slide->way += (double)args->rows * (double)args->row;
    args->slide->stepped_ms = args->slide->moving ? args->slide->stepped_ms : args->now_ms;
    args->slide->moving = 1;
}

R2dSkeletonSlidePlace r2d_skeleton_slide_place(const R2dSkeletonSlideCfg *args)
{
    const double row = (double)((args->row > 0) ? args->row : 1);
    const double top = -args->slide_read->way;
    const double whole = arith_floor(top / row);
    // the rows are fewer than those of the list, and the pixels are fewer than those of one row
    return (R2dSkeletonSlidePlace){.steps = (int)whole, .up = (int)(top - (whole * row))};
}

int r2d_skeleton_slide_stepped(const R2dSkeletonSlideCfg *args)
{
    R2dSkeletonSlide *const slide = args->slide;
    if (!slide->moving)
    {
        return 0;
    }
    const unsigned long long since_ms = (args->now_ms > slide->stepped_ms) ? (args->now_ms - slide->stepped_ms) : 0ULL;
    slide->stepped_ms = args->now_ms;
    slide->moving = EMBED_CALL(window_scroll_ease.toward, ScrollEaseCfg, .position = &slide->way, .to = 0.0,
                               .share = EMBED_CALL(window_scroll_ease.share, ScrollEaseCfg, .since_ms = since_ms));
    return 1;
}
