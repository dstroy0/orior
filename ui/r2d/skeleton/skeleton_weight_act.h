// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_weight_act.h: the actions of the Weights view on the weights of one attachment. The calls hold no state
// (skeleton_weight_act.c)
#ifndef R2D_SKELETON_WEIGHT_ACT_H
#define R2D_SKELETON_WEIGHT_ACT_H
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"

typedef struct R2dSkeletonWeightActCfg R2dSkeletonWeightActCfg;

// The actions of the Weights view of Spine, in the order of its buttons, and their count. The value NONE stands for no
// open options
#define R2D_SKELETON_WEIGHTS_BIND 0u
#define R2D_SKELETON_WEIGHTS_REMOVE 1u
#define R2D_SKELETON_WEIGHTS_AUTO 2u
#define R2D_SKELETON_WEIGHTS_SMOOTH 3u
#define R2D_SKELETON_WEIGHTS_PRUNE 4u
#define R2D_SKELETON_WEIGHTS_WELD 5u
#define R2D_SKELETON_WEIGHTS_SWAP 6u
#define R2D_SKELETON_WEIGHTS_UPDATE 7u
#define R2D_SKELETON_WEIGHTS_ACTIONS 8u
#define R2D_SKELETON_WEIGHTS_NONE 0xffffffffu

// The actions past those of the buttons: a new place of a bone in the list and the table of a stroke. Then come the
// paste of weights and the paste of bones
#define R2D_SKELETON_WEIGHTS_ORDER R2D_SKELETON_WEIGHTS_ACTIONS
#define R2D_SKELETON_WEIGHTS_STROKE (R2D_SKELETON_WEIGHTS_ACTIONS + 1u)
#define R2D_SKELETON_WEIGHTS_PASTE (R2D_SKELETON_WEIGHTS_ACTIONS + 2u)
#define R2D_SKELETON_WEIGHTS_BONES_PASTE (R2D_SKELETON_WEIGHTS_ACTIONS + 3u)

// An action on the weights, one of R2D_SKELETON_WEIGHTS_*. Then come the `slot` of the other attachment of Weld, and
// the places of the list that a drag of a bone goes from and to
typedef struct
{
    unsigned int action;
    unsigned int slot;
    unsigned int from;
    unsigned int to;
} R2dSkeletonWeightsWork;

// The action `work_read` on the attachment of `vertices_read`, with its mesh `mesh_read` or EMBED_NULL. Its new
// vertices go into `vertices_out`, or into `mesh_out` for a mesh. 1, or 0 where nothing changes
int r2d_skeleton_weight_act_changed(const R2dSkeletonWeightActCfg *args);
// The bones of the mesh `mesh_read` bound to the new mesh `mesh_out`. The mesh `mesh_room` is room for the work. 1, or
// 0 where the new mesh takes no bone
int r2d_skeleton_weight_act_kept(const R2dSkeletonWeightActCfg *args);

// The bits of the locked bones and of the selected bones come from the bones list, and `vertex_picks` has the selected
// vertices, EMBED_NULL for each vertex. Prune leaves `most` bones on a vertex and no weight under `least`. Bind takes
// the bones of the bits `bound_read`.
//
// The weights `other_read` are those of the other attachment of Weld, of the stroke, or of the copy. The mesh of Weld
// is `other_mesh_read`, EMBED_NULL for no mesh, and `weld` is one of REDDO2D_WELD_*. Weld adds the count of its
// vertices to `welds_out`. A copy has the names of its bones, and the vertices that it comes from in
// `copied_picks_read`. The tables `made_out` and `room_out` are room for the work
struct R2dSkeletonWeightActCfg
{
    const R2dSkeletonWeightsWork *work_read;
    const Reddo2dPose *pose_read;
    const Reddo2dEditVertices *vertices_read;
    const Reddo2dEditMesh *mesh_read;
    Reddo2dEditVertices *vertices_out;
    Reddo2dEditMesh *mesh_out;
    Reddo2dEditMesh *mesh_room;
    unsigned long long locked;
    unsigned long long bone_picks;
    const unsigned long long *vertex_picks;
    unsigned int most;
    float least;
    const unsigned long long *bound_read;
    const Reddo2dEditWeights *other_read;
    const Reddo2dEditMesh *other_mesh_read;
    unsigned int weld;
    unsigned int *welds_out;
    char (*names)[REDDO2D_CHAIN_BYTES];
    const unsigned long long *copied_picks_read;
    Reddo2dEditWeights *made_out;
    Reddo2dEditWeights *room_out;
    const CellOwner *owner;
};

typedef struct
{
    int (*changed)(const R2dSkeletonWeightActCfg *args);
    int (*kept)(const R2dSkeletonWeightActCfg *args);
} R2dSkeletonWeightActNs;
EMBED_TABLE_LAYOUT(R2dSkeletonWeightActNs, changed, kept);
EMBED_TABLE_STORAGE R2dSkeletonWeightActNs r2d_skeleton_weight_act EMBED_UNUSED = {
    .changed = r2d_skeleton_weight_act_changed,
    .kept = r2d_skeleton_weight_act_kept,
};

#endif
