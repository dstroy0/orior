// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_deform.h: the numbers of the attachments with a deform that no key holds, one attachment after the other in
// one table. Each call reads the table that its caller gives and holds no state (skeleton_deform.c)
#ifndef R2D_SKELETON_DEFORM_H
#define R2D_SKELETON_DEFORM_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/pose.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

// the words of a set of attachments, one bit for each
#define R2D_SKELETON_DEFORM_WORDS ((REDDO2D_ATTACHMENTS + 63u) / 64u)

typedef struct R2dSkeletonDeformCfg R2dSkeletonDeformCfg;

// The attachment that a key of the attachment `at` of `skeleton` names. It is the parent of a linked mesh that takes
// the timelines of its parent, else the attachment itself
unsigned int r2d_skeleton_deform_keyer(const R2dSkeletonDeformCfg *args);
// The count of the numbers of the attachment `at`. A linked mesh has those of its parent
unsigned int r2d_skeleton_deform_numbers(const R2dSkeletonDeformCfg *args);
// The place in the table of the first number of the attachment `at`. The count of the attachments as `at` gives the
// count of all the numbers. A key in the text does not move it
unsigned int r2d_skeleton_deform_first(const R2dSkeletonDeformCfg *args);
// The numbers of the table `numbers` of `room` numbers given to `pose`. Each `slot` whose attachment is in the set
// `bits_read` takes its own. With `alone` at 1, each other `slot` takes the numbers of its text. An attachment whose
// bones changed in the text since takes none
void r2d_skeleton_deform_given(const R2dSkeletonDeformCfg *args);

struct R2dSkeletonDeformCfg
{
    const Reddo2dSkeleton *skeleton;
    unsigned int at;
    Reddo2dPose *pose;
    const unsigned long long *bits_read;
    const float *numbers;
    unsigned int room;
    int alone;
};

typedef struct
{
    unsigned int (*keyer)(const R2dSkeletonDeformCfg *args);
    unsigned int (*numbers)(const R2dSkeletonDeformCfg *args);
    unsigned int (*first)(const R2dSkeletonDeformCfg *args);
    void (*given)(const R2dSkeletonDeformCfg *args);
} R2dSkeletonDeformNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDeformNs, keyer, numbers, first, given);
EMBED_TABLE_STORAGE R2dSkeletonDeformNs r2d_skeleton_deform EMBED_UNUSED = {
    .keyer = r2d_skeleton_deform_keyer,
    .numbers = r2d_skeleton_deform_numbers,
    .first = r2d_skeleton_deform_first,
    .given = r2d_skeleton_deform_given,
};

#endif
