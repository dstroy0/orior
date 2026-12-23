// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_cast.c: the cast of a hull by steps that cannot pass the surface. The hull that the cast can hit lies past a
// line across the unit of the least gap. Thus each step takes the part of the move that goes to that line. A ray is the
// cast of one point with no radius. Each value is whole, so that each target gives the same values
#include "physics_cast.h"
#include "physics_contact.h"
#include "physics_internal.h"

// the gap in 16.16 that ends a cast with a hit, 1/64 of a pixel
#define CAST_REACHED (PHYSICS_ONE / 64)
// The gap that a step leaves, 1/128 of a pixel. The line between the two hulls then keeps its unit, and a round of the
// places does not take a step past the surface
#define CAST_LEFT (PHYSICS_ONE / 128)
// The most steps of one cast. A cast that uses them up hits at the part that it reached, which is before the surface
#define CAST_STEPS 32u

#define CAST_FINE (1LL << PHYSICS_FINE_SHIFT)

// The end of a cast: the hull at the part of the move that it reached, and its gap there. Then comes the unit from it
// to the hull that it hit
typedef struct
{
    PhysicsHull hull;
    embed_i32 gap;
    embed_i64 unit[2];
} CastReach;

// The side of a hull that faces a unit: how far it goes along the unit, and its two ends along the tangent, in 16.16.
// The tangent is the unit a quarter turn on. A corner is a side with its two ends at one place
typedef struct
{
    embed_i64 most;
    embed_i64 low;
    embed_i64 high;
} CastSide;

// `cast` moved by the part `fraction` in 2.30 of the move of `args` into `moved`
static void cast_moved(const PhysicsHull *cast, const PhysicsCastCfg *args, embed_i64 fraction, PhysicsHull *moved)
{
    // a move of 32 bits times a part of 2^30 at most fits 61 bits, and the moved place fits 32 bits
    const embed_i32 across = (embed_i32)((args->delta_x * fraction) / CAST_FINE);
    const embed_i32 down = (embed_i32)((args->delta_y * fraction) / CAST_FINE);
    *moved = *cast;
    for (unsigned int at = 0u; at < cast->count; at += 1u)
    {
        moved->x[at] = cast->x[at] + across;
        moved->y[at] = cast->y[at] + down;
    }
}

// The cast of `cast` by the move of `args` against the hull of `args`. The answer is 1 with the part of the move and
// the unit in `hit` and the end of the cast in `reach`, or 0 for no impact
static unsigned int cast_reached(const PhysicsHull *cast, const PhysicsCastCfg *args, PhysicsHit *hit, CastReach *reach)
{
    embed_i64 fraction = 0;
    *hit = (PhysicsHit){0};
    for (unsigned int step = 0u; step < CAST_STEPS; step += 1u)
    {
        cast_moved(cast, args, fraction, &reach->hull);
        reach->gap = EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &reach->hull, .other = args->hull,
                                .unit_out = reach->unit);
        if ((step == 0u) && (reach->gap == 0))
        {
            return 1u;
        }
        // a move of 32 bits times a unit of 2^30 fits 61 bits, and the two sum below 2^62
        const embed_i64 toward = (args->delta_x * reach->unit[0]) + (args->delta_y * reach->unit[1]);
        if (toward <= 0)
        {
            return 0u;
        }
        hit->fraction = fraction;
        hit->normal_x = -reach->unit[0];
        hit->normal_y = -reach->unit[1];
        if (reach->gap <= CAST_REACHED)
        {
            return 1u;
        }
        // the way toward the hull in 16.16, rounded up, so that the step stays short of the line. The gap in 2.30 fits
        // 61 bits
        const embed_i64 way = (toward / CAST_FINE) + 1;
        fraction += ((embed_i64)(reach->gap - CAST_LEFT) * CAST_FINE) / way;
        if (fraction > CAST_FINE)
        {
            return 0u;
        }
    }
    return 1u;
}

