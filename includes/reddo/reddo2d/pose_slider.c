// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_slider.c: the slider constraints of Spine 4.3. A slider applies an animation in the order of the constraints, on
// the pose that the constraints before it made. Its time is a value that a key can change. A slider with a bone takes
// the time from one property of that bone.
//
// The keys mix from the pose to their values by the mix of the slider, or an additive slider adds their change. A bone
// takes them in its applied values. Then each bone under a bone that moved takes its matrix again. The attachment, the
// deform, the sequence and the draw order of a key go in steps, at each mix above 0
#include "memoria_operor/memoria_operor.h"
#include "pose_internal.h"

// the degrees that stand between the axes of a bone with no shear
#define SLIDER_SQUARE 90.0f

void pose_slid_undone(Reddo2dPose *pose)
{
    if (pose->slid == 0u)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->slots, .src = pose->unslid.slots, .bytes = sizeof(pose->slots));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->order, .src = pose->unslid.order, .bytes = sizeof(pose->order));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->constraint, .src = pose->unslid.constraint,
               .bytes = sizeof(pose->constraint));
    pose->slid = 0u;
}

// the tables that a slider can change kept, before the first slider of a world
static void slider_kept(Reddo2dPose *pose)
{
    if (pose->slid != 0u)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->unslid.slots, .src = pose->slots, .bytes = sizeof(pose->slots));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->unslid.order, .src = pose->order, .bytes = sizeof(pose->order));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->unslid.constraint, .src = pose->constraint,
               .bytes = sizeof(pose->constraint));
    pose->slid = 1u;
}

// The property `property` of the bone `bone` in its parent
static float slider_local(const Reddo2dPoseBone *bone, unsigned int property)
{
    const Reddo2dPoseValues *const value = &bone->applied;
    const float values[] = {[REDDO2D_PROPERTY_ROTATE] = value->rotation,
                            [REDDO2D_PROPERTY_X] = value->x,
                            [REDDO2D_PROPERTY_Y] = value->y,
                            [REDDO2D_PROPERTY_SCALE_X] = value->scale_x,
                            [REDDO2D_PROPERTY_SCALE_Y] = value->scale_y,
                            [REDDO2D_PROPERTY_SHEAR_Y] = value->shear_y};
    return values[property];
}

// The property `property` of the bone `bone` in the world. A turn goes from 0 down to -360 degrees. That is the range
// of Spine from 0 to 360, as Spine turns the other way
static float slider_world(const Reddo2dPoseBone *bone, unsigned int property)
{
    const float turn = arith_atan2_f32(bone->c, bone->a) * POSE_DEGREES;
    const float turn_y = arith_atan2_f32(bone->d, bone->b) * POSE_DEGREES;
    const float values[] = {[REDDO2D_PROPERTY_ROTATE] = (turn > 0.0f) ? (turn - 360.0f) : turn,
                            [REDDO2D_PROPERTY_X] = bone->world_x,
                            [REDDO2D_PROPERTY_Y] = bone->world_y,
                            [REDDO2D_PROPERTY_SCALE_X] = arith_hypot_f32(bone->a, bone->c),
                            [REDDO2D_PROPERTY_SCALE_Y] = arith_hypot_f32(bone->b, bone->d),
                            [REDDO2D_PROPERTY_SHEAR_Y] = turn_y - turn - SLIDER_SQUARE};
    return values[property];
}

void pose_slider_applied(Reddo2dPose *pose, unsigned int constraint_at, unsigned char *moved)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dConstraint *const slider = &skeleton->constraints[constraint_at];
    const float *const values = pose->constraint[constraint_at];
    const unsigned int animation = REDDO2D_SKELETON_INDEX(slider->target);
    const double duration = skeleton->animations[animation].duration;
    if (values[REDDO2D_SLIDER_MIX] == 0.0f)
    {
        return;
    }
    double time = (double)values[REDDO2D_SLIDER_TIME];
    if (slider->links != 0u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[slider->first_link]);
        if (!pose_bit(pose->bones_active, bone))
        {
            return;
        }
        // the read gives a code of the words of `property`
        const unsigned int property = (unsigned int)slider->value[REDDO2D_SLIDER_PROPERTY];
        const float value = (slider->value[REDDO2D_SLIDER_LOCAL] != 0.0) ? slider_local(&pose->bones[bone], property)
                                                                         : slider_world(&pose->bones[bone], property);
        time = slider->value[REDDO2D_SLIDER_TO] +
               (((double)value - slider->value[REDDO2D_SLIDER_FROM]) * slider->value[REDDO2D_SLIDER_SCALE]);
        time = arith_max(time, (slider->value[REDDO2D_SLIDER_LOOP] != 0.0) ? time : 0.0);
    }
    if ((slider->value[REDDO2D_SLIDER_LOOP] != 0.0) && (duration > 0.0))
    {
        // a time before the start goes round from the end
        const double rest = arith_remainder(time, duration);
        time = (rest < 0.0) ? (rest + duration) : rest;
    }
    slider_kept(pose);
    const PoseMix mix = {.alpha = values[REDDO2D_SLIDER_MIX],
                         .adds = (slider->value[REDDO2D_SLIDER_ADDITIVE] != 0.0) ? 1u : 0u,
                         .moved = moved};
    pose_animation_put(&(Reddo2dPoseCfg){.pose = pose, .animation = animation, .time = time}, &mix);
    // a parent comes before its child, and thus one walk reaches each bone under a bone that moved
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        const int moves = (moved[at] != 0u) || ((parent != REDDO2D_NONE) && (moved[parent] != 0u));
        if (moves)
        {
            pose_bone_world(pose, at);
        }
        moved[at] = moves ? 1u : 0u;
    }
}
