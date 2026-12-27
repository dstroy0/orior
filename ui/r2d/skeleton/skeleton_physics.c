// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_physics.c: the physics of the skeleton in the viewport. A step of the clock takes the moves of the bones
// since the step before, and the springs of the constraints follow them. Between two steps, each pose takes the offsets
// of the last one. The clock stops where nothing moves for half a second, and the next change starts it again.
//
// A fast forward plays the animation from the frame 0 through the fixed steps of the engine (pose_track.c). Thus a
// frame shows one pose for each way to it
#include "skeleton_physics.h"
#include "../../../includes/base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// the ticks with no move before the clock stops, and the milliseconds of a pause that counts as one step
#define PHYSICS_STILL 30u
#define PHYSICS_PAUSE_MS 100ULL
// the speeds of a spring that move nothing on show: pixels a second, and radians or a share a second
#define PHYSICS_STILL_MOVE 0.05f
#define PHYSICS_STILL_TURN 0.0005f
// the part of a second before a play where the reset keys at its start still count
#define PHYSICS_BEFORE 1.0e-6

unsigned int r2d_skeleton_physics_mode(const R2dSkeletonPhysicsCfg *args)
{
    const R2dSkeletonPhysics *const state = args->state_read;
    const int simulates = ((state->checks >> R2D_SKELETON_PHYSICS_SIMULATE) & 1u) != 0u;
    const int determined = ((state->checks >> R2D_SKELETON_PHYSICS_DETERMINISTIC) & 1u) != 0u;
    if (state->sprung == 0ULL)
    {
        return R2D_SKELETON_PHYSICS_NONE;
    }
    if (simulates && !(determined && args->animates))
    {
        return R2D_SKELETON_PHYSICS_CLOCK;
    }
    return args->animates ? R2D_SKELETON_PHYSICS_FORWARD : R2D_SKELETON_PHYSICS_NONE;
}

void r2d_skeleton_physics_rested(const R2dSkeletonPhysicsCfg *args)
{
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        Reddo2dPhysicsConstraint *const constraint = &args->physics->constraints[at];
        if ((args->constraint == REDDO2D_NONE) || (args->constraint == at))
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = constraint, .val = 0, .bytes = EMBED_SIZEOF(*constraint));
            constraint->reset = 1u;
        }
    }
    if (args->state != EMBED_NULL)
    {
        args->state->still = 0u;
        args->state->forwarded = -1.0;
    }
}

// each constraint of `state` at rest, and the play from here on
static void physics_cleared(R2dSkeletonPhysics *state)
{
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .state = state, .physics = &state->physics,
               .constraint = REDDO2D_NONE);
}

void r2d_skeleton_physics_followed(const R2dSkeletonPhysicsCfg *args)
{
    R2dSkeletonPhysics *const state = args->state;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned long long sprung = 0ULL;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const unsigned long long own = skeleton->constraints[at].kind == REDDO2D_CONSTRAINT_PHYSICS;
        sprung |= own << (at % 64u);
    }
    if ((sprung != state->sprung) || (skeleton->count.constraints != state->constraints))
    {
        physics_cleared(state);
    }
    state->sprung = sprung;
    state->constraints = skeleton->count.constraints;
}

void r2d_skeleton_physics_begun(const R2dSkeletonPhysicsCfg *args)
{
    args->state->passed = 0.0;
    args->state->moment = args->moment - PHYSICS_BEFORE;
}

int r2d_skeleton_physics_ticked(const R2dSkeletonPhysicsCfg *args)
{
    R2dSkeletonPhysics *const state = args->state;
    if ((state->still >= PHYSICS_STILL) || (args->now_ms < (state->last_ms + R2D_SKELETON_PHYSICS_STEP_MS)))
    {
        return 0;
    }
    const unsigned long long since = args->now_ms - state->last_ms;
    const unsigned long long step = (since > PHYSICS_PAUSE_MS) ? R2D_SKELETON_PHYSICS_STEP_MS : since;
    state->last_ms = args->now_ms;
    // a step is PHYSICS_PAUSE_MS at most, which a double holds whole
    state->time += (double)step / 1000.0;
    return 1;
}

unsigned long long r2d_skeleton_physics_deadline(const R2dSkeletonPhysicsCfg *args)
{
    const R2dSkeletonPhysics *const state = args->state_read;
    return (state->still < PHYSICS_STILL) ? (state->last_ms + R2D_SKELETON_PHYSICS_STEP_MS) : 0ULL;
}

int r2d_skeleton_physics_wants(const R2dSkeletonPhysicsCfg *args)
{
    const R2dSkeletonPhysics *const state = args->state_read;
    const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = &state->key, .other = args->key,
                                .bytes = EMBED_SIZEOF(state->key)) == 0;
    return !same || (state->mode != R2D_SKELETON_PHYSICS_FORWARD) || (state->forwarded != args->moment);
}

