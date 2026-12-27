// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_internal.h: what the sources of the pose share. That is the matrix of one bone from its applied values, as
// Bone.updateWorldTransform of the runtimes of Spine gives it. Then it is the applied values of one bone from its
// matrix, as Bone.updateAppliedTransform gives them, and the apply of one constraint. The sources of the pose and its
// tools alone include this (pose.c, pose_animation.c, pose_constraint.c, pose_path.c, pose_physics.c, pose_slider.c,
// pose_transform.c, pose_track.c, edit.c, edit_chain.c, edit_vertex.c, edit_knot.c, edit_vertex_write.c)
#ifndef REDDO2D_POSE_INTERNAL_H
#define REDDO2D_POSE_INTERNAL_H
#include "../../base/arith/arith.h"
#include "pose.h"

// the words of the bits of the constraints that are active
#define POSE_CONSTRAINT_WORDS REDDO2D_POSE_CONSTRAINT_WORDS

// 1 where the bit of `place` is on in `bits`, else 0
EMBED_INLINE int pose_bit(const unsigned long long *bits, unsigned int place)
{
    // the bit is 0 or 1
    return (int)((bits[place >> 6u] >> (place & 63u)) & 1ULL);
}

// the radians of one degree, and the degrees of one radian
#define POSE_RADIANS ((float)(ARITH_PI / 180.0))
#define POSE_DEGREES ((float)(180.0 / ARITH_PI))
#define POSE_PI ((float)ARITH_PI)

// the cosine and the sine of a turn in degrees
EMBED_INLINE float pose_cos(float degrees)
{
    return arith_cos_f32(degrees * POSE_RADIANS);
}

EMBED_INLINE float pose_sin(float degrees)
{
    return arith_sin_f32(degrees * POSE_RADIANS);
}

// a turn in degrees from -360 to 360 brought into -180 to 180
EMBED_INLINE float pose_wrapped(float turn)
{
    const float over = (turn > 180.0f) ? -360.0f : 0.0f;
    const float under = (turn < -180.0f) ? 360.0f : 0.0f;
    return turn + over + under;
}

// a matrix of the world and its place: the four numbers a, b, c and d, then x and y
typedef struct
{
    float a;
    float b;
    float c;
    float d;
    float x;
    float y;
} PoseMatrix;

// The matrix of the parent of the bone `bone`. A root takes a matrix of no turn and no scale at the place of the pose.
// The skeleton of Spine gives its root bone the same matrix
EMBED_INLINE PoseMatrix pose_parent(const Reddo2dPose *pose, unsigned int bone)
{
    const unsigned int parent_at = pose->skeleton->bones[bone].parent;
    if (parent_at == REDDO2D_NONE)
    {
        return (PoseMatrix){.a = 1.0f, .d = 1.0f, .x = pose->x, .y = pose->y};
    }
    const Reddo2dPoseBone *const parent = &pose->bones[parent_at];
    return (PoseMatrix){
        .a = parent->a, .b = parent->b, .c = parent->c, .d = parent->d, .x = parent->world_x, .y = parent->world_y};
}

// How the keys of an animation go onto a pose. A play puts them whole, with `alpha` 1. A slider mixes them by its
// `alpha`, or adds their change with `adds` 1. `moved` is EMBED_NULL for a play, whose keys go onto the local values of
// the bones. For a slider, they go onto the applied values, and each such bone takes a 1 in `moved`
typedef struct
{
    float alpha;
    unsigned int adds;
    unsigned char *moved;
} PoseMix;

