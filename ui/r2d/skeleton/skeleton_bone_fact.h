// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bone_fact.h: what the text says of each bone, for the properties of a bone and for its draw. The read holds
// no state (skeleton_bone_fact.c)
#ifndef R2D_SKELETON_BONE_FACT_H
#define R2D_SKELETON_BONE_FACT_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonBoneFactCfg R2dSkeletonBoneFactCfg;

// The properties of a bone as the text gives them. `bound` is 1 for a bone of an IK constraint
typedef struct
{
    unsigned int inherit;
    int bound;
    int named;
    int selects;
    int rooted;
    float length;
} R2dSkeletonBoneFact;

// the color 0xRRGGBBAA of a bone, 1 where a constraint moves it, and its icon, empty for the shape of a bone
typedef struct
{
    unsigned int color;
    unsigned int constrained;
    char icon[REDDO2D_CHAIN_BYTES];
} R2dSkeletonBoneLook;

// the properties of each bone of `skeleton_read` into `facts_out`, and what its draw takes into `looks_out`
void r2d_skeleton_bone_fact_read(const R2dSkeletonBoneFactCfg *args);

struct R2dSkeletonBoneFactCfg
{
    const Reddo2dSkeleton *skeleton_read;
    R2dSkeletonBoneFact *facts_out;
    R2dSkeletonBoneLook *looks_out;
};

typedef struct
{
    void (*read)(const R2dSkeletonBoneFactCfg *args);
} R2dSkeletonBoneFactNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneFactNs, read);
EMBED_TABLE_STORAGE R2dSkeletonBoneFactNs r2d_skeleton_bone_fact EMBED_UNUSED = {
    .read = r2d_skeleton_bone_fact_read,
};

#endif
