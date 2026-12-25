// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment_change.h: Set Parent and Mesh of an attachment, each one as a run of the text of its skeleton.
// The calls hold no state (skeleton_attachment_change.c)
#ifndef R2D_SKELETON_ATTACHMENT_CHANGE_H
#define R2D_SKELETON_ATTACHMENT_CHANGE_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

typedef struct R2dSkeletonAttachmentChangeCfg R2dSkeletonAttachmentChangeCfg;

// Each call puts its change of the attachment at the line `line` from 1 into the run `run`, with a cell of the owner of
// the run. A run with no line is no change
//
// The attachment into the skin `skin`, for the placeholder of the attachment `target`. With `copies` at 1, a region
// takes the transform of the old one. With `target` at REDDO2D_NONE, it goes to a new placeholder of its own
void r2d_skeleton_attachment_change_parented(const R2dSkeletonAttachmentChangeCfg *args);
// The attachment into the `slot` `slot` in its own skin. It keeps its name, with a number where the skin has that name
// in the `slot`
void r2d_skeleton_attachment_change_slotted(const R2dSkeletonAttachmentChangeCfg *args);
// A new `slot` on the bone `bone` with the name of the attachment, less the folders of the name
void r2d_skeleton_attachment_change_slot_made(const R2dSkeletonAttachmentChangeCfg *args);
// A region turned into a mesh with a vertex in each corner, or a mesh back into its region, in the pose `pose_read`.
// The image of the attachment has the width and the height at `size_read`
void r2d_skeleton_attachment_change_meshed(const R2dSkeletonAttachmentChangeCfg *args);

struct R2dSkeletonAttachmentChangeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    R2dSkeletonRun *run;
    unsigned int line;
    unsigned int skin;
    unsigned int target;
    unsigned int slot;
    unsigned int bone;
    int copies;
    const Reddo2dPose *pose_read;
    const float *size_read;
};

typedef struct
{
    void (*parented)(const R2dSkeletonAttachmentChangeCfg *args);
    void (*slotted)(const R2dSkeletonAttachmentChangeCfg *args);
    void (*slot_made)(const R2dSkeletonAttachmentChangeCfg *args);
    void (*meshed)(const R2dSkeletonAttachmentChangeCfg *args);
} R2dSkeletonAttachmentChangeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonAttachmentChangeNs, parented, slotted, slot_made, meshed);
EMBED_TABLE_STORAGE R2dSkeletonAttachmentChangeNs r2d_skeleton_attachment_change EMBED_UNUSED = {
    .parented = r2d_skeleton_attachment_change_parented,
    .slotted = r2d_skeleton_attachment_change_slotted,
    .slot_made = r2d_skeleton_attachment_change_slot_made,
    .meshed = r2d_skeleton_attachment_change_meshed,
};

#endif
