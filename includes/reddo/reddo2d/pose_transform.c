// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_transform.c: the transform constraints of Spine 4.3, as TransformConstraint of its runtimes gives them, with a
// skeleton at a scale of 1. A constraint has maps from the properties of its target to those of its bones. It reads
// each property of the target in its parent or in the world, with an offset. A constraint with no map takes each
// property to itself.
//
// The value of a map goes to the bones by the mix of its property. It takes the place of the value of the bone, or with
// `relative` it goes onto that value. A relative scale multiplies the scale of the bone
#include "pose_internal.h"

// the degrees that stand between the axes of a bone with no shear
#define TRANSFORM_SQUARE 90.0f

// the maps of a constraint that gives none, by the places of REDDO2D_PROPERTY_*
#define TRANSFORM_SELF(property_) {.from = (property_), .to = (property_), .max = 1.0f, .scale = 1.0f}
static const Reddo2dTransformMap s_selves[REDDO2D_PROPERTIES] = {
    TRANSFORM_SELF(REDDO2D_PROPERTY_ROTATE),  TRANSFORM_SELF(REDDO2D_PROPERTY_X),
    TRANSFORM_SELF(REDDO2D_PROPERTY_Y),       TRANSFORM_SELF(REDDO2D_PROPERTY_SCALE_X),
    TRANSFORM_SELF(REDDO2D_PROPERTY_SCALE_Y), TRANSFORM_SELF(REDDO2D_PROPERTY_SHEAR_Y)};
_Static_assert((REDDO2D_TRANSFORM_SHEAR_Y == (REDDO2D_TRANSFORM_ROTATION + REDDO2D_PROPERTY_SHEAR_Y)) &&
                   (REDDO2D_TRANSFORM_MIX_SHEAR_Y == (REDDO2D_TRANSFORM_MIX_ROTATE + REDDO2D_PROPERTY_SHEAR_Y)),
               "pose_transform.c: the offsets and the mixes stand in the order of the properties");

// the offsets of a read with none
static const float s_no_offsets[REDDO2D_PROPERTIES];

// a turn in radians from -2 pi to 2 pi brought into -pi to pi
static float transform_wrapped(float radians)
{
    const float half = (float)ARITH_PI;
    const float over = (radians > half) ? (-2.0f * half) : 0.0f;
    const float under = (radians < -half) ? (2.0f * half) : 0.0f;
    return radians + over + under;
}

float pose_property(const Reddo2dPoseBone *bone, unsigned int property, int local, const float *offsets)
{
    const float *const adds = (offsets != EMBED_NULL) ? offsets : s_no_offsets;
    if (local)
    {
        const Reddo2dPoseValues *const value = &bone->applied;
        const float locals[REDDO2D_PROPERTIES] = {[REDDO2D_PROPERTY_ROTATE] = value->rotation,
                                                  [REDDO2D_PROPERTY_X] = value->x,
                                                  [REDDO2D_PROPERTY_Y] = value->y,
                                                  [REDDO2D_PROPERTY_SCALE_X] = value->scale_x,
                                                  [REDDO2D_PROPERTY_SCALE_Y] = value->scale_y,
                                                  [REDDO2D_PROPERTY_SHEAR_Y] = value->shear_y};
        return locals[property] + adds[property];
    }
    // a bone with a mirror turns the other way, and so its offset does too
    const int mirrored = ((bone->a * bone->d) - (bone->b * bone->c)) <= 0.0f;
    const float add_turn = adds[REDDO2D_PROPERTY_ROTATE];
    const float turn = (arith_atan2_f32(bone->c, bone->a) * POSE_DEGREES) + (mirrored ? -add_turn : add_turn);
    // Spine puts y up, and its turn from 0 to 360 is a turn from 0 down to -360 here. Its shear is the turn of the y
    // axis less that of the x axis, both of them with y up
    const float shear =
        TRANSFORM_SQUARE - ((arith_atan2_f32(bone->d, -bone->b) - arith_atan2_f32(-bone->c, bone->a)) * POSE_DEGREES);
    const float add_x = adds[REDDO2D_PROPERTY_X];
    const float add_y = adds[REDDO2D_PROPERTY_Y];
    const float worlds[REDDO2D_PROPERTIES] = {
        [REDDO2D_PROPERTY_ROTATE] = (turn > 0.0f) ? (turn - 360.0f) : turn,
        [REDDO2D_PROPERTY_X] = (add_x * bone->a) + (add_y * bone->b) + bone->world_x,
        [REDDO2D_PROPERTY_Y] = (add_x * bone->c) + (add_y * bone->d) + bone->world_y,
        [REDDO2D_PROPERTY_SCALE_X] = arith_hypot_f32(bone->a, bone->c) + adds[REDDO2D_PROPERTY_SCALE_X],
        [REDDO2D_PROPERTY_SCALE_Y] = arith_hypot_f32(bone->b, bone->d) + adds[REDDO2D_PROPERTY_SCALE_Y],
        [REDDO2D_PROPERTY_SHEAR_Y] = shear + adds[REDDO2D_PROPERTY_SHEAR_Y]};
    return worlds[property];
}

