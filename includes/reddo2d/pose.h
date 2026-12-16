// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pose.h: the pose of a skeleton at one time, as the runtimes of Spine give it. The setup puts the values of the file
// on each bone, `slot` and constraint. An animation then puts the values of its keys at a time, through their curves.
// Last, the world gives each bone its matrix from its parent, and then applies the constraints in their order.
//
// A bone holds its local values, which the setup and the keys put. The world copies them to the applied values, and
// its matrix comes from those. A constraint changes the applied values, and the bones under it take their matrices
// again. The pose holds no cell: its tables are at the bounds of a skeleton (pose.c, pose_animation.c,
// pose_constraint.c)
#ifndef REDDO2D_POSE_H
#define REDDO2D_POSE_H
#include "skeleton.h"

typedef struct Reddo2dPoseCfg Reddo2dPoseCfg;

// the values of a bone that its matrix comes from, and its inherit
typedef struct
{
    float x;
    float y;
    float rotation;
    float scale_x;
    float scale_y;
    float shear_x;
    float shear_y;
    unsigned int inherit;
} Reddo2dPoseValues;

// A bone of a pose: its local values and its applied values, then its matrix and its place in the world
typedef struct
{
    Reddo2dPoseValues local;
    Reddo2dPoseValues applied;
    float a;
    float b;
    float c;
    float d;
    float world_x;
    float world_y;
} Reddo2dPoseBone;

// A `slot` of a pose: its tint in red, green, blue and alpha from 0 to 1, its dark color, and whether it has one. Then
// its attachment in the table of the skeleton, REDDO2D_NONE for none. Then comes the deform key of its mesh in the
// table of keys, REDDO2D_NONE for none. Last is the share of the way to the next key
typedef struct
{
    float color[4];
    float dark[3];
    unsigned int has_dark;
    unsigned int attachment;
    unsigned int deform_key;
    float deform_share;
} Reddo2dPoseSlot;

// A pose of `skeleton` in its skin `skin`, REDDO2D_NONE for the default skin alone. It holds the place of the root, its
// bones and its `slot` records, and the draw order as the `slot` at each place. Then come the values of each
// constraint, in the row of Reddo2dConstraint, which the keys of a mix change. Last come the constraints in the order
// of their `order`, which the setup sorts once
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    unsigned int skin;
    float x;
    float y;
    Reddo2dPoseBone bones[REDDO2D_BONES];
    Reddo2dPoseSlot slots[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    float constraint[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
    unsigned int constraints[REDDO2D_CONSTRAINTS];
} Reddo2dPose;

// The setup pose of `skeleton_read` in the skin `skin` put on `pose`, at the place `x`, `y`. A `slot` finds its
// attachment in the skin first, then in the skin `default`
void reddo2d_pose_setup(const Reddo2dPoseCfg *args);
// The keys of the animation `animation` at the time `time` in seconds put on `pose`. A timeline before its first key
// leaves the pose as it is. A time past the last key holds the last key
void reddo2d_pose_animated(const Reddo2dPoseCfg *args);
// The matrix of each bone of `pose`, and then the constraints of its skeleton in their order
void reddo2d_pose_world(const Reddo2dPoseCfg *args);
// The value of the curve of the key `key_read` at `percent`, from 0 to 1 of the step to the next key
float reddo2d_pose_curved(const Reddo2dPoseCfg *args);
// The world places of the vertices of the mesh or the path of the `slot` `slot` of `pose_read`, after the world. Each
// vertex puts x and y into `positions_out`, which has room for `room` numbers. A linked mesh takes the vertices of its
// parent. The answer is the count of the vertices, or 0 where the attachment is neither or the room is too small
unsigned int reddo2d_pose_vertices(const Reddo2dPoseCfg *args);

struct Reddo2dPoseCfg
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dPose *pose;
    const Reddo2dPose *pose_read;
    unsigned int skin;
    float x;
    float y;
    unsigned int animation;
    double time;
    const Reddo2dKey *key_read;
    float percent;
    unsigned int slot;
    float *positions_out;
    unsigned int room;
};

typedef struct
{
    void (*setup)(const Reddo2dPoseCfg *args);
    void (*animated)(const Reddo2dPoseCfg *args);
    void (*world)(const Reddo2dPoseCfg *args);
    float (*curved)(const Reddo2dPoseCfg *args);
    unsigned int (*vertices)(const Reddo2dPoseCfg *args);
} Reddo2dPoseNs;
EMBED_TABLE_LAYOUT(Reddo2dPoseNs, setup, animated, world, curved, vertices);
EMBED_TABLE_STORAGE Reddo2dPoseNs reddo2d_pose EMBED_UNUSED = {
    .setup = reddo2d_pose_setup,
    .animated = reddo2d_pose_animated,
    .world = reddo2d_pose_world,
    .curved = reddo2d_pose_curved,
    .vertices = reddo2d_pose_vertices,
};

#endif
