// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_hull.c: a convex shape turned, moved, boxed, scaled and massed. The mass of a polygon is the sum over its
// edges, with places in 1/16 of a pixel from its first point. A circle and a capsule have their area, and an inertia
// from the forms of a disc and of a box. Each value is whole, so that each target gives the same values
#include "physics_hull.h"
#include "physics_internal.h"

// a place in 16.16 as 1/16 of a pixel, for the sums of a polygon
#define HULL_COARSE 4096
// the most pixels that a hull with a mass spans each way, in 16.16
#define HULL_SPAN_MOST (1024LL * PHYSICS_ONE)
// the square pixels of the area that a density counts its kilograms for, 100 by 100
#define HULL_UNIT_AREA 10000LL

// the products of a turn over this are a place in 16.16
#define HULL_FINE (1LL << PHYSICS_FINE_SHIFT)

void physics_hull_placed(const PhysicsHullCfg *args)
{
    const PhysicsHull *const hull = args->hull;
    const PhysicsPose *const pose = args->pose;
    const embed_i64 move_x = (embed_i64)pose->x - (embed_i64)args->origin_x;
    const embed_i64 move_y = (embed_i64)pose->y - (embed_i64)args->origin_y;
    PhysicsHull placed = {.count = hull->count, .radius = hull->radius};
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        const embed_i64 across = hull->x[at];
        const embed_i64 down = hull->y[at];
        // a place of 32 bits times a sine or a cosine inside 2^30 fits 61 bits, and the placed point fits 32 bits
        placed.x[at] = (embed_i32)((((pose->cosine * across) - (pose->sine * down)) / HULL_FINE) + move_x);
        placed.y[at] = (embed_i32)((((pose->sine * across) + (pose->cosine * down)) / HULL_FINE) + move_y);
    }
    *args->hull_out = placed;
}

void physics_hull_boxed(const PhysicsHullCfg *args)
{
    const PhysicsHull *const hull = args->hull;
    PhysicsBox box = {.left = hull->x[0], .top = hull->y[0], .right = hull->x[0], .bottom = hull->y[0]};
    for (unsigned int at = 1u; at < hull->count; at += 1u)
    {
        box.left = (hull->x[at] < box.left) ? hull->x[at] : box.left;
        box.top = (hull->y[at] < box.top) ? hull->y[at] : box.top;
        box.right = (hull->x[at] > box.right) ? hull->x[at] : box.right;
        box.bottom = (hull->y[at] > box.bottom) ? hull->y[at] : box.bottom;
    }
    *args->box_out = (PhysicsBox){.left = box.left - hull->radius,
                                  .top = box.top - hull->radius,
                                  .right = box.right + hull->radius,
                                  .bottom = box.bottom + hull->radius,
                                  .body = args->body};
}

void physics_hull_scaled(const PhysicsHullCfg *args)
{
    const PhysicsHull *const hull = args->hull;
    const embed_i64 wide = args->xscale;
    const embed_i64 high = args->yscale;
    const embed_i64 wide_size = (wide < 0) ? -wide : wide;
    const embed_i64 high_size = (high < 0) ? -high : high;
    const embed_i64 most = (wide_size > high_size) ? wide_size : high_size;
    const unsigned int mirrored = (unsigned int)((wide < 0) != (high < 0));
    // the radius after the scale fits 32 bits
    PhysicsHull scaled = {.count = hull->count, .radius = (embed_i32)((hull->radius * most) / PHYSICS_ONE)};
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        const unsigned int from = (mirrored != 0u) ? ((hull->count - 1u) - at) : at;
        // a place of 32 bits times a scale of 32 bits fits 63 bits, and the scaled point fits 32 bits
        scaled.x[at] = (embed_i32)((hull->x[from] * wide) / PHYSICS_ONE);
        scaled.y[at] = (embed_i32)((hull->y[from] * high) / PHYSICS_ONE);
    }
    *args->hull_out = scaled;
}

// The kilograms in 31.32 of the area `area`, square pixels in 31.32. `rate` is the kilograms of one square pixel in
// 15.48. An area inside 2^20 square pixels has 52 bits, and the mass fits 63 bits
static embed_i64 hull_weight(embed_i64 rate, embed_i64 area)
{
    return physics_scaled(rate, area, 48u);
}

// The mass `mass` in 31.32 times the square pixels `square` in 31.32, in 39.24
static embed_i64 hull_turned(embed_i64 mass, embed_i64 square)
{
    return physics_scaled(mass, square, 40u);
}

