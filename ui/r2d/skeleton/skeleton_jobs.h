// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_jobs.h: the transitions of the state machine of skeleton_editor.c, as jobs of its job ring. A module asks
// for a transition with job_ring_run of the ring. The transition runs whole before that call returns, and a job in a
// job runs at once (skeleton_editor.c)
#ifndef R2D_SKELETON_JOBS_H
#define R2D_SKELETON_JOBS_H
#include "../../../includes/base/job_ring/job_ring.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

// the skeleton that the active skin follows
typedef struct
{
    const Reddo2dSkeleton *skeleton;
} SkeletonSkinsJob;

// The ring, and the jobs with no context. `tree_read` reads the rows of the tree again, and `tree_followed` reads them
// only where the text changed. `frame_read` reads the frame on show, and `sheet_read` the rows of the
// Dopesheet. `foot_read` reads the rows of the view at the foot, the Dopesheet or the Graph.
//
// `selection_sorted` puts the selected keys in order. `changes_cleared` takes away the changes that no key holds, and
// `changes_followed` makes their pose again. Last are the pick of a row and that of an
// animation, and the context of each is a R2dSkeletonEditorCfg. `skins_followed` finds the active skin in the
// skeleton of a SkeletonSkinsJob
typedef struct
{
    JobRing *ring;
    void (*tree_read)(void *context);
    void (*tree_followed)(void *context);
    void (*frame_read)(void *context);
    void (*sheet_read)(void *context);
    void (*foot_read)(void *context);
    void (*selection_sorted)(void *context);
    void (*changes_cleared)(void *context);
    void (*changes_followed)(void *context);
    void (*tree_picked)(void *context);
    void (*animated)(void *context);
    void (*skins_followed)(void *context);
} SkeletonJobs;

#endif