void r2d_skeleton_physics_forwarded(const R2dSkeletonPhysicsCfg *args)
{
    R2dSkeletonPhysics *const state = args->state;
    const Reddo2dSkeleton *const skeleton = args->setup_read->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->key->animation];
    // The play goes from the start of the animation to its end, then from 0 back to the start. A frame before the start
    // comes thus after the end, as in the bake
    const unsigned int loops = (args->moment < animation->start) ? 1u : 0u;
    const double round = (loops != 0u) ? animation->duration : 0.0;
    const double time = (args->moment + round) - animation->start;
    const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = &state->key, .other = args->key,
                                .bytes = EMBED_SIZEOF(state->key)) == 0;
    const int goes_on = same && (state->mode == R2D_SKELETON_PHYSICS_FORWARD) && (state->forwarded >= 0.0) &&
                        (state->track.loop == loops) && (state->track.track_time <= time);
    if (!goes_on)
    {
        EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = skeleton, .track = &state->track,
                   .animation = args->key->animation, .physics = &state->grid, .loop = loops);
    }
    (void)EMBED_CALL(reddo2d_track.forwarded, Reddo2dPoseCfg, .track = &state->track, .pose = args->pose,
                     .pose_read = args->setup_read, .physics = &state->grid, .physics_out = &state->physics,
                     .time = time, .stepped = args->key->stepped);
    state->key = *args->key;
    state->mode = R2D_SKELETON_PHYSICS_FORWARD;
    state->forwarded = args->moment;
}

// 1 where no spring of the constraints of `state` moves
static int physics_rests(const R2dSkeletonPhysics *state)
{
    int moves = 0;
    for (unsigned int at = 0u; at < state->constraints; at += 1u)
    {
        const Reddo2dPhysicsConstraint *const constraint = &state->physics.constraints[at];
        const float across =
            arith_max_f32(arith_abs_f32(constraint->x.velocity), arith_abs_f32(constraint->y.velocity));
        const float turns =
            arith_max_f32(arith_abs_f32(constraint->rotate.velocity), arith_abs_f32(constraint->scale.velocity));
        moves |= (across > PHYSICS_STILL_MOVE) | (turns > PHYSICS_STILL_TURN);
    }
    return !moves;
}

// a step of the clock of `state` for the pose of `args`, the pose on show
static void physics_stepped(const R2dSkeletonPhysicsCfg *args)
{
    R2dSkeletonPhysics *const state = args->state;
    if ((args->way > 0) && (args->moment != state->moment))
    {
        EMBED_CALL(reddo2d_track.resets, Reddo2dPoseCfg, .skeleton_read = args->pose->skeleton,
                   .animation = args->key->animation, .physics = &state->physics, .start = state->moment,
                   .stop = args->moment, .time = state->time);
    }
    state->moment = args->moment;
    state->stepped = state->time;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose, .physics = &state->physics,
               .physics_mode = REDDO2D_PHYSICS_UPDATE, .time = state->time);
    state->still = physics_rests(state) ? (state->still + 1u) : 0u;
    for (unsigned int at = 0u; at < state->constraints; at += 1u)
    {
        const int held = state->physics.constraints[at].limited != 0u;
        state->limit_end[at] = held ? (state->time + R2D_SKELETON_PHYSICS_LIMIT) : state->limit_end[at];
    }
}

int r2d_skeleton_physics_limited(const R2dSkeletonPhysicsCfg *args)
{
    const R2dSkeletonPhysics *const state = args->state_read;
    return (args->constraint < REDDO2D_CONSTRAINTS) && (state->mode == R2D_SKELETON_PHYSICS_CLOCK) &&
           (state->time < state->limit_end[args->constraint]);
}

unsigned long long r2d_skeleton_physics_failed(const R2dSkeletonPhysicsCfg *args)
{
    unsigned long long failed = 0ULL;
    for (unsigned int at = 0u; at < args->state_read->constraints; at += 1u)
    {
        // the record holds 1 or 0
        failed |= (unsigned long long)args->state_read->physics.constraints[at].failed << (at % 64u);
    }
    return failed & args->state_read->sprung;
}

void r2d_skeleton_physics_posed(const R2dSkeletonPhysicsCfg *args)
{
    R2dSkeletonPhysics *const state = args->state;
    if (args->mode == R2D_SKELETON_PHYSICS_NONE)
    {
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose);
        return;
    }
    if (args->mode != state->mode)
    {
        physics_cleared(state);
        state->mode = args->mode;
    }
    const int clocks = state->shows && (args->mode == R2D_SKELETON_PHYSICS_CLOCK);
    if (clocks && (args->way != 0))
    {
        state->time += (args->passed > state->passed) ? (args->passed - state->passed) : 0.0;
        state->passed = args->passed;
    }
    if (clocks && (state->time > state->stepped))
    {
        physics_stepped(args);
        return;
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose, .physics = &state->physics,
               .physics_mode = REDDO2D_PHYSICS_POSE);
}