// The value `value` of the property `property` put on the values `bone` of a bone in its parent, by its mix. With
// `adds` 1 it goes onto the value there. A scale of 0 stays where nothing goes onto it
static void transform_local_put(Reddo2dPoseValues *bone, unsigned int property, float value, float mix, int adds)
{
    float *const values[REDDO2D_PROPERTIES] = {[REDDO2D_PROPERTY_ROTATE] = &bone->rotation,
                                               [REDDO2D_PROPERTY_X] = &bone->x,
                                               [REDDO2D_PROPERTY_Y] = &bone->y,
                                               [REDDO2D_PROPERTY_SCALE_X] = &bone->scale_x,
                                               [REDDO2D_PROPERTY_SCALE_Y] = &bone->scale_y,
                                               [REDDO2D_PROPERTY_SHEAR_Y] = &bone->shear_y};
    float *const own = values[property];
    if ((property != REDDO2D_PROPERTY_SCALE_X) && (property != REDDO2D_PROPERTY_SCALE_Y))
    {
        *own += (adds ? value : (value - *own)) * mix;
        return;
    }
    const float moved = (*own != 0.0f) ? (*own + ((value - *own) * mix)) : 0.0f;
    *own = adds ? (*own * (1.0f + ((value - 1.0f) * mix))) : moved;
}

// the matrix of the bone `bone` turned by `radians`
static void transform_turned(Reddo2dPoseBone *bone, float radians)
{
    const float cos = arith_cos_f32(radians);
    const float sin = arith_sin_f32(radians);
    const PoseMatrix was = {.a = bone->a, .b = bone->b, .c = bone->c, .d = bone->d};
    bone->a = (cos * was.a) - (sin * was.c);
    bone->b = (cos * was.b) - (sin * was.d);
    bone->c = (sin * was.a) + (cos * was.c);
    bone->d = (sin * was.b) + (cos * was.d);
}

// The numbers `across` and `down` of an axis of a bone at the scale `value`, by the mix. With `adds` 1 the scale
// multiplies that of the axis. An axis with no length stays
static void transform_scaled(float *across, float *down, float value, float mix, int adds)
{
    const float length = arith_hypot_f32(*across, *down);
    const float moved = (length != 0.0f) ? (1.0f + (((value - length) * mix) / length)) : 1.0f;
    const float scale = adds ? (1.0f + ((value - 1.0f) * mix)) : moved;
    *across *= scale;
    *down *= scale;
}

