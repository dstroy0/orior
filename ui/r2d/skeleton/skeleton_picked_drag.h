// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_picked_drag.h: the drags of the selected bones and attachments together, and the change that a move gives
// each of them. The caller holds the record of the drags, and the calls hold no state (skeleton_picked_drag.c)
#ifndef R2D_SKELETON_PICKED_DRAG_H
#define R2D_SKELETON_PICKED_DRAG_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_change.h"

// the words with a bit for each attachment
#define R2D_SKELETON_ATTACHMENT_WORDS (REDDO2D_ATTACHMENTS / 64u)

typedef struct R2dSkeletonPickedDragCfg R2dSkeletonPickedDragCfg;

// A press on the selection for a change of it. First come the skeleton and its pose. Then comes the bone or the
// attachment under the pointer, the other REDDO2D_NONE. Then come the line of its statement from 1, the tool, the axes,
// and the place of the press. With `alone` at 1, the bone takes the change alone. With `every` at 1, no selected bone
// carries another
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dPose *pose;
    unsigned int bone;
    unsigned int attachment;
    unsigned int line;
    unsigned int tool;
    unsigned int axes;
    float x;
    float y;
    int alone;
    int every;
} R2dSkeletonPickedPress;

// The move of a drag of the one under the pointer: its drag, and its new values with the bits of those that change.
// Then come the reach and the keys of the move
typedef struct
{
    Reddo2dEditDrag *drag;
    const Reddo2dPoseValues *values;
    unsigned int changed;
    float grip;
    unsigned int keep;
} R2dSkeletonPickedMove;

// The drags of a press: the bone and the attachment under the pointer, each REDDO2D_NONE for none, and the line of its
// statement from 1. Then come the bones that take the change, with their places in the table and their drags. Then come
// the attachments in the same way, in the order of the table. Last comes a bit for each attachment that is a region
typedef struct
{
    unsigned int bone;
    unsigned int attachment;
    unsigned int line;
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dEditDrag drags[REDDO2D_BONES];
    unsigned int items;
    unsigned int item[REDDO2D_SLOTS];
    Reddo2dEditDrag item_drags[REDDO2D_SLOTS];
    unsigned long long regions[R2D_SKELETON_ATTACHMENT_WORDS];
} R2dSkeletonPickedDrag;

// The drags `kept` of the press `press`: its bone, and each selected bone and attachment. A selected bone or `slot` has
// a bit in `bone_picks` or in `slot_picks`, each EMBED_NULL for no selection. In the axes World, Translate leaves out
// each one that a selected bone carries. `options` are the REDDO2D_COMPENSATE_* that act. `setup` is 1 in setup mode,
// and `vertices_out` is room for the work
void r2d_skeleton_picked_drag_begun(const R2dSkeletonPickedDragCfg *args);
// The drag of the attachment that the `slot` `slot` shows, begun at the place of `press` into `drag_out`. The answer is
// the attachment that takes the change, or REDDO2D_NONE where the tools take none
unsigned int r2d_skeleton_picked_drag_item_begun(const R2dSkeletonPickedDragCfg *args);
// the bone `at` put into `set`, from the values `from` to `values`, with the bits `changed`
void r2d_skeleton_picked_drag_bone_put(const R2dSkeletonPickedDragCfg *args);
// The attachment `at` put into `set` in the same way. With `pixels` at 1, the place of a region goes to a whole or a
// half pixel
void r2d_skeleton_picked_drag_item_put(const R2dSkeletonPickedDragCfg *args);
// each bone and attachment of `kept` put into `set`, with the change of the move `move`
void r2d_skeleton_picked_drag_moved(const R2dSkeletonPickedDragCfg *args);
// the place of a region in `values_out` at a whole or a half pixel, where `changed` has a bit of the place
void r2d_skeleton_picked_drag_snapped(const R2dSkeletonPickedDragCfg *args);

// The bones of a chain that ends with the bone `at` of `skeleton_read`, from the root down, into `bones_out`. They are
// each selected bone above it, with a bit in `bone_picks`, and then the bone. The answer is their count
unsigned int r2d_skeleton_picked_drag_chain(const R2dSkeletonPickedDragCfg *args);

struct R2dSkeletonPickedDragCfg
{
    R2dSkeletonPickedDrag *kept;
    const R2dSkeletonPickedPress *press;
    const unsigned long long *bone_picks;
    const unsigned long long *slot_picks;
    unsigned int options;
    int setup;
    Reddo2dEditVertices *vertices_out;
    unsigned int slot;
    Reddo2dEditDrag *drag_out;
    R2dSkeletonBonesSet *set;
    unsigned int at;
    const Reddo2dPoseValues *from;
    const Reddo2dPoseValues *values;
    unsigned int changed;
    int pixels;
    const R2dSkeletonPickedMove *move;
    Reddo2dPoseValues *values_out;
    const Reddo2dSkeleton *skeleton_read;
    unsigned int *bones_out;
};

typedef struct
{
    void (*begun)(const R2dSkeletonPickedDragCfg *args);
    unsigned int (*item_begun)(const R2dSkeletonPickedDragCfg *args);
    void (*bone_put)(const R2dSkeletonPickedDragCfg *args);
    void (*item_put)(const R2dSkeletonPickedDragCfg *args);
    void (*moved)(const R2dSkeletonPickedDragCfg *args);
    void (*snapped)(const R2dSkeletonPickedDragCfg *args);
    unsigned int (*chain)(const R2dSkeletonPickedDragCfg *args);
} R2dSkeletonPickedDragNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPickedDragNs, begun, item_begun, bone_put, item_put, moved, snapped, chain);
EMBED_TABLE_STORAGE R2dSkeletonPickedDragNs r2d_skeleton_picked_drag EMBED_UNUSED = {
    .begun = r2d_skeleton_picked_drag_begun,
    .item_begun = r2d_skeleton_picked_drag_item_begun,
    .bone_put = r2d_skeleton_picked_drag_bone_put,
    .item_put = r2d_skeleton_picked_drag_item_put,
    .moved = r2d_skeleton_picked_drag_moved,
    .snapped = r2d_skeleton_picked_drag_snapped,
    .chain = r2d_skeleton_picked_drag_chain,
};

#endif
