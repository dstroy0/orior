// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bone_change.h: the edits of the bones of a skeleton, each one as a run of its text. The caller gives the
// pose on show, and the calls hold no state (skeleton_bone_change.c)
#ifndef R2D_SKELETON_BONE_CHANGE_H
#define R2D_SKELETON_BONE_CHANGE_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_change.h"

typedef struct R2dSkeletonBoneChangeCfg R2dSkeletonBoneChangeCfg;

// Each call puts its change of the text of `run` into the run, with a cell of the owner of the run. A run with no line
// is no change
//
// a new bone under the bone `bone` of the pose `pose`, with its origin at `x`, `y`
void r2d_skeleton_bone_change_made(const R2dSkeletonBoneChangeCfg *args);
// a new bone under the bone `bone` of the pose `pose`, with its origin at the tip of that bone
void r2d_skeleton_bone_change_grown(const R2dSkeletonBoneChangeCfg *args);
// The slots with a bit in `slot_picks_read` with the chains of a new bone under the bone `bone`, which takes the name
// of the `slot` `slot`. The chain of the new bone goes into `name_out`, and the bone that each `slot` had into
// `rode_out`. 1, or 0 for no change
int r2d_skeleton_bone_change_boned(const R2dSkeletonBoneChangeCfg *args);
// The new bone of that change, with the chain `name_out` under the bone `bone`. The places in `rode_out` go to those of
// the new text. 1, or 0 for no change
int r2d_skeleton_bone_change_slotted(const R2dSkeletonBoneChangeCfg *args);
// The slots with a bit in `slot_picks_read` moved to the bone `bone`. The cursor stays with the `slot` `slot`, and the
// bone that each `slot` had goes into `rode_out`
void r2d_skeleton_bone_change_slots_parented(const R2dSkeletonBoneChangeCfg *args);
// A bit for each `slot` of the `count` nodes at `nodes_read` into `picks_out`. 1 where one of them is a `slot`
int r2d_skeleton_bone_change_slots_picked(const R2dSkeletonBoneChangeCfg *args);
// The tip of the bone `bone` of `pose` moved from the place `from_read` to `x`, `y`, with the bits `keep` of the keys.
// Each bone with a bit in `picks_read` changes its length with it. `touched_out` keeps the bits of the values of each
// bone that changed since the press
void r2d_skeleton_bone_change_stretched(const R2dSkeletonBoneChangeCfg *args);
// The chains of the bones that go under the bone `parent`, into `names_out`, with their count as the answer. They are
// the bone `bone` and each one with a bit in `picks_read`. A bone under another one of them goes with that one. The new
// parent and each bone over it stay
unsigned int r2d_skeleton_bone_change_moving(const R2dSkeletonBoneChangeCfg *args);
// The `count` bones with the chains at `names_out` under the bone with the chain `parent_name`, each at its world place
// in `pose`. The first call puts the statements that stand before the new parent after it. It is no change where none
// stands there, and it gives no new chain. The second call moves the bones, and their new chains go into `names_out`
void r2d_skeleton_bone_change_ordered(const R2dSkeletonBoneChangeCfg *args);
void r2d_skeleton_bone_change_parented(const R2dSkeletonBoneChangeCfg *args);
// Each bone of `pose` with a bit in `picks_read` split into `count` bones by the options `options`, REDDO2D_SPLIT_*.
// The cursor goes with the bone `bone`. The bits of the bones in the new text go into `picks_out`
void r2d_skeleton_bone_change_split(const R2dSkeletonBoneChangeCfg *args);
// The set `set_read` with Compensation, from the first changed statement to the last. `pose` has the pose at the press,
// and then the pose after the change. The bits `picks_read` are the bones of the set, and `changed_read` has the bits
// of the values of each bone that change. `options` are REDDO2D_COMPENSATE_*, with `attachment` for the last one of
// them. `vertices_out` is room for the work
void r2d_skeleton_bone_change_compensated(const R2dSkeletonBoneChangeCfg *args);

struct R2dSkeletonBoneChangeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    R2dSkeletonRun *run;
    Reddo2dPose *pose;
    unsigned int bone;
    unsigned int parent;
    unsigned int slot;
    unsigned int attachment;
    float x;
    float y;
    const float *from_read;
    unsigned int keep;
    unsigned int count;
    unsigned int options;
    const unsigned long long *picks_read;
    const unsigned long long *slot_picks_read;
    const char *parent_name;
    char (*names_out)[REDDO2D_CHAIN_BYTES];
    char *name_out;
    unsigned int *rode_out;
    unsigned int *touched_out;
    unsigned long long *picks_out;
    const R2dSkeletonBonesSet *set_read;
    const unsigned int *changed_read;
    const unsigned int *nodes_read;
    Reddo2dEditVertices *vertices_out;
};

typedef struct
{
    void (*made)(const R2dSkeletonBoneChangeCfg *args);
    void (*grown)(const R2dSkeletonBoneChangeCfg *args);
    int (*boned)(const R2dSkeletonBoneChangeCfg *args);
    int (*slotted)(const R2dSkeletonBoneChangeCfg *args);
    void (*slots_parented)(const R2dSkeletonBoneChangeCfg *args);
    int (*slots_picked)(const R2dSkeletonBoneChangeCfg *args);
    void (*stretched)(const R2dSkeletonBoneChangeCfg *args);
    unsigned int (*moving)(const R2dSkeletonBoneChangeCfg *args);
    void (*ordered)(const R2dSkeletonBoneChangeCfg *args);
    void (*parented)(const R2dSkeletonBoneChangeCfg *args);
    void (*split)(const R2dSkeletonBoneChangeCfg *args);
    void (*compensated)(const R2dSkeletonBoneChangeCfg *args);
} R2dSkeletonBoneChangeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneChangeNs, made, grown, boned, slotted, slots_parented, slots_picked, stretched,
                   moving, ordered, parented, split, compensated);
EMBED_TABLE_STORAGE R2dSkeletonBoneChangeNs r2d_skeleton_bone_change EMBED_UNUSED = {
    .made = r2d_skeleton_bone_change_made,
    .grown = r2d_skeleton_bone_change_grown,
    .boned = r2d_skeleton_bone_change_boned,
    .slotted = r2d_skeleton_bone_change_slotted,
    .slots_parented = r2d_skeleton_bone_change_slots_parented,
    .slots_picked = r2d_skeleton_bone_change_slots_picked,
    .stretched = r2d_skeleton_bone_change_stretched,
    .moving = r2d_skeleton_bone_change_moving,
    .ordered = r2d_skeleton_bone_change_ordered,
    .parented = r2d_skeleton_bone_change_parented,
    .split = r2d_skeleton_bone_change_split,
    .compensated = r2d_skeleton_bone_change_compensated,
};

#endif