// The keys of the animation `animation` of `args` at the time `time` put on its pose, as `mix` says
// (pose_animation.c)
void pose_animation_put(const Reddo2dPoseCfg *args, const PoseMix *mix);
// The slider `constraint` of the skeleton of the pose applied: its animation at its time goes onto the pose. Each bone
// that it moves, and each bone under one, has its matrix after it, and takes a 1 in `moved` (pose_slider.c)
void pose_slider_applied(Reddo2dPose *pose, unsigned int constraint, unsigned char *moved);
// The `slot` records, the draw order and the values of the constraints as they were before the first slider of the last
// world. With no slider since, the pose stays as it is (pose_slider.c)
void pose_slid_undone(Reddo2dPose *pose);
// The attachment of the `slot` `slot` named `name` in the first skin of the pose that has it, then in the skin
// `default`. The answer is its place in the table of the skeleton, REDDO2D_NONE where no skin has it or the name is
// empty
unsigned int pose_attachment_found(const Reddo2dPose *pose, unsigned int slot, const char *name);
// The skin and the pins of `args` into `skins_out`, REDDO2D_SKINS at most, the one whose attachments win first. The
// answer is their count (pose_skin.c)
unsigned int pose_skins_put(const Reddo2dPoseCfg *args, unsigned int *skins_out);
// The bones and the constraints of the pose that are active in its skins, into their bits. `every` makes each bone
// active (pose_skin.c)
void pose_skin_activated(Reddo2dPose *pose, int every);
// the matrix of the bone `bone` of the pose and its place, from its applied values and its parent
void pose_bone_world(Reddo2dPose *pose, unsigned int bone);
// the applied values of the bone `bone` of the pose, from its matrix and its parent
void pose_bone_applied(Reddo2dPose *pose, unsigned int bone);
// the applied values `value` of the bone `bone` set, and its matrix taken again
EMBED_INLINE void pose_bone_set(Reddo2dPose *pose, unsigned int bone, Reddo2dPoseValues value)
{
    pose->bones[bone].applied = value;
    pose_bone_world(pose, bone);
}
// The property `property` of the bone `bone`, one of REDDO2D_PROPERTY_*, as Spine 4.3 reads one. It comes from the
// applied values with `local` 1, and else from the world. `offsets` has a number for each property that goes onto it,
// or is EMBED_NULL. A turn in the world goes from 0 down to -360 degrees (pose_transform.c)
float pose_property(const Reddo2dPoseBone *bone, unsigned int property, int local, const float *offsets);
// The transform constraint `constraint` of the skeleton of the pose applied. Each bone that it moves takes a 1 in
// `moved` (pose_transform.c)
void pose_transform_applied(Reddo2dPose *pose, unsigned int constraint, unsigned char *moved);
// The values of a bone with the matrix `bone` under the matrix `parent` into `value`, as Bone.updateAppliedTransform
// gives them. A root takes its parent as a place alone. The inherit and the turn of `value` choose how the bone reads
// its parent
void pose_values_found(PoseMatrix parent, PoseMatrix bone, int root, Reddo2dPoseValues *value);
// The constraint `constraint` of the skeleton of the pose applied. Each bone that it moves takes a 1 in `moved`, which
// holds one byte for each bone
void pose_constraint_applied(Reddo2dPose *pose, unsigned int constraint, unsigned char *moved);
// The path constraint `constraint` of the skeleton of the pose applied, where its target `slot` shows a path. Each bone
// that it moves takes a 1 in `moved` (pose_path.c)
void pose_path_applied(Reddo2dPose *pose, unsigned int constraint, unsigned char *moved);
// The length to the end of each of the `count` curves at `world` into `curves`, in 4 parts for each curve, as Spine
// measures them. Each curve is eight numbers, a knot, two handles and a knot, and the next curve begins at its last
// knot. The answer is the length of the whole path (pose_path.c)
float pose_path_measured(const float *world, unsigned int count, float *curves);
// The `lengths` of the path with `vertices` vertices at the world places `places`, one for each knot, as the file gives
// them. `closed` is 1 for a closed path. The last length of an open path is that of the whole path (pose_path.c)
void pose_path_lengths(const float *places, unsigned int vertices, int closed, float *lengths);
// The physics constraint `constraint` of the skeleton of the pose applied, by the physics and the mode of the pose. Its
// bone takes a 1 in `moved` (pose_physics.c)
void pose_physics_applied(Reddo2dPose *pose, unsigned int constraint, unsigned char *moved);
// The state `state` of a physics constraint brought to rest at the time `time`, as PhysicsConstraint.reset of Spine
// gives it. The next update takes the place of the bone as its rest
void pose_physics_reset(Reddo2dPhysicsConstraint *state, double time);

#endif
