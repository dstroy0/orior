// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_track.c: the play of one animation, as a track entry of AnimationState of Spine plays it. The play starts at the
// time of the animation that the caller or the file gives, and the physics comes to rest there. Each step moves the
// time of the play on, and poses the skeleton at the time of the animation that matches it.
//
// The time of the play only grows, and the physics steps by it. The time of the animation goes from the start to the
// end, then from 0 back to the start for a loop. A reset key brings its constraint to rest where a step passes it, as
// PhysicsConstraintResetTimeline of Spine fires
#include "memoria_operor/memoria_operor.h"
#include "pose_internal.h"

void reddo2d_track_begun(const Reddo2dPoseCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dTrackEntry *const track = args->track;
    track->animation = args->animation;
    track->start = (args->start_given != 0u) ? args->start : skeleton->animations[args->animation].start;
    track->track_time = 0.0;
    track->last = track->start;
    track->loop = args->loop;
    if (args->physics == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        pose_physics_reset(&args->physics->constraints[at], 0.0);
    }
}

// whether the time `time` lies in the times that a step from `last` to `now` passes, where a loop wraps past the end
static int track_passed(double time, double last, double now)
{
    return (now >= last) ? ((time > last) && (time <= now)) : ((time > last) || (time <= now));
}

double reddo2d_track_stepped(const Reddo2dPoseCfg *args)
{
    Reddo2dTrackEntry *const track = args->track;
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[track->animation];
    track->track_time = (args->time > track->track_time) ? args->time : track->track_time;
    const double ahead = track->start + track->track_time;
    const int wraps = (track->loop != 0u) && (animation->duration > 0.0);
    const double time = wraps ? arith_remainder(ahead, animation->duration)
                              : ((ahead < animation->duration) ? ahead : animation->duration);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->pose, .src = args->pose_read, .bytes = sizeof(Reddo2dPose));
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = args->pose,
               .animation = track->animation, .time = time);
    for (unsigned int at = 0u; (args->physics != NULL) && (at < animation->keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        if ((key->timeline == REDDO2D_TIMELINE_RESET) && track_passed(key->time, track->last, time))
        {
            pose_physics_reset(&args->physics->constraints[REDDO2D_SKELETON_INDEX(key->target)], track->track_time);
        }
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose, .physics = args->physics,
               .physics_mode = REDDO2D_PHYSICS_UPDATE, .time = track->track_time);
    track->last = time;
    return time;
}
