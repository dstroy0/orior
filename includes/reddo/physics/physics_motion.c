// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_motion.c: one tick of the motion of the bodies of a world, as GameMaker moves its instances. The values are
// in 16.16, so that a tick gives the same places on each target. The friction of a body slows the length of its speed,
// through an integer root. The gravity, the move and the turn by the spin then add, eight bodies at a time where the
// target has vectors.
//
// The adds go in lanes without a sign, where C gives a wrap its value. A wrap past 32768 pixels then turns the place
// round
#include "embed_compiler_directives.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_internal.h"

#if EMBED_HAS_VECTOR_SIZE
#define MOTION_VECTOR 1
#else
#define MOTION_VECTOR 0
#endif

// the bodies of one vector of lanes
#define MOTION_LANES 8u

#if MOTION_VECTOR
// eight values of 32 bits without a sign
typedef embed_u32 MotionLanes EMBED_VECTOR(32);
#endif

// The friction of the body `at` taken off the length of its speed, as GameMaker takes it. A friction at or below 0
// takes nothing off, and the speed comes back whole. A speed of 0 divides by 1 and stays 0
static void motion_rubbed(PhysicsBodies *bodies, unsigned int at)
{
    const embed_i64 given = bodies->friction[at];
    const embed_i64 friction = given * (embed_i64)(given > 0);
    const embed_i64 across = bodies->hspeed[at];
    const embed_i64 down = bodies->vspeed[at];
    // each speed is below 2 to the power 30. Thus each square and their sum fit 62 bits
    const embed_i64 speed = (embed_i64)arith_root_whole((embed_u64)((across * across) + (down * down)));
    const embed_i64 slower = speed - friction;
    const embed_i64 left = slower * (embed_i64)(slower > 0);
    const embed_i64 divisor = speed + (embed_i64)(speed == 0);
    // a speed times a speed left is below 2 to the power 61, and the quotient fits the speed again
    bodies->hspeed[at] = (embed_i32)((across * left) / divisor);
    bodies->vspeed[at] = (embed_i32)((down * left) / divisor);
}

// `one` plus `other` with a wrap: the sum of the lanes without a sign, back in the lanes with a sign
static embed_i32 motion_sum(embed_i32 one, embed_i32 other)
{
    // the two forms of a value of 32 bits hold the same bits, and the cast back takes those bits
    return (embed_i32)((embed_u32)one + (embed_u32)other);
}

// the gravity, the move and the turn of the body `at`
static void motion_one(PhysicsBodies *bodies, unsigned int at)
{
    bodies->hspeed[at] = motion_sum(bodies->hspeed[at], bodies->gravity_x[at]);
    bodies->vspeed[at] = motion_sum(bodies->vspeed[at], bodies->gravity_y[at]);
    bodies->x[at] = motion_sum(bodies->x[at], bodies->hspeed[at]);
    bodies->y[at] = motion_sum(bodies->y[at], bodies->vspeed[at]);
    bodies->angle[at] = motion_sum(bodies->angle[at], bodies->spin[at]);
}

#if MOTION_VECTOR
// the eight lanes of the table `table` from the body `at`
static MotionLanes motion_lanes(const embed_i32 *table, unsigned int at)
{
    MotionLanes lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &lanes, .src = &table[at], .bytes = EMBED_SIZEOF(lanes));
    return lanes;
}

// the eight lanes `lanes` put back in the table `table` from the body `at`
static void motion_lanes_put(embed_i32 *table, unsigned int at, MotionLanes lanes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &table[at], .src = &lanes, .bytes = EMBED_SIZEOF(lanes));
}

// the gravity and the move of the eight bodies from `at`
static void motion_eight(PhysicsBodies *bodies, unsigned int at)
{
    const MotionLanes across = motion_lanes(bodies->hspeed, at) + motion_lanes(bodies->gravity_x, at);
    const MotionLanes down = motion_lanes(bodies->vspeed, at) + motion_lanes(bodies->gravity_y, at);
    motion_lanes_put(bodies->hspeed, at, across);
    motion_lanes_put(bodies->vspeed, at, down);
    motion_lanes_put(bodies->x, at, motion_lanes(bodies->x, at) + across);
    motion_lanes_put(bodies->y, at, motion_lanes(bodies->y, at) + down);
    motion_lanes_put(bodies->angle, at, motion_lanes(bodies->angle, at) + motion_lanes(bodies->spin, at));
}
#endif

void physics_motion_moved_scalar(const PhysicsCfg *args)
{
    PhysicsBodies *const bodies = args->bodies;
    for (unsigned int at = 0u; at < bodies->count; at += 1u)
    {
        motion_rubbed(bodies, at);
        motion_one(bodies, at);
    }
}

void physics_motion_moved(const PhysicsCfg *args)
{
    PhysicsBodies *const bodies = args->bodies;
    for (unsigned int at = 0u; at < bodies->count; at += 1u)
    {
        motion_rubbed(bodies, at);
    }
    unsigned int at = 0u;
#if MOTION_VECTOR
    for (; (at + MOTION_LANES) <= bodies->count; at += MOTION_LANES)
    {
        motion_eight(bodies, at);
    }
#endif
    for (; at < bodies->count; at += 1u)
    {
        motion_one(bodies, at);
    }
}

void physics_motion_pulled(const PhysicsCfg *args)
{
    const float turn = args->direction * (float)(ARITH_PI / 180.0);
    const float pull = args->gravity * (float)PHYSICS_ONE;
    // a gravity below 32768 pixels for each tick fits 16.16, and y goes down where the angle of GameMaker goes up
    args->pull_out[0] = (embed_i32)arith_round_f32(pull * arith_cos_f32(turn));
    args->pull_out[1] = (embed_i32)arith_round_f32(-pull * arith_sin_f32(turn));
}
