// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_copy.h: Duplicate of Spine for a skin, and the copies of a drop on another skin. The first two calls
// are uses of a skeleton (skeleton_run.h), with a R2dSkeletonSkinCopy as their context. The calls hold no state
// (skeleton_skin_copy.c)
#ifndef R2D_SKELETON_SKIN_COPY_H
#define R2D_SKELETON_SKIN_COPY_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

// A duplicate: its run, and the name of the skin that it copies. Then come the options of REDDO2D_DUPLICATE_*, and the
// name of the new skin.
//
// A drop has the name of the skin that takes the copies in `into`, EMBED_NULL for a duplicate. A drop of a placeholder
// has the place of its `slot`, REDDO2D_NONE for a whole skin, and its name in `attachment`
typedef struct
{
    R2dSkeletonRun run;
    const char *skin;
    unsigned int options;
    char name[REDDO2D_CHAIN_BYTES];
    const char *into;
    unsigned int slot;
    const char *attachment;
} R2dSkeletonSkinCopy;

// the options that the skin has a use for into the options, 0 where no skin has the name
void r2d_skeleton_skin_copy_offered(const Reddo2dSkeleton *skeleton, void *context);
// the run of the new skin, with its name, or the run of the copies of a drop
void r2d_skeleton_skin_copy_made(const Reddo2dSkeleton *skeleton, void *context);
// the place of the skin with the name `name` in `skeleton`, REDDO2D_NONE where no skin has it
unsigned int r2d_skeleton_skin_copy_place(const Reddo2dSkeleton *skeleton, const char *name);
// 1 where `copy` works on the attachment `at` of its skin. A drop of a placeholder works on that of the placeholder
// alone
int r2d_skeleton_skin_copy_takes(const Reddo2dSkeleton *skeleton, const R2dSkeletonSkinCopy *copy, unsigned int at);

typedef struct
{
    void (*offered)(const Reddo2dSkeleton *skeleton, void *context);
    void (*made)(const Reddo2dSkeleton *skeleton, void *context);
    unsigned int (*place)(const Reddo2dSkeleton *skeleton, const char *name);
    int (*takes)(const Reddo2dSkeleton *skeleton, const R2dSkeletonSkinCopy *copy, unsigned int at);
} R2dSkeletonSkinCopyNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSkinCopyNs, offered, made, place, takes);
EMBED_TABLE_STORAGE R2dSkeletonSkinCopyNs r2d_skeleton_skin_copy EMBED_UNUSED = {
    .offered = r2d_skeleton_skin_copy_offered,
    .made = r2d_skeleton_skin_copy_made,
    .place = r2d_skeleton_skin_copy_place,
    .takes = r2d_skeleton_skin_copy_takes,
};

#endif
