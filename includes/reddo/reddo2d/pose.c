// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose.c: the setup of a pose, its world, and the matrix of each bone. The matrix of a bone follows
// Bone.updateWorldTransform of the runtimes of Spine, and its applied values follow Bone.updateAppliedTransform. The
// skeleton is at a scale of 1. The world takes each matrix in the order of the bones, and a parent comes before its
// child. Then each constraint applies, and each bone under a bone that it moved takes its matrix again
#include "constraint_order.h"
#include "memoria_operor/memoria_operor.h"
#include "pose_internal.h"

// the least scale that the matrix of a bone divides by
#define POSE_SMALL 0.0001f
// the least change of a value that a constraint made, over the noise of its way through a matrix
#define POSE_CHANGE 0.001f

// the color of 0xRRGGBBAA as red, green, blue and alpha from 0 to 1, into `channels`, `count` of them
static void pose_color(double packed, float *channels, unsigned int count)
{
    // a color is 32 bits, which the read holds, and a dark color sits in the low 24
    const unsigned int bits = (unsigned int)packed << ((count == 3u) ? 8u : 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        channels[at] = (float)((bits >> (24u - (8u * at))) & 0xffu) / 255.0f;
    }
}

unsigned int pose_attachment_found(const Reddo2dPose *pose, unsigned int slot, const char *name)
{
    if (name[0] == '\0')
    {
        return REDDO2D_NONE;
    }
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < pose->skins_count); at += 1u)
    {
        found = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                           .skin = pose->skins[at], .slot = slot, .name = name);
    }
    const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = "default", .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    if ((found == REDDO2D_NONE) && (place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_SKIN))
    {
        found = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                           .skin = REDDO2D_SKELETON_INDEX(place), .slot = slot, .name = name);
    }
    return found;
}

void reddo2d_pose_setup(const Reddo2dPoseCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dPose *const pose = args->pose;
    pose->skeleton = skeleton;
    pose->skin = args->skin;
    pose->skins_count = pose_skins_put(args, pose->skins);
    pose->x = args->x;
    pose->y = args->y;
    pose->physics = EMBED_NULL;
    pose->physics_mode = REDDO2D_PHYSICS_NONE;
    pose->time = 0.0;
    pose->slid = 0u;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const double *const value = skeleton->bones[at].value;
        // the values of a bone are far inside the range of a float, and its inherit is a code below 5
        pose->bones[at].local = (Reddo2dPoseValues){.x = (float)value[REDDO2D_BONE_X],
                                                    .y = (float)value[REDDO2D_BONE_Y],
                                                    .rotation = (float)value[REDDO2D_BONE_ROTATION],
                                                    .scale_x = (float)value[REDDO2D_BONE_SCALE_X],
                                                    .scale_y = (float)value[REDDO2D_BONE_SCALE_Y],
                                                    .shear_x = (float)value[REDDO2D_BONE_SHEAR_X],
                                                    .shear_y = (float)value[REDDO2D_BONE_SHEAR_Y],
                                                    .length = (float)value[REDDO2D_BONE_LENGTH],
                                                    .inherit = (unsigned int)value[REDDO2D_BONE_INHERIT]};
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        Reddo2dPoseSlot *const put = &pose->slots[at];
        pose_color(slot->value[REDDO2D_SLOT_COLOR], put->color, 4u);
        pose_color(slot->value[REDDO2D_SLOT_DARK], put->dark, 3u);
        put->has_dark = ((slot->given & (1u << REDDO2D_SLOT_DARK)) != 0u) ? 1u : 0u;
        put->attachment = pose_attachment_found(pose, at, slot->attachment);
        put->deform_key = REDDO2D_NONE;
        put->deform_share = 0.0f;
        put->numbers = EMBED_NULL;
        put->sequence = REDDO2D_NONE;
        pose->order[at] = at;
    }

    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int value = 0u; value < REDDO2D_CONSTRAINT_VALUES; value += 1u)
        {
            // the values of a constraint are far inside the range of a float
            pose->constraint[at][value] = (float)skeleton->constraints[at].value[value];
        }
    }
    constraint_order_read(skeleton, pose->constraints);
    pose_skin_activated(pose, args->every_bone != 0u);
}

