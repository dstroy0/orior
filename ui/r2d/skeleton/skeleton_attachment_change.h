// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_attachment_change.h: Set Parent and Mesh of an attachment, each one as a run of the text of its skeleton.
// The calls hold no state (skeleton_attachment_change.c)
#ifndef R2D_SKELETON_ATTACHMENT_CHANGE_H
#define R2D_SKELETON_ATTACHMENT_CHANGE_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

typedef struct R2dSkeletonAttachmentChangeCfg R2dSkeletonAttachmentChangeCfg;

// An attachment that goes to another `slot`, or to a new `slot` on a bone. First come the run of a step, and the line
// of the attachment from 1. Then come the bone of a new `slot` and the new `slot`. Last come the old `slot`, its bone,
// and the old name
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    unsigned int bone;
    unsigned int slot;
    unsigned int from;
    unsigned int rode;
    char name[REDDO2D_CHAIN_BYTES];
} R2dSkeletonAttachmentMove;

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

// The steps of a R2dSkeletonAttachmentMove, each one a use of a skeleton (skeleton_run.h). The first makes the new
// `slot`, and the second moves the attachment. The third shows it in a `slot` that shows nothing. The last hides the
// old name in the old `slot`, where no skin has an attachment of that name there now
void r2d_skeleton_attachment_change_goes_slotted(const Reddo2dSkeleton *skeleton, void *context);
void r2d_skeleton_attachment_change_goes_moved(const Reddo2dSkeleton *skeleton, void *context);
void r2d_skeleton_attachment_change_goes_shown(const Reddo2dSkeleton *skeleton, void *context);
void r2d_skeleton_attachment_change_goes_hidden(const Reddo2dSkeleton *skeleton, void *context);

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
