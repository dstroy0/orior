// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_slides.c: the slide of each list of the skeleton view (skeletonview_slides.h). A press takes the row at
// its place after the slide
#include "skeletonview_slides.h"

#include "skeletonview_internal.h"

static R2dSkeletonSlide s_slides[SKELETONVIEW_SLIDES];

void skeletonview_slides_moved(const SkeletonviewSlidesCfg *args)
{
    if (EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SMOOTH_SCROLL))
    {
        EMBED_CALL(r2d_skeleton_slide.moved, R2dSkeletonSlideCfg, .slide = &s_slides[args->at], .rows = args->rows,
                   .now_ms = clock_milliseconds());
    }
}

R2dSkeletonSlidePlace skeletonview_slides_place(const SkeletonviewSlidesCfg *args)
{
    return EMBED_CALL(r2d_skeleton_slide.place, R2dSkeletonSlideCfg, .slide_read = &s_slides[args->at],
                      .row = args->row, .now_ms = clock_milliseconds());
}

int r2d_skeletonview_slides_move(void)
{
    int moving = 0;
    for (unsigned int at = 0u; at < SKELETONVIEW_SLIDES; at += 1u)
    {
        moving |= (s_slides[at].begun_ms != 0ULL);
    }
    return moving;
}

int r2d_skeletonview_slides_stepped(unsigned long long now_ms)
{
    int stepped = 0;
    for (unsigned int at = 0u; at < SKELETONVIEW_SLIDES; at += 1u)
    {
        stepped |=
            EMBED_CALL(r2d_skeleton_slide.stepped, R2dSkeletonSlideCfg, .slide = &s_slides[at], .now_ms = now_ms);
    }
    return stepped;
}
