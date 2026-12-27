// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_constraint.c: the constraints of a pose. An ik constraint follows IkConstraint of the runtimes of
// Spine, with a skeleton at a scale of 1. A transform constraint goes to pose_transform.c, and a path constraint goes
// to pose_path.c. A physics constraint goes to pose_physics.c, and a slider goes to pose_slider.c
#include "pose_internal.h"

// the least length and the least determinant that the ik divides by
#define POSE_IK_SMALL 0.0001f

// a turn in degrees brought into -180 to 180
static float pose_wrap(float degrees)
{
    return (degrees > 180.0f) ? (degrees - 360.0f) : ((degrees < -180.0f) ? (degrees + 360.0f) : degrees);
}

// the factor of the scale down of a bone whose scale across takes the factor `scale`, by the mode of the constraint
static float pose_ik_scale(unsigned int mode, float scale)
{
    // past the least scale, the volume of Spine goes on a line and not up without a bound
    const float volume = 1.0f / ((scale < 0.7f) ? (0.25f + (0.642857f * scale)) : scale);
    const float other = (mode == REDDO2D_SCALE_VOLUME) ? volume : 1.0f;
    return (mode == REDDO2D_SCALE_UNIFORM) ? scale : other;
}

// The ik of one bone to the place `target_x`, `target_y` in the world at the mix `alpha`, as IkConstraint.apply of one
// bone gives it
static void pose_ik_one(Reddo2dPose *pose, unsigned int bone_at, float target_x, float target_y, unsigned int compress,
                        unsigned int stretch, unsigned int mode, float alpha)
{
    const Reddo2dPoseBone *const bone = &pose->bones[bone_at];
    Reddo2dPoseValues value = bone->applied;
    PoseMatrix parent = pose_parent(pose, bone_at);
    float turn = -value.shear_x - value.rotation;
    float across = target_x - bone->world_x;
    float down = target_y - bone->world_y;
    if (value.inherit != REDDO2D_INHERIT_ONLY_TRANSLATION)
    {
        if (value.inherit == REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION)
        {
            const float scale = arith_abs_f32((parent.a * parent.d) - (parent.b * parent.c)) /
                                arith_max_f32(POSE_IK_SMALL, (parent.a * parent.a) + (parent.c * parent.c));
            parent.b = -parent.c * scale;
            parent.d = parent.a * scale;
            turn += arith_atan2_f32(parent.c, parent.a) * POSE_DEGREES;
        }
        const float x = target_x - parent.x;
        const float y = target_y - parent.y;
        const float determinant = (parent.a * parent.d) - (parent.b * parent.c);
        const int flat = arith_abs_f32(determinant) <= POSE_IK_SMALL;
        across = flat ? 0.0f : ((((x * parent.d) - (y * parent.b)) / determinant) - value.x);
        down = flat ? 0.0f : ((((y * parent.a) - (x * parent.c)) / determinant) - value.y);
    }
    turn += arith_atan2_f32(down, across) * POSE_DEGREES;
    turn = pose_wrap((value.scale_x < 0.0f) ? (turn + 180.0f) : turn);
    if ((compress != 0u) || (stretch != 0u))
    {
        if ((value.inherit == REDDO2D_INHERIT_NO_SCALE) || (value.inherit == REDDO2D_INHERIT_NO_SCALE_OR_REFLECTION))
        {
            across = target_x - bone->world_x;
            down = target_y - bone->world_y;
        }
        // the length of a bone is far inside the range of a float
        const float length = (float)pose->skeleton->bones[bone_at].value[REDDO2D_BONE_LENGTH] * value.scale_x;
        const float distance = (across * across) + (down * down);
        const int short_of = (compress != 0u) && (distance < (length * length));
        const int past = (stretch != 0u) && (distance > (length * length));
        if ((length > POSE_IK_SMALL) && (short_of || past))
        {
            const float scale = (((arith_root_f32(distance) / length) - 1.0f) * alpha) + 1.0f;
            value.scale_x *= scale;
            value.scale_y *= pose_ik_scale(mode, scale);
        }
    }
    value.rotation += turn * alpha;
    pose_bone_set(pose, bone_at, value);
}