// The side of `hull` that faces the unit `unit` where `sign` is 1, and its minus where `sign` is -1. A point inside
// CAST_REACHED of the farthest one is on the side
static CastSide cast_side(const PhysicsHull *hull, const embed_i64 *unit, embed_i64 sign)
{
    embed_i64 out[PHYSICS_HULL_POINTS];
    CastSide side = {.most = -2 * PHYSICS_WORD_MOST, .low = 2 * PHYSICS_WORD_MOST, .high = -2 * PHYSICS_WORD_MOST};
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        // a place of 32 bits times a unit of 2^30 fits 61 bits, and the two sum below 2^62
        out[at] = sign * (((hull->x[at] * unit[0]) + (hull->y[at] * unit[1])) / CAST_FINE);
        side.most = (out[at] > side.most) ? out[at] : side.most;
    }
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        const embed_i64 along = ((hull->y[at] * unit[0]) - (hull->x[at] * unit[1])) / CAST_FINE;
        const int faces = out[at] >= (side.most - CAST_REACHED);
        side.low = (faces && (along < side.low)) ? along : side.low;
        side.high = (faces && (along > side.high)) ? along : side.high;
    }
    return side;
}

// The place where the moved hull of `reach` meets the surface of `hull`, into `hit`. It is the middle of what the two
// sides that face each other share
static void cast_placed(const CastReach *reach, const PhysicsHull *hull, PhysicsHit *hit)
{
    const CastSide side = cast_side(&reach->hull, reach->unit, 1);
    const CastSide other = cast_side(hull, reach->unit, -1);
    const embed_i64 low = (side.low > other.low) ? side.low : other.low;
    const embed_i64 high = (side.high < other.high) ? side.high : other.high;
    const embed_i64 along = (low + high) / 2;
    const embed_i64 out = -other.most - hull->radius;
    // a way of 33 bits times a unit of 2^30 fits 63 bits, and the place lies on the hull inside 32 bits
    hit->x = (embed_i32)(physics_scaled(out, reach->unit[0], PHYSICS_FINE_SHIFT) -
                         physics_scaled(along, reach->unit[1], PHYSICS_FINE_SHIFT));
    hit->y = (embed_i32)(physics_scaled(out, reach->unit[1], PHYSICS_FINE_SHIFT) +
                         physics_scaled(along, reach->unit[0], PHYSICS_FINE_SHIFT));
}

unsigned int physics_cast_ray(const PhysicsCastCfg *args)
{
    const PhysicsHull point = {.x = {args->from_x}, .y = {args->from_y}, .count = 1u};
    PhysicsHit *const hit = args->hit_out;
    CastReach reach;
    if (cast_reached(&point, args, hit, &reach) == 0u)
    {
        return 0u;
    }
    // the place on the surface: the point that the ray reached, moved over the rest of the gap. The gap times a unit
    // of 2^30 fits 61 bits, and the surface lies inside 32 bits
    hit->x = reach.hull.x[0] + (embed_i32)physics_scaled(reach.gap, reach.unit[0], PHYSICS_FINE_SHIFT);
    hit->y = reach.hull.y[0] + (embed_i32)physics_scaled(reach.gap, reach.unit[1], PHYSICS_FINE_SHIFT);
    return 1u;
}

unsigned int physics_cast_hull(const PhysicsCastCfg *args)
{
    PhysicsHit *const hit = args->hit_out;
    CastReach reach;
    if (cast_reached(args->cast, args, hit, &reach) == 0u)
    {
        return 0u;
    }
    if ((hit->normal_x != 0) || (hit->normal_y != 0))
    {
        cast_placed(&reach, args->hull, hit);
        return 1u;
    }
    // two hulls that overlap at the start have the place of their contact. Its margin takes the round of the edges
    PhysicsManifold manifold;
    const unsigned int points =
        EMBED_CALL(physics_contact.touched, PhysicsContactCfg, .one = &reach.hull, .other = args->hull,
                   .margin = PHYSICS_CONTACT_MARGIN, .manifold_out = &manifold);
    const unsigned int last = (points > 1u) ? 1u : 0u;
    // the middle of two places of 32 bits fits 32 bits
    hit->x = (embed_i32)(((embed_i64)manifold.point[0].x + (embed_i64)manifold.point[last].x) / 2);
    hit->y = (embed_i32)(((embed_i64)manifold.point[0].y + (embed_i64)manifold.point[last].y) / 2);
    return 1u;
}

unsigned int physics_cast_overlapped(const PhysicsCastCfg *args)
{
    embed_i64 unit[2];
    const embed_i32 gap =
        EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = args->cast, .other = args->hull, .unit_out = unit);
    return (unsigned int)(gap == 0);
}
