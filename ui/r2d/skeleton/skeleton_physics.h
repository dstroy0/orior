// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_physics.h: the physics of the skeleton in the viewport, as Simulate and Deterministic of Spine give it. The
// caller keeps the record of its state, and the calls hold none (skeleton_physics.c).
//
// With Simulate, the physics steps on the clock of the display, in setup mode too. With Deterministic, or without
// Simulate, animate mode shows the physics of a play from the frame 0 to the frame on show. Setup mode without Simulate
// shows no physics
#ifndef R2D_SKELETON_PHYSICS_H
#define R2D_SKELETON_PHYSICS_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/pose.h"

typedef struct R2dSkeletonPhysicsCfg R2dSkeletonPhysicsCfg;

// the checks, each with its bit
#define R2D_SKELETON_PHYSICS_SIMULATE 0u
#define R2D_SKELETON_PHYSICS_DETERMINISTIC 1u
#define R2D_SKELETON_PHYSICS_CHECKS 2u

// how the viewport takes the physics: not at all, on the clock of the display, or from the frame 0
#define R2D_SKELETON_PHYSICS_NONE 0u
#define R2D_SKELETON_PHYSICS_CLOCK 1u
#define R2D_SKELETON_PHYSICS_FORWARD 2u

// the milliseconds between two steps of the display
#define R2D_SKELETON_PHYSICS_STEP_MS 12ULL
// the seconds that the label Limit shines after a move past the limit
#define R2D_SKELETON_PHYSICS_LIMIT 0.4

// What a fast forward belongs to: the puts of the file, the changes of the skins, the animation, and Stepped
typedef struct
{
    unsigned long long puts;
    unsigned long long skins;
    unsigned int animation;
    unsigned int stepped;
} R2dSkeletonPhysicsKey;

// The physics of the viewport. First come the bits of the checks, the count of the constraints of the skeleton, and a
// bit for each of its physics constraints. Then come the mode of the last pose, and the physics on show.
//
// A fast forward has its physics at its last step, its play, and what it belongs to. `forwarded` is the second of the
// animation on show, below 0 for none.
//
// The clock counts seconds in `time`, and `stepped` is its time at the last step. `passed` has the seconds of the play
// at that step, and `moment` the second of the animation there. The time of the last tick follows, then the ticks that
// moved nothing. `shows` is 1 while the pose on show takes its step.
//
// `limit_end` is the time of the clock where the label Limit of each constraint goes dark
typedef struct
{
    unsigned int checks;
    unsigned int constraints;
    unsigned long long sprung;
    unsigned int mode;
    Reddo2dPhysics physics;
    Reddo2dPhysics grid;
    Reddo2dTrackEntry track;
    R2dSkeletonPhysicsKey key;
    double forwarded;
    double time;
    double stepped;
    double passed;
    double moment;
    unsigned long long last_ms;
    unsigned int still;
    int shows;
    double limit_end[REDDO2D_CONSTRAINTS];
} R2dSkeletonPhysics;

// The constraints of `skeleton_read` taken into `state`. The physics comes to rest where they are other ones than
// before
void r2d_skeleton_physics_followed(const R2dSkeletonPhysicsCfg *args);
// How the viewport takes the physics, one of R2D_SKELETON_PHYSICS_*. `animates` is 1 in animate mode
unsigned int r2d_skeleton_physics_mode(const R2dSkeletonPhysicsCfg *args);
// The constraint `constraint` of `physics` at rest at its next step, or each constraint with REDDO2D_NONE. Where
// `state` is not EMBED_NULL, its clock goes on until the physics is still again
void r2d_skeleton_physics_rested(const R2dSkeletonPhysicsCfg *args);
// a play begun at the second `moment` of the animation. The physics goes on from the pose on show
void r2d_skeleton_physics_begun(const R2dSkeletonPhysicsCfg *args);
// A tick of the clock at the time `now_ms`. 1 where the pose on show takes a step
int r2d_skeleton_physics_ticked(const R2dSkeletonPhysicsCfg *args);
// the time of the next tick, 0 where the physics is still
unsigned long long r2d_skeleton_physics_deadline(const R2dSkeletonPhysicsCfg *args);
// 1 where the physics on show is not that of the second `moment` of the animation of `key`
int r2d_skeleton_physics_wants(const R2dSkeletonPhysicsCfg *args);
// The physics on show taken from a play of the animation of `key` up to its second `moment`. `setup_read` is the setup
// pose, and `pose` has room for a pose. A later second goes on from the one before, and an earlier one starts again
void r2d_skeleton_physics_forwarded(const R2dSkeletonPhysicsCfg *args);
// The world of `pose` with the physics on show, in the mode `mode`. The pose on show steps the clock first. While a
// play goes the way `way`, 1 or -1, its step is the time since `passed` of the step before. A play forward brings the
// constraint of each reset key that it passes to rest
void r2d_skeleton_physics_posed(const R2dSkeletonPhysicsCfg *args);
// 1 where the constraint `constraint` had a move past its limit a moment ago
int r2d_skeleton_physics_limited(const R2dSkeletonPhysicsCfg *args);
// a bit for each constraint with a spring that left the range of its numbers
unsigned long long r2d_skeleton_physics_failed(const R2dSkeletonPhysicsCfg *args);

struct R2dSkeletonPhysicsCfg
{
    R2dSkeletonPhysics *state;
    const R2dSkeletonPhysics *state_read;
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dPose *setup_read;
    Reddo2dPose *pose;
    Reddo2dPhysics *physics;
    const R2dSkeletonPhysicsKey *key;
    unsigned int constraint;
    unsigned int mode;
    int animates;
    int way;
    double passed;
    double moment;
    unsigned long long now_ms;
};

typedef struct
{
    void (*followed)(const R2dSkeletonPhysicsCfg *args);
    unsigned int (*mode)(const R2dSkeletonPhysicsCfg *args);
    void (*rested)(const R2dSkeletonPhysicsCfg *args);
    void (*begun)(const R2dSkeletonPhysicsCfg *args);
    int (*ticked)(const R2dSkeletonPhysicsCfg *args);
    unsigned long long (*deadline)(const R2dSkeletonPhysicsCfg *args);
    int (*wants)(const R2dSkeletonPhysicsCfg *args);
    void (*forwarded)(const R2dSkeletonPhysicsCfg *args);
    void (*posed)(const R2dSkeletonPhysicsCfg *args);
    int (*limited)(const R2dSkeletonPhysicsCfg *args);
    unsigned long long (*failed)(const R2dSkeletonPhysicsCfg *args);
} R2dSkeletonPhysicsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPhysicsNs, followed, mode, rested, begun, ticked, deadline, wants, forwarded, posed,
                   limited, failed);
EMBED_TABLE_STORAGE R2dSkeletonPhysicsNs r2d_skeleton_physics EMBED_UNUSED = {
    .followed = r2d_skeleton_physics_followed,
    .mode = r2d_skeleton_physics_mode,
    .rested = r2d_skeleton_physics_rested,
    .begun = r2d_skeleton_physics_begun,
    .ticked = r2d_skeleton_physics_ticked,
    .deadline = r2d_skeleton_physics_deadline,
    .wants = r2d_skeleton_physics_wants,
    .forwarded = r2d_skeleton_physics_forwarded,
    .posed = r2d_skeleton_physics_posed,
    .limited = r2d_skeleton_physics_limited,
    .failed = r2d_skeleton_physics_failed,
};

#endif