// The four numbers of the local matrix of a turn of x and a turn of y in degrees, each at its scale
static PoseMatrix pose_local(float rotation_x, float rotation_y, float scale_x, float scale_y)
{
    return (PoseMatrix){.a = pose_cos(rotation_x) * scale_x,
                        .b = pose_cos(rotation_y) * scale_y,
                        .c = pose_sin(rotation_x) * scale_x,
                        .d = pose_sin(rotation_y) * scale_y};
}

// The product of the matrix `left` and the matrix `right`, into the bone `bone`
static void pose_product(Reddo2dPoseBone *bone, PoseMatrix left, PoseMatrix right)
{
    bone->a = (left.a * right.a) + (left.b * right.c);
    bone->b = (left.a * right.b) + (left.b * right.d);
    bone->c = (left.c * right.a) + (left.d * right.c);
    bone->d = (left.c * right.b) + (left.d * right.d);
}

// The matrix of the parent `parent` with its scale taken out along the turn `rotation`, as a bone of the inherit
// noScale or noScaleOrReflection reads it. A bone of noScale keeps the reflection of the parent
static PoseMatrix pose_unscaled(PoseMatrix parent, float rotation, unsigned int inherit)
{
    const float cos = pose_cos(rotation);
    const float sin = pose_sin(rotation);
    float za = (parent.a * cos) + (parent.b * sin);
    float zc = (parent.c * cos) + (parent.d * sin);
    float scale = arith_hypot_f32(za, zc);
    scale = (scale > 0.00001f) ? (1.0f / scale) : scale;
    za *= scale;
    zc *= scale;
    scale = arith_hypot_f32(za, zc);
    const int reflected = ((parent.a * parent.d) - (parent.b * parent.c)) < 0.0f;
    scale = ((inherit == REDDO2D_INHERIT_NO_SCALE) && reflected) ? -scale : scale;
    const float turn = (float)(ARITH_PI / 2.0) + arith_atan2_f32(zc, za);
    return (PoseMatrix){.a = za, .b = arith_cos_f32(turn) * scale, .c = zc, .d = arith_sin_f32(turn) * scale};
}

void pose_bone_world(Reddo2dPose *pose, unsigned int bone_at)
{
    Reddo2dPoseBone *const bone = &pose->bones[bone_at];
    pose->transforms += 1u;
    const Reddo2dPoseValues *const value = &bone->applied;
    const PoseMatrix parent = pose_parent(pose, bone_at);
    const PoseMatrix local = pose_local(value->rotation + value->shear_x, value->rotation + 90.0f + value->shear_y,
                                        value->scale_x, value->scale_y);
    bone->world_x = (parent.a * value->x) + (parent.b * value->y) + parent.x;
    bone->world_y = (parent.c * value->x) + (parent.d * value->y) + parent.y;
    if ((pose->skeleton->bones[bone_at].parent == REDDO2D_NONE) || (value->inherit == REDDO2D_INHERIT_ONLY_TRANSLATION))
    {
        bone->a = local.a;
        bone->b = local.b;
        bone->c = local.c;
        bone->d = local.d;
    }
    else if (value->inherit == REDDO2D_INHERIT_NORMAL)
    {
        pose_product(bone, parent, local);
    }
    else if (value->inherit == REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION)
    {
        PoseMatrix turned = parent;
        float scale = (parent.a * parent.a) + (parent.c * parent.c);
        float turn = 0.0f;
        if (scale > POSE_SMALL)
        {
            scale = arith_abs_f32((parent.a * parent.d) - (parent.b * parent.c)) / scale;
            turned.b = parent.c * scale;
            turned.d = parent.a * scale;
            turn = arith_atan2_f32(parent.c, parent.a) * POSE_DEGREES;
        }
        else
        {
            turned.a = 0.0f;
            turned.c = 0.0f;
            turn = 90.0f - (arith_atan2_f32(parent.d, parent.b) * POSE_DEGREES);
        }
        turned.b = -turned.b;
        pose_product(bone, turned,
                     pose_local(value->rotation + value->shear_x - turn,
                                value->rotation + value->shear_y - turn + 90.0f, value->scale_x, value->scale_y));
    }
    else
    {
        pose_product(bone, pose_unscaled(parent, value->rotation, value->inherit),
                     pose_local(value->shear_x, 90.0f + value->shear_y, value->scale_x, value->scale_y));
    }
}

