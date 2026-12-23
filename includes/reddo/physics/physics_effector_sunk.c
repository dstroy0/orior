// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_effector_sunk.c: the part of a hull under the level of a fluid. The level cuts the outline of the hull,
// and the sum over its edges gives the area and the center of the part. A circle and a capsule have an outline of 34
// points. The mass is the part of the whole mass that the two areas give. A hull far under the level thus has its whole
// mass
#include "physics_effector.h"
#include "physics_internal.h"

#define SUNK_FINE (1LL << PHYSICS_FINE_SHIFT)
// the parts of a half of a circle, and the points of the two halves
#define SUNK_ARC 16u
#define SUNK_ROUND (2u * (SUNK_ARC + 1u))
// a cut of a convex outline at a level adds one point at most
#define SUNK_POINTS (SUNK_ROUND + 1u)
// a place in 16.16 as 1/256 of a pixel, for the sums of the areas
#define SUNK_COARSE 256

// the outline of a hull in 16.16, from the first point of the hull
typedef struct
{
    embed_i64 x[SUNK_POINTS];
    embed_i64 y[SUNK_POINTS];
    unsigned int count;
} SunkOutline;

// The outline of the circle or the capsule `hull`: a half of a circle about its last point, then one about its first
static void sunk_round(const PhysicsHull *hull, SunkOutline *outline)
{
    const unsigned int last = hull->count - 1u;
    embed_i64 unit[2] = {SUNK_FINE, 0};
    const embed_i64 across = (embed_i64)hull->x[last] - (embed_i64)hull->x[0];
    const embed_i64 down = (embed_i64)hull->y[last] - (embed_i64)hull->y[0];
    if (last != 0u)
    {
        (void)physics_unit(across, down, unit);
    }
    for (unsigned int at = 0u; at <= SUNK_ARC; at += 1u)
    {
        const embed_i64 angle = ((embed_i64)at * PHYSICS_PI_FINE) / (embed_i64)SUNK_ARC;
        // the way out goes from a quarter turn before the unit to a quarter turn after it
        const embed_i64 along = physics_sine_fine(angle);
        const embed_i64 aside = -physics_sine_fine(angle + PHYSICS_HALF_PI_FINE);
        const embed_i64 out_x =
            physics_scaled(unit[0], along, PHYSICS_FINE_SHIFT) - physics_scaled(unit[1], aside, PHYSICS_FINE_SHIFT);
        const embed_i64 out_y =
            physics_scaled(unit[1], along, PHYSICS_FINE_SHIFT) + physics_scaled(unit[0], aside, PHYSICS_FINE_SHIFT);
        const embed_i64 way_x = physics_scaled(hull->radius, out_x, PHYSICS_FINE_SHIFT);
        const embed_i64 way_y = physics_scaled(hull->radius, out_y, PHYSICS_FINE_SHIFT);
        const unsigned int behind = at + SUNK_ARC + 1u;
        outline->x[at] = across + way_x;
        outline->y[at] = down + way_y;
        outline->x[behind] = -way_x;
        outline->y[behind] = -way_y;
    }
    outline->count = SUNK_ROUND;
}

static void sunk_outlined(const PhysicsHull *hull, SunkOutline *outline)
{
    if (hull->count < 3u)
    {
        sunk_round(hull, outline);
        return;
    }
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        outline->x[at] = (embed_i64)hull->x[at] - (embed_i64)hull->x[0];
        outline->y[at] = (embed_i64)hull->y[at] - (embed_i64)hull->y[0];
    }
    outline->count = hull->count;
}

// the part of `outline` at the level `level` and under it into `cut`
static void sunk_cut(const SunkOutline *outline, embed_i64 level, SunkOutline *cut)
{
    cut->count = 0u;
    for (unsigned int at = 0u; at < outline->count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < outline->count) ? (at + 1u) : 0u;
        const int under = outline->y[at] >= level;
        const int next_under = outline->y[next] >= level;
        if (under)
        {
            cut->x[cut->count] = outline->x[at];
            cut->y[cut->count] = outline->y[at];
            cut->count += 1u;
        }
        if (under != next_under)
        {
            // a side of a hull is inside 1024 pixels and two radii, 2^28 in 16.16, and thus the product fits 57 bits
            const embed_i64 along = (outline->x[next] - outline->x[at]) * (level - outline->y[at]);
            cut->x[cut->count] = outline->x[at] + (along / (outline->y[next] - outline->y[at]));
            cut->y[cut->count] = level;
            cut->count += 1u;
        }
    }
}

// two times the area of `outline` in 1/256 of a pixel, and its center in 16.16 into `center`
static embed_i64 sunk_area(const SunkOutline *outline, embed_i64 *center)
{
    embed_i64 twice = 0;
    embed_i64 moment_x = 0;
    embed_i64 moment_y = 0;
    for (unsigned int at = 0u; at < outline->count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < outline->count) ? (at + 1u) : 0u;
        // a place inside 1024 pixels of the first point is inside 2^18 in 1/256 of a pixel
        const embed_i64 x = outline->x[at] / SUNK_COARSE;
        const embed_i64 y = outline->y[at] / SUNK_COARSE;
        const embed_i64 next_x = outline->x[next] / SUNK_COARSE;
        const embed_i64 next_y = outline->y[next] / SUNK_COARSE;
        const embed_i64 cross = (x * next_y) - (next_x * y);
        twice += cross;
        moment_x += (x + next_x) * cross;
        moment_y += (y + next_y) * cross;
    }
    // two times the area is below 2^38, and thus each moment is at most 2^58. A sixteenth more fits 62 bits
    const embed_i64 divisor = 3LL * (twice + (embed_i64)(twice == 0));
    center[0] = ((moment_x * 16) / divisor) * (SUNK_COARSE / 16);
    center[1] = ((moment_y * 16) / divisor) * (SUNK_COARSE / 16);
    return twice;
}

void physics_effector_sunk(const PhysicsEffectorCfg *args)
{
    const PhysicsHull *const hull = args->hull;
    PhysicsHullMass *const out = args->mass_out;
    PhysicsHullMass whole;
    *out = (PhysicsHullMass){0};
    if ((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = hull, .density = args->density, .mass_out = &whole) ==
         0u) ||
        (whole.mass == 0))
    {
        return;
    }
    SunkOutline outline;
    SunkOutline cut;
    embed_i64 center[2];
    sunk_outlined(hull, &outline);
    sunk_cut(&outline, (embed_i64)args->level - (embed_i64)hull->y[0], &cut);
    const embed_i64 area = sunk_area(&outline, center);
    const embed_i64 sunk = sunk_area(&cut, center);
    if ((area <= 0) || (sunk <= 0))
    {
        return;
    }
    // an area below 2^38 takes the quotient of 2^24 more to 62 bits
    out->mass = physics_scaled(whole.mass, (sunk * (1LL << 24u)) / area, 24u);
    // the center lies inside the hull, and thus it fits 32 bits
    out->x = (embed_i32)(hull->x[0] + center[0]);
    out->y = (embed_i32)(hull->y[0] + center[1]);
}
