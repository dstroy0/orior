// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_choose.h: the press that gives a constraint its target or a bone, as New and the pencils of Spine take it.
// The call reads what its caller gives and holds no state (skeleton_choose.c)
#ifndef R2D_SKELETON_CHOOSE_H
#define R2D_SKELETON_CHOOSE_H
#include "../../../includes/reddo/reddo2d/pose.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_run.h"

// What the next press on a bone or on a `slot` gives a constraint. It is the target of a new one, a target, its bones,
// or the second bone of an ik. The last one takes that second bone out, with no press
#define R2D_SKELETON_CHOOSE_NONE 0u
#define R2D_SKELETON_CHOOSE_NEW 1u
#define R2D_SKELETON_CHOOSE_TARGET 2u
#define R2D_SKELETON_CHOOSE_BONES 3u
#define R2D_SKELETON_CHOOSE_CHILD 4u
#define R2D_SKELETON_CHOOSE_CLEARED 5u

// the chains of the bones that a constraint takes, and their count
typedef struct
{
    char names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
    unsigned int count;
} R2dSkeletonChooseList;

// The read of one press. First come its run, the setup pose, its mode, and the list of the bones. The press can put a
// bone into the list or take one out. Then come the line of the statement that it is on, 0 for none, and its place,
// with `placed` 1 in the viewport.
//
// Then come the kind, the constraint, its bones and its target by their places in the
// tables. `single` is the place in the list of the one bone of a new physics constraint. Last are whether the press
// makes a bone, and whether the text takes the change
typedef struct
{
    R2dSkeletonRun run;
    const Reddo2dPose *pose;
    unsigned int mode;
    R2dSkeletonChooseList *list;
    unsigned int line;
    int placed;
    float x;
    float y;
    unsigned int kind;
    unsigned int constraint;
    unsigned int bones[REDDO2D_BONES];
    unsigned int count;
    unsigned int target;
    unsigned int single;
    int grows;
    int taken;
} R2dSkeletonChooseRead;

// The run of a R2dSkeletonChooseRead on `skeleton`: a new bone as the target, or the statement of the constraint. A new
// constraint has the kind and the list of the read, and another mode changes the constraint of the read
void r2d_skeleton_choose_made(const Reddo2dSkeleton *skeleton, void *context);

#endif
