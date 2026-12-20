// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_limit.c: the limits of the joints of a ragdoll from a set of its poses. The angle of a joint in a
// pose is the angle of its bone less the angle of its reference bone. The first pose that counts is the center, and
// each angle goes inside half a turn of it. The least and the most of them, with the margin on each side, are the
// limits. Then the ends of each bone at its limits give the range of each joint to an editor.
//
// The angle of a vector comes from CORDIC in 2.30, in whole numbers alone. Thus each target gives the same limits
#include "physics_ragdoll_internal.h"

// the count of the turns of CORDIC, one for each bit of an angle in 2.30
#define LIMIT_TURNS 30u

// the angle of the turn of each step of CORDIC, the arc tangent of 2 to the power -step, in 2.30
static const embed_i64 s_limit_arcs[LIMIT_TURNS] = {
    843314857LL, 497837829LL, 263043837LL, 133525159LL, 67021687LL, 33543516LL, 16775851LL, 8388437LL,
    4194283LL,   2097149LL,   1048576LL,   524288LL,    262144LL,   131072LL,   65536LL,    32768LL,
    16384LL,     8192LL,      4096LL,      2048LL,      1024LL,     512LL,      256LL,      128LL,
    64LL,        32LL,        16LL,        8LL,         4LL,        2LL};

// The angle of the vector `across`, `down` in radians in 16.16, from -pi up to pi. A vector to the left of x first
// turns a quarter turn onto its right side. Then each step of CORDIC turns it toward x by a smaller arc. The parts must
// stay inside 2 to the power 40
static embed_i64 limit_angle(embed_i64 across, embed_i64 down)
{
    const int left = across < 0;
    const int below = down < 0;
    embed_i64 x = left ? (below ? -down : down) : across;
    embed_i64 y = left ? (below ? across : -across) : down;
    embed_i64 angle = left ? (below ? -PHYSICS_HALF_PI_FINE : PHYSICS_HALF_PI_FINE) : 0;
    for (unsigned int turn = 0u; turn < LIMIT_TURNS; turn += 1u)
    {
        const embed_i64 part = 1LL << turn;
        const embed_i64 step_x = x / part;
        const embed_i64 step_y = y / part;
        const int up = y > 0;
        x += up ? step_y : -step_y;
        y -= up ? step_x : -step_x;
        angle += up ? s_limit_arcs[turn] : -s_limit_arcs[turn];
    }
    return angle / (1LL << (PHYSICS_FINE_SHIFT - 16));
}

// `angle` in 16.16 taken inside half a turn of 0, from -pi up to pi. The angle must stay inside one and a half turns
static embed_i64 limit_wrapped(embed_i64 angle)
{
    const embed_i64 turn = 2LL * PHYSICS_PI;
    const embed_i64 above = (angle > PHYSICS_PI) ? (angle - turn) : angle;
    return (above <= -PHYSICS_PI) ? (above + turn) : above;
}

// The angle of the joint of `at` in the pose `pose`, into `angle_out`. The answer is 0 where its bone or its reference
// bone has no length, else 1
static int limit_posed(const PhysicsRagdoll *ragdoll, const embed_i32 *pose, unsigned int at, embed_i64 *angle_out)
{
    const unsigned int parent = ragdoll->parent[at];
    const unsigned int base = ragdoll->base[at];
    const embed_i64 bone_x = (embed_i64)pose[2u * at] - (embed_i64)pose[2u * parent];
    const embed_i64 bone_y = (embed_i64)pose[(2u * at) + 1u] - (embed_i64)pose[(2u * parent) + 1u];
    const embed_i64 reference_x = (embed_i64)pose[2u * parent] - (embed_i64)pose[2u * base];
    const embed_i64 reference_y = (embed_i64)pose[(2u * parent) + 1u] - (embed_i64)pose[(2u * base) + 1u];
    const int some = ((bone_x != 0) || (bone_y != 0)) && ((reference_x != 0) || (reference_y != 0));
    *angle_out = some ? limit_wrapped(limit_angle(bone_x, bone_y) - limit_angle(reference_x, reference_y)) : 0;
    return some;
}

void physics_ragdoll_limited(const PhysicsCfg *args)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    const embed_i64 margin = args->margin;
    embed_u32 limited = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int based = (ragdoll->parent[at] < at) && (ragdoll->base[at] < PHYSICS_POINTS);
        embed_i64 center = 0;
        embed_i64 least = 0;
        embed_i64 most = 0;
        int counted = 0;
        for (unsigned int pose = 0u; based && (pose < args->count); pose += 1u)
        {
            embed_i64 angle = 0;
            const int some = limit_posed(ragdoll, &args->poses[pose * PHYSICS_POINTS * 2u], at, &angle);
            center = (some && !counted) ? angle : center;
            const embed_i64 apart = limit_wrapped(angle - center);
            least = (some && (apart < least)) ? apart : least;
            most = (some && (apart > most)) ? apart : most;
            counted = counted || some;
        }
        const int narrow = ((most - least) + (2 * margin)) < (2LL * PHYSICS_PI);
        const int limits = counted && narrow;
        // a center inside pi and a range inside a whole turn fit 32 bits
        ragdoll->low[at] = limits ? (embed_i32)((center + least) - margin) : 0;
        ragdoll->high[at] = limits ? (embed_i32)((center + most) + margin) : 0;
        limited |= limits ? (1u << at) : 0u;
    }
    ragdoll->limited = limited;
}

void physics_ragdoll_spanned(const PhysicsCfg *args)
{
    const PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int parent = ragdoll->parent[at];
        const unsigned int base = ragdoll->base[at];
        const int limits = (parent < at) && (base < PHYSICS_POINTS) && (((ragdoll->limited >> at) & 1u) != 0u);
        embed_i32 *const span = &args->spans_out[4u * at];
        span[0] = ragdoll->x[at];
        span[1] = ragdoll->y[at];
        span[2] = ragdoll->x[at];
        span[3] = ragdoll->y[at];
        if (!limits)
        {
            continue;
        }
        // a mirror turns each angle of a joint the other way, and the low limit comes from the high
        const embed_i64 low = args->mirrored ? -(embed_i64)ragdoll->high[at] : (embed_i64)ragdoll->low[at];
        const embed_i64 high = args->mirrored ? -(embed_i64)ragdoll->low[at] : (embed_i64)ragdoll->high[at];
        const embed_i64 reference = limit_angle((embed_i64)ragdoll->x[parent] - (embed_i64)ragdoll->x[base],
                                                (embed_i64)ragdoll->y[parent] - (embed_i64)ragdoll->y[base]);
        const embed_i64 length = ragdoll->rest[at];
        // A length inside 2 to the power 31 times a sine inside 2 to the power 30 fits 61 bits. The end lies
        // inside the length of the bone from its parent, which 32 bits hold
        span[0] = (embed_i32)(ragdoll->x[parent] + ((length * physics_cosine(reference + low)) >> PHYSICS_FINE_SHIFT));
        span[1] = (embed_i32)(ragdoll->y[parent] + ((length * physics_sine(reference + low)) >> PHYSICS_FINE_SHIFT));
        span[2] = (embed_i32)(ragdoll->x[parent] + ((length * physics_cosine(reference + high)) >> PHYSICS_FINE_SHIFT));
        span[3] = (embed_i32)(ragdoll->y[parent] + ((length * physics_sine(reference + high)) >> PHYSICS_FINE_SHIFT));
    }
}
