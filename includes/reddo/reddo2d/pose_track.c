// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_track.c: the play of one animation, as a track entry of AnimationState of Spine plays it. The play starts at the
// time of the animation that the caller or the file gives, and the physics comes to rest there. Each step moves the
// time of the play on, and poses the skeleton at the time of the animation that matches it.
//
// The time of the play only grows, and the physics steps by it. The time of the animation goes from the start to the
// end, then from 0 back to the start for a loop. A reset key brings its constraint to rest where a step passes it, as
// PhysicsConstraintResetTimeline of Spine fires.
//
// A bake and an export move the play on a grid of steps, as Spine fast forwards its physics from the start. The time of
// a step comes from its count, and thus no error of a sum grows
#include "memoria_operor/memoria_operor.h"
#include "pose_internal.h"

// the most steps of a second of the fast forward, and the part of a second that the time of a step forgives
#define TRACK_RATE_MOST 1000.0
#define TRACK_FORGIVEN 1.0e-9

void reddo2d_track_begun(const Reddo2dPoseCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dTrackEntry *const track = args->track;
    track->animation = args->animation;
    track->start = (args->start_given != 0u) ? args->start : skeleton->animations[args->animation].start;
    track->track_time = 0.0;
    track->last = track->start;
    track->loop = args->loop;
    track->steps = 0u;
    if (args->physics == EMBED_NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        pose_physics_reset(&args->physics->constraints[at], 0.0);
    }
}

// Whether the key `key` comes after the timeline `timeline`, the target `target` and the time `time`. The keys of an
// animation go by timeline, then by target, then by time
static int track_after(const Reddo2dKey *key, unsigned int timeline, unsigned int target, double time)
{
    const int later_line = key->timeline > timeline;
    const int same_line = key->timeline == timeline;
    const int later_target = key->target > target;
    const int same_target = key->target == target;
    return later_line | (same_line & (later_target | (same_target & (key->time > time))));
}

// The first key from `low` up to `high` that comes after the timeline `timeline`, the target `target` and the time
// `time`, by a binary search of the sorted keys `keys`. The answer is `high` where no key comes after them
static unsigned int track_first_after(const Reddo2dKey *keys, unsigned int low, unsigned int high,
                                      unsigned int timeline, unsigned int target, double time)
{
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int after = track_after(&keys[middle], timeline, target, time);
        low = after ? low : (middle + 1u);
        high = after ? middle : high;
    }
    return low;
}

// The constraints of the reset keys that a step of `animation` passes, from the time `last` to the time `now`. Each
// comes to rest at the time `track_time` of the play. A step that wraps past the end passes the keys after `last` and
// the keys up to `now`. The reset keys of one constraint lie together in the order of their times
static void track_resets_passed(const Reddo2dSkeleton *skeleton, const Reddo2dAnimation *animation,
                                Reddo2dPhysics *physics, double last, double now, double track_time)
{
    const Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
    const double end = ARITH_F64_MAX;
    const unsigned int first =
        track_first_after(keys, 0u, animation->keys, REDDO2D_TIMELINE_RESET - 1u, REDDO2D_NONE, end);
    const unsigned int after =
        track_first_after(keys, first, animation->keys, REDDO2D_TIMELINE_RESET, REDDO2D_NONE, end);
    const int wraps = now < last;
    unsigned int run = first;
    while (run < after)
    {
        const unsigned int target = keys[run].target;
        const unsigned int run_end = track_first_after(keys, run, after, REDDO2D_TIMELINE_RESET, target, end);
        const unsigned int passed = track_first_after(keys, run, run_end, REDDO2D_TIMELINE_RESET, target, last);
        const int straight = (passed < run_end) && (keys[passed].time <= now);
        const int wrapped = (keys[run_end - 1u].time > last) || (keys[run].time <= now);
        if (wraps ? wrapped : straight)
        {
            // a reset with no name goes to each physics constraint
            const int every = REDDO2D_SKELETON_KIND(target) == REDDO2D_SKELETON_EVERY;
            const unsigned int from = every ? 0u : REDDO2D_SKELETON_INDEX(target);
            const unsigned int to = every ? skeleton->count.constraints : (from + 1u);
            for (unsigned int each = from; each < to; each += 1u)
            {
                if (skeleton->constraints[each].kind == REDDO2D_CONSTRAINT_PHYSICS)
                {
                    pose_physics_reset(&physics->constraints[each], track_time);
                }
            }
        }
        run = run_end;
    }
}

void reddo2d_track_resets(const Reddo2dPoseCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    track_resets_passed(skeleton, &skeleton->animations[args->animation], args->physics, args->start, args->stop,
                        args->time);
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->pose, .src = args->pose_read, .bytes = EMBED_SIZEOF(Reddo2dPose));
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = args->pose,
               .animation = track->animation, .time = time, .stepped = args->stepped);
    if (args->physics != EMBED_NULL)
    {
        track_resets_passed(skeleton, animation, args->physics, track->last, time, track->track_time);
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose, .physics = args->physics,
               .physics_mode = REDDO2D_PHYSICS_UPDATE, .time = track->track_time);
    track->last = time;
    return time;
}

// the highest FPS of the physics constraints of `skeleton`, and 0 where it has none
static double track_rate(const Reddo2dSkeleton *skeleton)
{
    double rate = 0.0;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const double own = constraint->value[REDDO2D_PHYSICS_FPS];
        rate = ((constraint->kind == REDDO2D_CONSTRAINT_PHYSICS) && (own > rate)) ? own : rate;
    }
    return (rate < TRACK_RATE_MOST) ? rate : TRACK_RATE_MOST;
}

double reddo2d_track_forwarded(const Reddo2dPoseCfg *args)
{
    Reddo2dTrackEntry *const track = args->track;
    const double rate = (args->physics != EMBED_NULL) ? track_rate(args->pose_read->skeleton) : 0.0;
    if (!(rate > 0.0))
    {
        const double plain = reddo2d_track_stepped(args);
        if ((args->physics != EMBED_NULL) && (args->physics_out != EMBED_NULL))
        {
            *args->physics_out = *args->physics;
        }
        return plain;
    }
    Reddo2dPoseCfg step = *args;
    const double last = args->time + TRACK_FORGIVEN;
    double time = track->last;
    int here = 0;
    step.time = (double)track->steps / rate;
    while (step.time <= last)
    {
        here = step.time >= (args->time - TRACK_FORGIVEN);
        time = reddo2d_track_stepped(&step);
        track->steps += 1u;
        step.time = (double)track->steps / rate;
    }
    Reddo2dPhysics physics = *args->physics;
    if (!here)
    {
        Reddo2dTrackEntry between = *track;
        step.physics = &physics;
        step.track = &between;
        step.time = args->time;
        time = reddo2d_track_stepped(&step);
    }
    if (args->physics_out != EMBED_NULL)
    {
        *args->physics_out = physics;
    }
    return time;
}
