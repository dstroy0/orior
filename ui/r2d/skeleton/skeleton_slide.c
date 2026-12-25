// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slide.c: the way that the rows of a list still have to go after a scroll (skeleton_slide.h)
#include "skeleton_slide.h"

#include "../../../includes/arith/arith.h"

// the milliseconds that halve the way of a slide
#define SLIDE_HALF 30.0f
// the rows of a slide at most, as a longer scroll starts nearer to its end
#define SLIDE_ROWS 12.0f

// the rows that the slide still has to go at the time `now_ms`
static float slide_left(const R2dSkeletonSlide *slide, unsigned long long now_ms)
{
    const unsigned long long passed = (now_ms > slide->begun_ms) ? (now_ms - slide->begun_ms) : 0ULL;
    if ((slide->begun_ms == 0ULL) || (passed >= R2D_SKELETON_SLIDE_MS))
    {
        return 0.0f;
    }
    // the time is shorter than R2D_SKELETON_SLIDE_MS, and a float holds it whole
    return slide->rows * arith_pow_f32(2.0f, -(float)passed / SLIDE_HALF);
}

void r2d_skeleton_slide_moved(const R2dSkeletonSlideCfg *args)
{
    if (args->rows == 0LL)
    {
        return;
    }
    // a list has a few thousand rows, which a float holds whole
    const float rows = slide_left(args->slide, args->now_ms) + (float)args->rows;
    *args->slide = (R2dSkeletonSlide){.rows = arith_clamp_f32(rows, -SLIDE_ROWS, SLIDE_ROWS), .begun_ms = args->now_ms};
}

R2dSkeletonSlidePlace r2d_skeleton_slide_place(const R2dSkeletonSlideCfg *args)
{
    const float top = -slide_left(args->slide_read, args->now_ms);
    const float whole = arith_floor_f32(top);
    // the rows are SLIDE_ROWS at most, and the pixels are fewer than those of one row
    return (R2dSkeletonSlidePlace){.steps = (int)whole, .up = (int)((top - whole) * (float)args->row)};
}

int r2d_skeleton_slide_stepped(const R2dSkeletonSlideCfg *args)
{
    if (args->slide->begun_ms == 0ULL)
    {
        return 0;
    }
    if (args->now_ms >= (args->slide->begun_ms + R2D_SKELETON_SLIDE_MS))
    {
        *args->slide = (R2dSkeletonSlide){.begun_ms = 0ULL};
    }
    return 1;
}
