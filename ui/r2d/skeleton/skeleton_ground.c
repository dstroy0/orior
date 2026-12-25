// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_ground.c: the colors of the background of the viewport (skeleton_ground.h)
#include "skeleton_ground.h"

#include "skeleton_color.h"

// each color as 0xRRGGBBAA, and 1 in `given` for a color from Preferences
typedef struct
{
    unsigned int color[R2D_SKELETON_GROUNDS];
    unsigned int given[R2D_SKELETON_GROUNDS];
} SkeletonGrounds;

static SkeletonGrounds s_grounds;

int r2d_skeleton_ground_put(const R2dSkeletonGroundCfg *args)
{
    if (args->at >= R2D_SKELETON_GROUNDS)
    {
        return 0;
    }
    unsigned int color = 0u;
    const unsigned int digits = EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = args->text,
                                           .length = args->length, .pick = {.alpha = 0xffu}, .color_out = &color);
    s_grounds.color[args->at] = color;
    s_grounds.given[args->at] = (digits != 0u) ? 1u : 0u;
    return digits != 0u;
}

unsigned int r2d_skeleton_ground_color(const R2dSkeletonGroundCfg *args)
{
    const int given = (args->at < R2D_SKELETON_GROUNDS) && (s_grounds.given[args->at] != 0u);
    return given ? s_grounds.color[args->at] : args->first;
}