// The inverse of the parent `parent` as a bone of the values `value` reads it, as Bone.updateAppliedTransform takes
// it. A bone of noRotationOrReflection changes the first row of the inverse alone, as the runtimes do
static PoseMatrix pose_parent_inverse(PoseMatrix parent, const Reddo2dPoseValues *value)
{
    float whole = 1.0f / ((parent.a * parent.d) - (parent.b * parent.c));
    PoseMatrix inverse = {.a = parent.d * whole, .b = parent.b * whole, .c = parent.c * whole, .d = parent.a * whole};
    if (value->inherit == REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION)
    {
        const float scale = arith_abs_f32((parent.a * parent.d) - (parent.b * parent.c)) /
                            ((parent.a * parent.a) + (parent.c * parent.c));
        const float pb = -parent.c * scale;
        const float pd = parent.a * scale;
        whole = 1.0f / ((parent.a * pd) - (pb * parent.c));
        inverse.a = pd * whole;
        inverse.b = pb * whole;
    }
    else if ((value->inherit == REDDO2D_INHERIT_NO_SCALE) || (value->inherit == REDDO2D_INHERIT_NO_SCALE_OR_REFLECTION))
    {
        const PoseMatrix unscaled = pose_unscaled(parent, value->rotation, value->inherit);
        whole = 1.0f / ((unscaled.a * unscaled.d) - (unscaled.b * unscaled.c));
        inverse = (PoseMatrix){
            .a = unscaled.d * whole, .b = unscaled.b * whole, .c = unscaled.c * whole, .d = unscaled.a * whole};
    }
    return inverse;
}

void pose_bone_applied(Reddo2dPose *pose, unsigned int bone_at)
{
    const Reddo2dPoseBone *const bone = &pose->bones[bone_at];
    const PoseMatrix world = {
        .a = bone->a, .b = bone->b, .c = bone->c, .d = bone->d, .x = bone->world_x, .y = bone->world_y};
    pose_values_found(pose_parent(pose, bone_at), world, pose->skeleton->bones[bone_at].parent == REDDO2D_NONE,
                      &pose->bones[bone_at].applied);
}

