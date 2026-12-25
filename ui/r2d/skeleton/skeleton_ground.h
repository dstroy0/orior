// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_ground.h: the colors of the background of the viewport, as Spine names them. Preferences sets them, and the
// viewport draws with them (skeleton_ground.c)
#ifndef R2D_SKELETON_GROUND_H
#define R2D_SKELETON_GROUND_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// The colors: that of the whole background, that of the checkers over it, and that of the gradient over both. Then
// their count
#define R2D_SKELETON_GROUND_BACKGROUND 0u
#define R2D_SKELETON_GROUND_CHECKERS 1u
#define R2D_SKELETON_GROUND_GRADIENT 2u
#define R2D_SKELETON_GROUNDS 3u

typedef struct
{
    unsigned int at;
    const char *text;
    unsigned long long length;
    unsigned int first;
} R2dSkeletonGroundCfg;

// The color `at` taken from the `length` hex digits at `text`, six or eight. Another text gives the color back to the
// theme. 1 where the text is a color
int r2d_skeleton_ground_put(const R2dSkeletonGroundCfg *args);
// the color 0xRRGGBBAA of `at`, or `first` where Preferences has none
unsigned int r2d_skeleton_ground_color(const R2dSkeletonGroundCfg *args);

typedef struct
{
    int (*put)(const R2dSkeletonGroundCfg *args);
    unsigned int (*color)(const R2dSkeletonGroundCfg *args);
} R2dSkeletonGroundNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGroundNs, put, color);
EMBED_TABLE_STORAGE R2dSkeletonGroundNs r2d_skeleton_ground EMBED_UNUSED = {
    .put = r2d_skeleton_ground_put,
    .color = r2d_skeleton_ground_color,
};

#endif