// The two turns in radians of an ik of two bones whose parent has a scale `scale_x` across and `scale_y` down that
// differ. The target is at `tx`, `ty` from the parent, and `dd` is the square of its distance. The turn of the parent
// goes to `turns[0]`, and the turn of the child goes to `turns[1]`
static void pose_ik_uneven(float l1, float l2, float scale_x, float scale_y, float tx, float ty, float bend,
                           float *turns)
{
    const float dd = (tx * tx) + (ty * ty);
    const float a = scale_x * l2;
    const float b = scale_y * l2;
    const float aa = a * a;
    const float bb = b * b;
    const float ta = arith_atan2_f32(ty, tx);
    float c = (bb * l1 * l1) + (aa * dd) - (aa * bb);
    const float c1 = -2.0f * bb * l1;
    const float c2 = bb - aa;
    const float d = (c1 * c1) - (4.0f * c2 * c);
    if (d >= 0.0f)
    {
        float q = arith_root_f32(d);
        q = (c1 < 0.0f) ? -q : q;
        q = -(c1 + q) * 0.5f;
        const float r0 = q / c2;
        const float r1 = c / q;
        const float r = (arith_abs_f32(r0) < arith_abs_f32(r1)) ? r0 : r1;
        const float left = dd - (r * r);
        if (left >= 0.0f)
        {
            const float y = arith_root_f32(left) * bend;
            turns[0] = ta - arith_atan2_f32(y, r);
            turns[1] = arith_atan2_f32(y / scale_y, (r - l1) / scale_x);
            return;
        }
    }
    float min_angle = POSE_PI;
    float min_x = l1 - a;
    float min_distance = min_x * min_x;
    float min_y = 0.0f;
    float max_angle = 0.0f;
    float max_x = l1 + a;
    float max_distance = max_x * max_x;
    float max_y = 0.0f;
    c = -a * l1 / (aa - bb);
    if ((c >= -1.0f) && (c <= 1.0f))
    {
        c = arith_acos_f32(c);
        const float x = (a * arith_cos_f32(c)) + l1;
        const float y = b * arith_sin_f32(c);
        const float distance = (x * x) + (y * y);
        min_angle = (distance < min_distance) ? c : min_angle;
        min_x = (distance < min_distance) ? x : min_x;
        min_y = (distance < min_distance) ? y : min_y;
        min_distance = (distance < min_distance) ? distance : min_distance;
        max_angle = (distance > max_distance) ? c : max_angle;
        max_x = (distance > max_distance) ? x : max_x;
        max_y = (distance > max_distance) ? y : max_y;
        max_distance = (distance > max_distance) ? distance : max_distance;
    }
    const int near = dd <= ((min_distance + max_distance) * 0.5f);
    turns[0] = ta - arith_atan2_f32((near ? min_y : max_y) * bend, near ? min_x : max_x);
    turns[1] = (near ? min_angle : max_angle) * bend;
}

// The values of an ik of two bones: the place of the target, the bend, and the stretch. Then come the mode of the scale
// down, the softness and the mix
typedef struct
{
    float target_x;
    float target_y;
    float bend;
    unsigned int stretch;
    unsigned int mode;
    float softness;
    float alpha;
} PoseIk;