// The value `value` of the property `property` put on the matrix and the place of the bone `bone` in the world, by its
// mix. With `adds` 1 it goes onto the value there
static void transform_world_put(Reddo2dPoseBone *bone, unsigned int property, float value, float mix, int adds)
{
    switch (property)
    {
    case REDDO2D_PROPERTY_ROTATE: {
        const float turn = (value * POSE_RADIANS) - (adds ? 0.0f : arith_atan2_f32(bone->c, bone->a));
        transform_turned(bone, transform_wrapped(turn) * mix);
        return;
    }
    case REDDO2D_PROPERTY_X:
        bone->world_x += (value - (adds ? 0.0f : bone->world_x)) * mix;
        return;
    case REDDO2D_PROPERTY_Y:
        bone->world_y += (value - (adds ? 0.0f : bone->world_y)) * mix;
        return;
    case REDDO2D_PROPERTY_SCALE_X:
        transform_scaled(&bone->a, &bone->c, value, mix, adds);
        return;
    case REDDO2D_PROPERTY_SCALE_Y:
        transform_scaled(&bone->b, &bone->d, value, mix, adds);
        return;
    default:
        break;
    }
    // a shear turns the y axis alone
    const float own = arith_atan2_f32(bone->d, bone->b);
    const float square = (value + TRANSFORM_SQUARE) * POSE_RADIANS;
    const float way =
        adds ? (value * POSE_RADIANS) : transform_wrapped(square - (own - arith_atan2_f32(bone->c, bone->a)));
    const float turn = own + (way * mix);
    const float length = arith_hypot_f32(bone->b, bone->d);
    bone->b = arith_cos_f32(turn) * length;
    bone->d = arith_sin_f32(turn) * length;
}

// the value that the map `map` gives its property where the property of the target is `value`
static float transform_mapped(const Reddo2dTransformMap *map, float value, int clamps)
{
    const float mapped = map->offset + ((value - map->from_offset) * map->scale);
    const float least = arith_min_f32(map->offset, map->max);
    const float most = arith_max_f32(map->offset, map->max);
    return clamps ? arith_min_f32(arith_max_f32(mapped, least), most) : mapped;
}

void pose_transform_applied(Reddo2dPose *pose, unsigned int constraint_at, unsigned char *moved)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[constraint_at];
    const float *const values = pose->constraint[constraint_at];
    const float *const offsets = &values[REDDO2D_TRANSFORM_ROTATION];
    const float *const mixes = &values[REDDO2D_TRANSFORM_MIX_ROTATE];
    float mixed = 0.0f;
    for (unsigned int property = 0u; property < REDDO2D_PROPERTIES; property += 1u)
    {
        mixed += arith_abs_f32(mixes[property]);
    }
    const int local = values[REDDO2D_TRANSFORM_LOCAL] != 0.0f;
    const int local_target = values[REDDO2D_TRANSFORM_LOCAL_TARGET] != 0.0f;
    const int adds = values[REDDO2D_TRANSFORM_RELATIVE] != 0.0f;
    const int clamps = values[REDDO2D_TRANSFORM_CLAMP] != 0.0f;
    const Reddo2dTransformMap *const maps = (constraint->maps != 0u) ? constraint->map : s_selves;
    const unsigned int count = (constraint->maps != 0u) ? constraint->maps : REDDO2D_PROPERTIES;
    const Reddo2dPoseBone *const target = &pose->bones[REDDO2D_SKELETON_INDEX(constraint->target)];
    for (unsigned int link = 0u; (mixed != 0.0f) && (link < constraint->links); link += 1u)
    {
        const unsigned int bone_at = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
        Reddo2dPoseBone *const bone = &pose->bones[bone_at];
        Reddo2dPoseValues own = bone->applied;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const Reddo2dTransformMap *const map = &maps[at];
            const float mix = mixes[map->to];
            if (mix == 0.0f)
            {
                continue;
            }
            const float value = transform_mapped(map, pose_property(target, map->from, local, offsets), clamps);
            if (local_target)
            {
                transform_local_put(&own, map->to, value, mix, adds);
            }
            else
            {
                transform_world_put(bone, map->to, value, mix, adds);
            }
        }
        if (local_target)
        {
            pose_bone_set(pose, bone_at, own);
        }
        else
        {
            pose->transforms += 1u;
            pose_bone_applied(pose, bone_at);
        }
        moved[bone_at] = 1u;
    }
}
