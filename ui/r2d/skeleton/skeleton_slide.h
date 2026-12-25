// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slide.h: Smooth scrolling. A list takes its new first row at once, and its rows then slide to their places
// for a moment. The caller has the record of each list (skeleton_slide.c)
#ifndef R2D_SKELETON_SLIDE_H
#define R2D_SKELETON_SLIDE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

typedef struct R2dSkeletonSlideCfg R2dSkeletonSlideCfg;

// A slide: the pixels that it still has to go, down for a positive count. Then come the time of its last step, and 1
// while it moves
typedef struct
{
    double way;
    unsigned long long stepped_ms;
    int moving;
} R2dSkeletonSlide;

// Where the rows of a list stand in a slide. First comes the count of rows from the first row to the row at the top.
// Then come the pixels of that row above the top
typedef struct
{
    int steps;
    int up;
} R2dSkeletonSlidePlace;

// the list scrolled by `rows` rows of `row` pixels at the time `now_ms`. What a slide before still had to go comes with
// them
void r2d_skeleton_slide_moved(const R2dSkeletonSlideCfg *args);
// where the rows of `row` pixels stand now
R2dSkeletonSlidePlace r2d_skeleton_slide_place(const R2dSkeletonSlideCfg *args);
// the slide stepped to the time `now_ms` by the ease of scroll_ease.h. 1 where it needs a new frame, or 0
int r2d_skeleton_slide_stepped(const R2dSkeletonSlideCfg *args);

struct R2dSkeletonSlideCfg
{
    R2dSkeletonSlide *slide;
    const R2dSkeletonSlide *slide_read;
    long long rows;
    int row;
    unsigned long long now_ms;
};

typedef struct
{
    void (*moved)(const R2dSkeletonSlideCfg *args);
    R2dSkeletonSlidePlace (*place)(const R2dSkeletonSlideCfg *args);
    int (*stepped)(const R2dSkeletonSlideCfg *args);
} R2dSkeletonSlideNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlideNs, moved, place, stepped);
EMBED_TABLE_STORAGE R2dSkeletonSlideNs r2d_skeleton_slide EMBED_UNUSED = {
    .moved = r2d_skeleton_slide_moved,
    .place = r2d_skeleton_slide_place,
    .stepped = r2d_skeleton_slide_stepped,
};

#endif