void pose_values_found(PoseMatrix parent, PoseMatrix bone, int root, Reddo2dPoseValues *value)
{
    if (root)
    {
        value->x = bone.x - parent.x;
        value->y = bone.y - parent.y;
        value->rotation = arith_atan2_f32(bone.c, bone.a) * POSE_DEGREES;
        value->scale_x = arith_hypot_f32(bone.a, bone.c);
        value->scale_y = arith_hypot_f32(bone.b, bone.d);
        value->shear_x = 0.0f;
        value->shear_y = arith_atan2_f32((bone.a * bone.b) + (bone.c * bone.d), (bone.a * bone.d) - (bone.b * bone.c)) *
                         POSE_DEGREES;
        return;
    }
    const float whole = 1.0f / ((parent.a * parent.d) - (parent.b * parent.c));
    const float across = bone.x - parent.x;
    const float down = bone.y - parent.y;
    value->x = ((across * parent.d) - (down * parent.b)) * whole;
    value->y = ((down * parent.a) - (across * parent.c)) * whole;
    PoseMatrix relative = {.a = bone.a, .b = bone.b, .c = bone.c, .d = bone.d};
    if (value->inherit != REDDO2D_INHERIT_ONLY_TRANSLATION)
    {
        const PoseMatrix inverse = pose_parent_inverse(parent, value);
        relative = (PoseMatrix){.a = (inverse.a * bone.a) - (inverse.b * bone.c),
                                .b = (inverse.a * bone.b) - (inverse.b * bone.d),
                                .c = (inverse.d * bone.c) - (inverse.c * bone.a),
                                .d = (inverse.d * bone.d) - (inverse.c * bone.b)};
    }
    value->shear_x = 0.0f;
    value->scale_x = arith_hypot_f32(relative.a, relative.c);
    if (value->scale_x > POSE_SMALL)
    {
        const float determinant = (relative.a * relative.d) - (relative.b * relative.c);
        value->scale_y = determinant / value->scale_x;
        value->shear_y =
            -arith_atan2_f32((relative.a * relative.b) + (relative.c * relative.d), determinant) * POSE_DEGREES;
        value->rotation = arith_atan2_f32(relative.c, relative.a) * POSE_DEGREES;
        return;
    }
    value->scale_x = 0.0f;
    value->scale_y = arith_hypot_f32(relative.b, relative.d);
    value->shear_y = 0.0f;
    value->rotation = 90.0f - (arith_atan2_f32(relative.d, relative.b) * POSE_DEGREES);
}

// the turn from `from` to `to` in degrees, from -180 to 180
static float pose_turn(float from, float to)
{
    const float turn = to - from;
    return turn - (360.0f * arith_round_f32(turn / 360.0f));
}

// the value `value` with the change from `from` to `to`, and `value` itself for a change below the places of a float
static float pose_added(float value, float change)
{
    return (arith_abs_f32(change) > POSE_CHANGE) ? (value + change) : value;
}

// the scale `value` by the share from `from` to `to`, and `value` itself for no change and for no size
static float pose_scaled(float value, float from, float to)
{
    const int changes = (arith_abs_f32(to - from) > POSE_CHANGE) && (arith_abs_f32(from) > POSE_SMALL);
    return changes ? (value * (to / from)) : value;
}

// The length of the axis Y of the values `value`, as a matrix gave them. That gives the height across the axis X for a
// bone with a parent, and a shear makes the axis longer than its height
static float pose_long(const Reddo2dPoseValues *value, int root)
{
    const float across = arith_cos_f32(value->shear_y / POSE_DEGREES);
    return (root || (arith_abs_f32(across) < POSE_SMALL)) ? value->scale_y : (value->scale_y / across);
}

void reddo2d_pose_constrained(const Reddo2dPoseCfg *args)
{
    Reddo2dPose *const pose = args->pose;
    Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    const int root = pose->skeleton->bones[args->bone].parent == REDDO2D_NONE;
    const Reddo2dPoseBone world = *bone;
    // the matrix with no constraint, against the same parent, goes back to values as the matrix of the world does
    bone->applied = bone->local;
    pose_bone_world(pose, args->bone);
    bone->applied = bone->local;
    pose_bone_applied(pose, args->bone);
    const Reddo2dPoseValues before = bone->applied;
    *bone = world;
    bone->applied = bone->local;
    pose_bone_applied(pose, args->bone);
    const Reddo2dPoseValues after = bone->applied;
    *bone = world;
    Reddo2dPoseValues values = bone->local;
    values.x = pose_added(values.x, after.x - before.x);
    values.y = pose_added(values.y, after.y - before.y);
    values.rotation = pose_added(values.rotation, pose_turn(before.rotation, after.rotation));
    values.scale_x = pose_scaled(values.scale_x, before.scale_x, after.scale_x);
    values.scale_y = pose_scaled(values.scale_y, pose_long(&before, root), pose_long(&after, root));
    values.shear_y = pose_added(values.shear_y, pose_turn(before.shear_y, after.shear_y));
    *args->values_out = values;
}

