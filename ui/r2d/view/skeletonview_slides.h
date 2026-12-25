// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_slides.h: the slides of the lists of the skeleton view, with Smooth scrolling (skeletonview_slides.c)
#ifndef R2D_SKELETONVIEW_SLIDES_H
#define R2D_SKELETONVIEW_SLIDES_H
#include "../skeleton/skeleton_slide.h"

typedef struct SkeletonviewSlidesCfg SkeletonviewSlidesCfg;

// the lists that slide: the tree, the rows of the Dopesheet and the names of the Graph, then their count
#define SKELETONVIEW_SLIDE_TREE 0u
#define SKELETONVIEW_SLIDE_SHEET 1u
#define SKELETONVIEW_SLIDE_GRAPH 2u
#define SKELETONVIEW_SLIDES 3u

// the list `at` scrolled by `rows` rows of `row` pixels. With Smooth scrolling off, it does not slide
void skeletonview_slides_moved(const SkeletonviewSlidesCfg *args);
// where the rows of `row` pixels of the list `at` stand now
R2dSkeletonSlidePlace skeletonview_slides_place(const SkeletonviewSlidesCfg *args);

struct SkeletonviewSlidesCfg
{
    unsigned int at;
    long long rows;
    int row;
};

typedef struct
{
    void (*moved)(const SkeletonviewSlidesCfg *args);
    R2dSkeletonSlidePlace (*place)(const SkeletonviewSlidesCfg *args);
} SkeletonviewSlidesNs;
EMBED_TABLE_LAYOUT(SkeletonviewSlidesNs, moved, place);
EMBED_TABLE_STORAGE SkeletonviewSlidesNs skeletonview_slides EMBED_UNUSED = {
    .moved = skeletonview_slides_moved,
    .place = skeletonview_slides_place,
};

#endif