// The ik of the bone `parent_at` and its child `child_at`, as IkConstraint.apply of two bones gives it. The answer is 1
// where it moves the two bones, and 0 where a bone has an inherit other than normal
static unsigned int pose_ik_two(Reddo2dPose *pose, unsigned int parent_at, unsigned int child_at, const PoseIk *ik)
{
    const Reddo2dPoseBone *const parent = &pose->bones[parent_at];
    const Reddo2dPoseValues parent_value = parent->applied;
    const Reddo2dPoseValues child_value = pose->bones[child_at].applied;
    if ((parent_value.inherit != REDDO2D_INHERIT_NORMAL) || (child_value.inherit != REDDO2D_INHERIT_NORMAL))
    {
        return 0u;
    }
    float scale_x = parent_value.scale_x;
    float scale_y = parent_value.scale_y;
    const float psx = arith_abs_f32(scale_x);
    const float psy = arith_abs_f32(scale_y);
    const float csx = arith_abs_f32(child_value.scale_x);
    const float os1 = (scale_x < 0.0f) ? 180.0f : 0.0f;
    const float os2 = (child_value.scale_x < 0.0f) ? 180.0f : 0.0f;
    const float s2 = ((scale_x < 0.0f) != (scale_y < 0.0f)) ? -1.0f : 1.0f;
    const int even = arith_abs_f32(psx - psy) <= POSE_IK_SMALL;
    const float cx = child_value.x;
    const float cy = (!even || (ik->stretch != 0u)) ? 0.0f : child_value.y;
    const float cwx = (parent->a * cx) + (parent->b * cy) + parent->world_x;
    const float cwy = (parent->c * cx) + (parent->d * cy) + parent->world_y;
    const PoseMatrix above = pose_parent(pose, parent_at);
    float inverse = (above.a * above.d) - (above.b * above.c);
    inverse = (arith_abs_f32(inverse) <= POSE_IK_SMALL) ? 0.0f : (1.0f / inverse);
    float x = cwx - above.x;
    float y = cwy - above.y;
    const float dx = (((x * above.d) - (y * above.b)) * inverse) - parent_value.x;
    const float dy = (((y * above.a) - (x * above.c)) * inverse) - parent_value.y;
    const float l1 = arith_hypot_f32(dx, dy);
    // the length of a bone is far inside the range of a float
    float l2 = (float)pose->skeleton->bones[child_at].value[REDDO2D_BONE_LENGTH] * csx;
    if (l1 < POSE_IK_SMALL)
    {
        pose_ik_one(pose, parent_at, ik->target_x, ik->target_y, 0u, ik->stretch, 0u, ik->alpha);
        Reddo2dPoseValues child = child_value;
        child.x = cx;
        child.y = cy;
        child.rotation = 0.0f;
        pose_bone_set(pose, child_at, child);
        return 1u;
    }
    x = ik->target_x - above.x;
    y = ik->target_y - above.y;
    float tx = (((x * above.d) - (y * above.b)) * inverse) - parent_value.x;
    float ty = (((y * above.a) - (x * above.c)) * inverse) - parent_value.y;
    float dd = (tx * tx) + (ty * ty);
    if (ik->softness != 0.0f)
    {
        const float softness = ik->softness * psx * (csx + 1.0f) * 0.5f;
        const float td = arith_root_f32(dd);
        const float sd = td - l1 - (l2 * psx) + softness;
        if (sd > 0.0f)
        {
            float part = arith_min_f32(1.0f, sd / (softness * 2.0f)) - 1.0f;
            part = (sd - (softness * (1.0f - (part * part)))) / td;
            tx -= part * tx;
            ty -= part * ty;
            dd = (tx * tx) + (ty * ty);
        }
    }
    float turns[2];
    if (even)
    {
        l2 *= psx;
        float cos = (dd - (l1 * l1) - (l2 * l2)) / (2.0f * l1 * l2);
        const int reached = cos > 1.0f;
        turns[1] = (cos < -1.0f) ? (POSE_PI * ik->bend) : (reached ? 0.0f : (arith_acos_f32(cos) * ik->bend));
        cos = arith_min_f32(1.0f, arith_max_f32(-1.0f, cos));
        if (reached && (ik->stretch != 0u))
        {
            const float scale = (((arith_root_f32(dd) / (l1 + l2)) - 1.0f) * ik->alpha) + 1.0f;
            scale_x *= scale;
            scale_y *= pose_ik_scale(ik->mode, scale);
        }
        const float a = l1 + (l2 * cos);
        const float b = l2 * arith_sin_f32(turns[1]);
        turns[0] = arith_atan2_f32((ty * a) - (tx * b), (tx * a) + (ty * b));
    }
    else
    {
        pose_ik_uneven(l1, l2, psx, psy, tx, ty, ik->bend, turns);
    }
    const float os = arith_atan2_f32(cy, cx) * s2;
    Reddo2dPoseValues parent_put = parent_value;
    const float parent_turn = pose_wrap(((turns[0] - os) * POSE_DEGREES) + os1 - parent_value.rotation);
    parent_put.rotation += parent_turn * ik->alpha;
    parent_put.scale_x = scale_x;
    parent_put.scale_y = scale_y;
    parent_put.shear_x = 0.0f;
    parent_put.shear_y = 0.0f;
    pose_bone_set(pose, parent_at, parent_put);
    Reddo2dPoseValues child_put = child_value;
    const float child_turn =
        pose_wrap(((((turns[1] + os) * POSE_DEGREES) - child_value.shear_x) * s2) + os2 - child_value.rotation);
    child_put.x = cx;
    child_put.y = cy;
    child_put.rotation += child_turn * ik->alpha;
    pose_bone_set(pose, child_at, child_put);
    return 1u;
}