void reddo2d_pose_world(const Reddo2dPoseCfg *args)
{
    Reddo2dPose *const pose = args->pose;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    pose->physics = args->physics;
    pose->physics_mode = (args->physics == EMBED_NULL) ? REDDO2D_PHYSICS_NONE : args->physics_mode;
    pose->time = args->time;
    pose->transforms = 0u;
    pose_slid_undone(pose);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        pose->bones[at].applied = pose->bones[at].local;
        pose_bone_world(pose, at);
    }
    unsigned char moved[REDDO2D_BONES];
    unsigned char under[REDDO2D_BONES];
    for (unsigned int each = 0u; each < skeleton->count.constraints; each += 1u)
    {
        if (!pose_bit(pose->constraints_active, pose->constraints[each]))
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = moved, .val = 0, .bytes = skeleton->count.bones);
        pose_constraint_applied(pose, pose->constraints[each], moved);
        for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
        {
            const unsigned int parent = skeleton->bones[at].parent;
            const int below = (parent != REDDO2D_NONE) && ((under[parent] != 0u) || (moved[parent] != 0u));
            under[at] = below ? 1u : 0u;
            if (below && (moved[at] == 0u))
            {
                pose_bone_world(pose, at);
            }
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        Reddo2dPoseSlot *const slot = &pose->slots[at];
        slot->attachment = pose_bit(pose->bones_active, skeleton->slots[at].bone) ? slot->attachment : REDDO2D_NONE;
    }
}

// the place across a cubic from 0 to 1 at `t`, with its two inner points at `one` and `two`
static float pose_cubic(float one, float two, float t)
{
    const float back = 1.0f - t;
    return (3.0f * back * back * t * one) + (3.0f * back * t * t * two) + (t * t * t);
}

float reddo2d_pose_curved(const Reddo2dPoseCfg *args)
{
    const Reddo2dKey *const key = args->key_read;
    // a curve of its own comes before the curve of its `time`, and each value of a bezier of its own takes its curve
    const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
    if (curve == REDDO2D_CURVE_STEPPED)
    {
        return 0.0f;
    }
    if ((curve == REDDO2D_CURVE_LINEAR) || (key->owned != 0u))
    {
        return args->percent;
    }
    // the x of the curve rises from 0 to 1, and each step halves the range of the t of the percent across it
    float low = 0.0f;
    float high = 1.0f;
    for (unsigned int step = 0u; step < 24u; step += 1u)
    {
        const float middle = (low + high) * 0.5f;
        const int below = pose_cubic(key->bezier[0], key->bezier[2], middle) < args->percent;
        low = below ? middle : low;
        high = below ? high : middle;
    }
    return pose_cubic(key->bezier[1], key->bezier[3], (low + high) * 0.5f);
}

float reddo2d_pose_bezier(const Reddo2dPoseCfg *args)
{
    const float *const handles = args->handles_read;
    const double span = args->stop - args->start;
    if (span <= 0.0)
    {
        return args->from;
    }
    // The handles go to the frame of the step: the time from 0 to 1 and the value from 0 at `from`. The span of a step
    // and its handles lie far inside the range of a float
    const float one = (float)(((double)handles[0] - args->start) / span);
    const float two = (float)(((double)handles[2] - args->start) / span);
    const float percent = (float)((args->time - args->start) / span);
    float low = 0.0f;
    float high = 1.0f;
    for (unsigned int step = 0u; step < 24u; step += 1u)
    {
        const float middle = (low + high) * 0.5f;
        const int below = pose_cubic(one, two, middle) < percent;
        low = below ? middle : low;
        high = below ? high : middle;
    }
    const float along = (low + high) * 0.5f;
    const float back = 1.0f - along;
    return (back * back * back * args->from) + (3.0f * back * back * along * handles[1]) +
           (3.0f * back * along * along * handles[3]) + (along * along * along * args->to);
}