// the mass of the polygon `hull` at `rate` into `out`
static void hull_polygon(const PhysicsHull *hull, embed_i64 rate, PhysicsHullMass *out)
{
    embed_i64 twice = 0;
    embed_i64 moment_x = 0;
    embed_i64 moment_y = 0;
    embed_i64 second = 0;
    for (unsigned int at = 0u; at < hull->count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < hull->count) ? (at + 1u) : 0u;
        // a place inside 1024 pixels of the first point is inside 2^14 in 1/16 of a pixel
        const embed_i64 x = ((embed_i64)hull->x[at] - (embed_i64)hull->x[0]) / HULL_COARSE;
        const embed_i64 y = ((embed_i64)hull->y[at] - (embed_i64)hull->y[0]) / HULL_COARSE;
        const embed_i64 next_x = ((embed_i64)hull->x[next] - (embed_i64)hull->x[0]) / HULL_COARSE;
        const embed_i64 next_y = ((embed_i64)hull->y[next] - (embed_i64)hull->y[0]) / HULL_COARSE;
        // each product is above 0 for a clockwise hull, and their sum is two times the area, 2^29 at most
        const embed_i64 cross = (x * next_y) - (next_x * y);
        twice += cross;
        // the sum of two places fits 15 bits, and thus each moment fits 44 bits
        moment_x += (x + next_x) * cross;
        moment_y += (y + next_y) * cross;
        // six squares below 2^28 fit 31 bits, and their sum times the area fits 60 bits
        second += cross * ((x * x) + (x * next_x) + (next_x * next_x) + (y * y) + (y * next_y) + (next_y * next_y));
    }
    const embed_i64 divisor = 3LL * (twice + (embed_i64)(twice == 0));
    // a moment of 44 bits in 16.16 fits 56 bits
    const embed_i64 center_x = (moment_x * HULL_COARSE) / divisor;
    const embed_i64 center_y = (moment_y * HULL_COARSE) / divisor;
    // two times the area in 1/256 of a square pixel is the area in 31.32 over 2^23
    out->mass = hull_weight(rate, twice * (1LL << 23u));
    // the center lies inside the hull, and thus it fits 32 bits
    out->x = (embed_i32)(hull->x[0] + center_x);
    out->y = (embed_i32)(hull->y[0] + center_y);
    // The sum over 12 counts 1/65536 of a pixel to the power 4, and a rate in 15.48 over 2^40 takes it to 39.24. The
    // parallel axis then takes the inertia from the first point to the center. Each side of the center fits 26 bits
    out->inertia =
        physics_scaled(rate, second / 12, 40u) - hull_turned(out->mass, (center_x * center_x) + (center_y * center_y));
}

// The mass of the circle or the capsule `hull` at `rate` into `out`. `length` is the way between its two points, 0 for
// a circle. The capsule is a box of that length and two halves of a circle
static void hull_round(const PhysicsHull *hull, embed_i64 rate, embed_i64 length, PhysicsHullMass *out)
{
    const unsigned int last = hull->count - 1u;
    const embed_i64 radius = hull->radius;
    // a length and two radii are inside 2^26 in 16.16, and thus each square and each product fits 52 bits
    const embed_i64 square = radius * radius;
    const embed_i64 middle = hull_weight(rate, 2 * radius * length);
    const embed_i64 round = hull_weight(rate, physics_scaled(square, PHYSICS_PI_FINE, PHYSICS_FINE_SHIFT));
    // 1 / (3 pi) in 2.30. The center of a half of a circle is 4 r / (3 pi) from its flat side
    const embed_i64 half_center = (1LL << (2 * PHYSICS_FINE_SHIFT)) / (3LL * PHYSICS_PI_FINE);
    const embed_i64 way = physics_scaled(4 * length * radius, half_center, PHYSICS_FINE_SHIFT);
    out->mass = middle + round;
    // the middle of two places of 32 bits fits 32 bits
    out->x = (embed_i32)(((embed_i64)hull->x[0] + (embed_i64)hull->x[last]) / 2);
    out->y = (embed_i32)(((embed_i64)hull->y[0] + (embed_i64)hull->y[last]) / 2);
    out->inertia = hull_turned(middle, ((length * length) + (4 * square)) / 12) +
                   hull_turned(round, (square / 2) + ((length * length) / 4) + way);
}

unsigned int physics_hull_massed(const PhysicsHullCfg *args)
{
    const PhysicsHull *const hull = args->hull;
    PhysicsHullMass *const out = args->mass_out;
    *out = (PhysicsHullMass){0};
    PhysicsBox box;
    EMBED_CALL(physics_hull_boxed, PhysicsHullCfg, .hull = hull, .box_out = &box);
    if ((((embed_i64)box.right - (embed_i64)box.left) > HULL_SPAN_MOST) ||
        (((embed_i64)box.bottom - (embed_i64)box.top) > HULL_SPAN_MOST))
    {
        return 0u;
    }
    // a density of 31 bits in 16.16 fits 63 bits after 32 more, and the rate is then below 2^50
    const embed_i64 rate = (args->density * (1LL << 32u)) / HULL_UNIT_AREA;
    if (hull->count > 2u)
    {
        hull_polygon(hull, rate, out);
        return 1u;
    }
    const unsigned int last = hull->count - 1u;
    embed_i64 unit[2];
    const embed_i64 length = physics_unit((embed_i64)hull->x[last] - (embed_i64)hull->x[0],
                                          (embed_i64)hull->y[last] - (embed_i64)hull->y[0], unit);
    hull_round(hull, rate, length, out);
    return 1u;
}