void pose_constraint_applied(Reddo2dPose *pose, unsigned int constraint_at, unsigned char *moved)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[constraint_at];
    const float *const values = pose->constraint[constraint_at];
    const unsigned int *const links = &skeleton->links[constraint->first_link];
    if (constraint->kind == REDDO2D_CONSTRAINT_PATH)
    {
        pose_path_applied(pose, constraint_at, moved);
        return;
    }
    if (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS)
    {
        pose_physics_applied(pose, constraint_at, moved);
        return;
    }
    if (constraint->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        pose_slider_applied(pose, constraint_at, moved);
        return;
    }
    if ((constraint->kind != REDDO2D_CONSTRAINT_IK) && (constraint->kind != REDDO2D_CONSTRAINT_TRANSFORM))
    {
        return;
    }
    const unsigned int target_at = REDDO2D_SKELETON_INDEX(constraint->target);
    if (constraint->kind == REDDO2D_CONSTRAINT_IK)
    {
        const float alpha = values[REDDO2D_IK_MIX];
        const Reddo2dPoseBone *const target = &pose->bones[target_at];
        const unsigned int first = REDDO2D_SKELETON_INDEX(links[0]);
        if ((alpha != 0.0f) && (constraint->links == 1u))
        {
            pose_ik_one(pose, first, target->world_x, target->world_y, values[REDDO2D_IK_COMPRESS] != 0.0f,
                        values[REDDO2D_IK_STRETCH] != 0.0f, (unsigned int)values[REDDO2D_IK_SCALE_Y], alpha);
            moved[first] = 1u;
        }
        if ((alpha != 0.0f) && (constraint->links == 2u))
        {
            const unsigned int second = REDDO2D_SKELETON_INDEX(links[1]);
            const PoseIk ik = {.target_x = target->world_x,
                               .target_y = target->world_y,
                               .bend = (values[REDDO2D_IK_BEND_POSITIVE] != 0.0f) ? 1.0f : -1.0f,
                               .stretch = values[REDDO2D_IK_STRETCH] != 0.0f,
                               .mode = (unsigned int)values[REDDO2D_IK_SCALE_Y],
                               .softness = values[REDDO2D_IK_SOFTNESS],
                               .alpha = alpha};
            const unsigned int both = pose_ik_two(pose, first, second, &ik);
            moved[first] = (unsigned char)both;
            moved[second] = (unsigned char)both;
        }
        return;
    }
    pose_transform_applied(pose, constraint_at, moved);
}
