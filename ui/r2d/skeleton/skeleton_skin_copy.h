// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_copy.h: Duplicate of Spine for a skin. Each call is a use of a skeleton (skeleton_run.h), with a
// R2dSkeletonSkinCopy as its context. The calls hold no state (skeleton_skin_copy.c)
#ifndef R2D_SKELETON_SKIN_COPY_H
#define R2D_SKELETON_SKIN_COPY_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

// A duplicate: its run, and the name of the skin that it copies. Then come the options of REDDO2D_DUPLICATE_*, and the
// name of the new skin
typedef struct
{
    R2dSkeletonRun run;
    const char *skin;
    unsigned int options;
    char name[REDDO2D_CHAIN_BYTES];
} R2dSkeletonSkinCopy;

// the options that the skin has a use for into the options, 0 where no skin has the name
void r2d_skeleton_skin_copy_offered(const Reddo2dSkeleton *skeleton, void *context);
// the run of the new skin, with its name
void r2d_skeleton_skin_copy_made(const Reddo2dSkeleton *skeleton, void *context);

typedef struct
{
    void (*offered)(const Reddo2dSkeleton *skeleton, void *context);
    void (*made)(const Reddo2dSkeleton *skeleton, void *context);
} R2dSkeletonSkinCopyNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSkinCopyNs, offered, made);
EMBED_TABLE_STORAGE R2dSkeletonSkinCopyNs r2d_skeleton_skin_copy EMBED_UNUSED = {
    .offered = r2d_skeleton_skin_copy_offered,
    .made = r2d_skeleton_skin_copy_made,
};

#endif
