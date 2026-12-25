// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_separate.h: which bones and slots of the active animation hold the parts of their keys apart, as Separate of
// Spine has it. The calls hold no state (skeleton_separate.c)
#ifndef R2D_SKELETON_SEPARATE_H
#define R2D_SKELETON_SEPARATE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonSeparateCfg R2dSkeletonSeparateCfg;

// A bit for each tool of each bone whose keys hold X and Y apart. Then 1 for each `slot` whose keys hold the color
// and the alpha apart. Last is the animation that they belong to
typedef struct
{
    unsigned int tools[REDDO2D_BONES];
    unsigned int faded[REDDO2D_SLOTS];
    char animation[REDDO2D_CHAIN_BYTES];
} R2dSkeletonSeparate;

// The state `before_read` after a read of the animation `animation` of `skeleton_read`, into `after_out`. The keys of
// the text decide each bone and each `slot` that has some. The others stay, but for a new animation, where they go
void r2d_skeleton_separate_followed(const R2dSkeletonSeparateCfg *args);
// The state `before_read` into `after_out`, with a new check of the tool `tool` for each bone in the bits `picks_read`.
// The keys of the tool are apart with `separate` at 1, and together with 0
void r2d_skeleton_separate_turned(const R2dSkeletonSeparateCfg *args);

struct R2dSkeletonSeparateCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    const R2dSkeletonSeparate *before_read;
    const unsigned long long *picks_read;
    unsigned int tool;
    unsigned int separate;
    R2dSkeletonSeparate *after_out;
};

typedef struct
{
    void (*followed)(const R2dSkeletonSeparateCfg *args);
    void (*turned)(const R2dSkeletonSeparateCfg *args);
} R2dSkeletonSeparateNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSeparateNs, followed, turned);
EMBED_TABLE_STORAGE R2dSkeletonSeparateNs r2d_skeleton_separate EMBED_UNUSED = {
    .followed = r2d_skeleton_separate_followed,
    .turned = r2d_skeleton_separate_turned,
};

#endif
