// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link.h: Add to Skin and Remove of Spine, as the statements that a press writes for a bone or a
// constraint of a skin. The calls hold no state (skeleton_skin_link.c)
#ifndef R2D_SKELETON_SKIN_LINK_H
#define R2D_SKELETON_SKIN_LINK_H

#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_run.h"

// the statements that one press writes at most: each skin, then the bone or the constraint
#define R2D_SKELETON_SKIN_LINK_LINES (REDDO2D_SKINS + 1u)

// The read of a press: the kind of the record, REDDO2D_TREE_BONE or REDDO2D_TREE_CONSTRAINT, and its place. Then
// come the active skin, REDDO2D_NONE for none, and whether the press adds. The skins that a removal takes it out of
// have a bit for each place. Last is the run of the new statements
typedef struct
{
    unsigned int kind;
    unsigned int place;
    unsigned int skin;
    int adds;
    unsigned long long removes;
    R2dSkeletonRun run;
} R2dSkeletonSkinLink;

// The new statements of the press of a R2dSkeletonSkinLink on `skeleton`: each skin, then the record where its key
// `skin` changes. An add writes the active skin, and a removal each skin of `removes` that names the record. The run
// gives the old statements, and each new one is a piece of it. The cursor takes the last of them
void r2d_skeleton_skin_link_made(const Reddo2dSkeleton *skeleton, void *context);

#endif
