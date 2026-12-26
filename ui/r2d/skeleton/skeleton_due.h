// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_due.h: the transitions of the state machine of skeleton_editor.c that a call makes due. A call never starts
// a transition. It puts the transition into the queue of its caller. The state machine does each one after the call, in
// the order of the queue. The calls hold no state (skeleton_due.c)
#ifndef R2D_SKELETON_DUE_H
#define R2D_SKELETON_DUE_H
// the transitions: the rows of the tree read again, the frame on show, and the rows at the foot
#define SKELETON_DUE_TREE_READ 0u
#define SKELETON_DUE_FRAME_READ 1u
#define SKELETON_DUE_SHEET_READ 2u
// the selected keys put in order, the changes that no key holds taken away, and the pose of those changes made again
#define SKELETON_DUE_SELECTION_SORTED 3u
#define SKELETON_DUE_CHANGES_CLEARED 4u
#define SKELETON_DUE_CHANGES_FOLLOWED 5u
// the room of the queue, more than one call makes due
#define SKELETON_DUE_ROOM 16u

// the transitions that are due, in their order, and their count
typedef struct
{
    unsigned int due[SKELETON_DUE_ROOM];
    unsigned int count;
} SkeletonDue;

// the transition `due`, one of SKELETON_DUE_*, put at the end of the queue `queue`. 1, or 0 for a full queue
int skeleton_due_put(SkeletonDue *queue, unsigned int due);

#endif
