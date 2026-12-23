// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_contact_test.c: the check of the contact of two hulls, against numbers worked out by hand. Each case gives
// its count of points, its unit and its gap. The hulls changed over give the same, with the other sign of the unit. Two
// shapes on one line, with no edge between them, touch at their ends alone. The same edges keep their feature from step
// to step.
//
// The least gap of two hulls is 0 where they overlap. A sweep of turned shapes holds the contact and the least gap to
// each other
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_contact.h"
#include "../../../../../../includes/reddo/physics/physics_internal.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)
// the shapes of the sweep: a place, a segment, a triangle, a box and a polygon of 8 points. Then come its turns
#define CHECK_SHAPES 5u
#define CHECK_TURNS 5000u
// 0.6 and 0.8 in 2.30, toward 0
#define CHECK_SIX_TENTHS 644245094LL
#define CHECK_EIGHT_TENTHS 858993459LL

static embed_u32 s_seed = 54321u;

// a contact that both orders of its hulls must give
typedef struct
{
    PhysicsHull one;
    PhysicsHull other;
    unsigned int points;
    embed_i64 normal_x;
    embed_i64 normal_y;
    embed_i32 separation;
} ContactCase;

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// a box of 100 by 100 pixels with its middle at `x`, `y` in 16.16
static PhysicsHull box_at(embed_i32 x, embed_i32 y)
{
    const embed_i32 half = CHECK_PIXELS(50);
    return (PhysicsHull){
        .x = {x - half, x + half, x + half, x - half}, .y = {y - half, y - half, y + half, y + half}, .count = 4u};
}

// a circle at `x`, `y`, all in whole pixels
static PhysicsHull circle_at(embed_i32 x, embed_i32 y, embed_i32 radius)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(x)}, .y = {CHECK_PIXELS(y)}, .count = 1u, .radius = CHECK_PIXELS(radius)};
}

// a capsule from `x`, `y` to `end_x`, `end_y`, all in whole pixels
static PhysicsHull capsule_at(embed_i32 x, embed_i32 y, embed_i32 end_x, embed_i32 end_y, embed_i32 radius)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(x), CHECK_PIXELS(end_x)},
                         .y = {CHECK_PIXELS(y), CHECK_PIXELS(end_y)},
                         .count = 2u,
                         .radius = CHECK_PIXELS(radius)};
}

// the contact of `one` and `other` at the margin of the solver
static unsigned int touched(const PhysicsHull *one, const PhysicsHull *other, PhysicsManifold *manifold)
{
    return EMBED_CALL(physics_contact.touched, PhysicsContactCfg, .one = one, .other = other,
                      .margin = PHYSICS_CONTACT_MARGIN, .manifold_out = manifold);
}

// whether a point of `manifold` is at `x`, `y` in 16.16, within 2
static int point_at(const PhysicsManifold *manifold, embed_i32 x, embed_i32 y)
{
    int found = 0;
    for (unsigned int at = 0u; at < manifold->count; at += 1u)
    {
        found = found || (near_to(manifold->point[at].x, x, 2LL) && near_to(manifold->point[at].y, y, 2LL));
    }
    return found;
}

// whether `manifold` has the points, the unit times `sign` and the gap of `wanted`
static int case_kept(const ContactCase *wanted, const PhysicsManifold *manifold, embed_i64 sign)
{
    int kept = manifold->count == wanted->points;
    for (unsigned int at = 0u; at < manifold->count; at += 1u)
    {
        kept = kept && near_to(manifold->point[at].separation, wanted->separation, 2LL);
    }
    return kept && ((manifold->count == 0u) || (near_to(manifold->normal_x, sign * wanted->normal_x, 2LL) &&
                                                near_to(manifold->normal_y, sign * wanted->normal_y, 2LL)));
}

// the contact of `wanted` in both orders, and the first of them into `manifold`
static void case_checked(const ContactCase *wanted, PhysicsManifold *manifold, const char *what)
{
    PhysicsManifold over = {0};
    const unsigned int points = touched(&wanted->one, &wanted->other, manifold);
    const unsigned int points_over = touched(&wanted->other, &wanted->one, &over);
    cli_check((points == manifold->count) && (points_over == over.count) && case_kept(wanted, manifold, 1LL) &&
                  case_kept(wanted, &over, -1LL),
              what);
}

static void polygons_checked(void)
{
    PhysicsManifold manifold = {0};
    // a box of 100 by 100 at 0, 0 and a circle of 50 at 0, -99: the gap is 99 - 50 - 50 = -1 pixel. The top of the box
    // is at -50 and the bottom of the circle at -49, and the point is halfway, at -49.5
    const PhysicsHull box = box_at(0, 0);
    const PhysicsHull circle = circle_at(0, -99, 50);
    const unsigned int points = touched(&box, &circle, &manifold);
    cli_check((points == 1u) && (manifold.normal_x == 0) && (manifold.normal_y == -CHECK_FINE) &&
                  (manifold.point[0].separation == -PHYSICS_ONE) && (manifold.point[0].x == 0) &&
                  (manifold.point[0].y == -((99 * PHYSICS_ONE) / 2)),
              "a circle over a box has one point halfway between the surfaces");
    case_checked(&(ContactCase){box, circle, 1u, 0, -CHECK_FINE, -PHYSICS_ONE}, &manifold,
                 "a circle over a box has one point in both orders");
    case_checked(&(ContactCase){box, box_at(CHECK_PIXELS(99), 0), 2u, CHECK_FINE, 0, -PHYSICS_ONE}, &manifold,
                 "two boxes that overlap by 1 pixel have 2 points");
    cli_check(point_at(&manifold, (99 * PHYSICS_ONE) / 2, CHECK_PIXELS(-50)) &&
                  point_at(&manifold, (99 * PHYSICS_ONE) / 2, CHECK_PIXELS(50)) &&
                  (manifold.point[0].feature != manifold.point[1].feature),
              "the 2 points are at the ends of the side, and each has a feature of its own");
    case_checked(&(ContactCase){box, box_at(CHECK_PIXELS(101), 0), 2u, CHECK_FINE, 0, PHYSICS_ONE}, &manifold,
                 "two level boxes 1 pixel apart have 2 points before they touch");
    case_checked(&(ContactCase){box, box_at((205 * PHYSICS_ONE) / 2, 0), 0u, 0, 0, 0}, &manifold,
                 "two boxes 2.5 pixels apart have no point at a margin of 2");
    // the corner at 50, 50 is 8 across and 6 down from the circle
    case_checked(&(ContactCase){box, circle_at(58, 56, 10), 1u, CHECK_EIGHT_TENTHS, CHECK_SIX_TENTHS, 0}, &manifold,
                 "a circle at a corner has the unit of the line to the corner");
    cli_check(point_at(&manifold, CHECK_PIXELS(50), CHECK_PIXELS(50)), "the point is on the corner");
    case_checked(&(ContactCase){box, capsule_at(0, -125, 0, -75, 25), 1u, 0, -CHECK_FINE, 0}, &manifold,
                 "an upright capsule on a box has one point");
    cli_check(point_at(&manifold, 0, CHECK_PIXELS(-50)), "the point is on the top of the box");
    // a side of 32000 pixels under the box: the span of the box cuts it
    case_checked(&(ContactCase){box, capsule_at(-16000, 50, 16000, 50, 0), 2u, 0, CHECK_FINE, 0}, &manifold,
                 "a box on a long side has 2 points");
    cli_check(point_at(&manifold, CHECK_PIXELS(-50), CHECK_PIXELS(50)) &&
                  point_at(&manifold, CHECK_PIXELS(50), CHECK_PIXELS(50)),
              "the span of the box cuts the long side");
}

static void circles_checked(void)
{
    PhysicsManifold manifold = {0};
    case_checked(
        &(ContactCase){circle_at(0, 0, 10), circle_at(12, 16, 10), 1u, CHECK_SIX_TENTHS, CHECK_EIGHT_TENTHS, 0},
        &manifold, "two circles 20 pixels apart touch");
    cli_check(point_at(&manifold, CHECK_PIXELS(6), CHECK_PIXELS(8)), "the point is halfway between the circles");
    const PhysicsHull circle = circle_at(4, 5, 10);
    const unsigned int points = touched(&circle, &circle, &manifold);
    cli_check((points == 1u) && (manifold.normal_x == 0) && (manifold.normal_y == -CHECK_FINE) &&
                  (manifold.point[0].separation == CHECK_PIXELS(-20)),
              "two circles at one place part along the way up");
}

static void lines_checked(void)
{
    PhysicsManifold manifold = {0};
    const PhysicsHull upright = capsule_at(0, -25, 0, 25, 25);
    case_checked(&(ContactCase){upright, capsule_at(0, -125, 0, -75, 25), 1u, 0, -CHECK_FINE, 0}, &manifold,
                 "an upright capsule on an upright capsule has one point");
    cli_check(point_at(&manifold, 0, CHECK_PIXELS(-50)), "the point is between the two ends");
    case_checked(&(ContactCase){upright, capsule_at(0, -124, 0, -74, 25), 1u, 0, -CHECK_FINE, -PHYSICS_ONE}, &manifold,
                 "the two capsules 99 pixels apart overlap by 1 pixel");
    case_checked(&(ContactCase){upright, capsule_at(0, -128, 0, -78, 25), 0u, 0, 0, 0}, &manifold,
                 "the two capsules 103 pixels apart have no point at a margin of 2");
    case_checked(
        &(ContactCase){capsule_at(0, 0, 50, 0, 5), capsule_at(58, 0, 108, 0, 5), 1u, CHECK_FINE, 0, CHECK_PIXELS(-2)},
        &manifold, "two flat segments on one line touch at their ends");
    // the ends are 36 - 30 = 6 across and 48 - 40 = 8 down apart, 10 pixels
    case_checked(&(ContactCase){capsule_at(0, 0, 30, 40, 5), capsule_at(36, 48, 66, 88, 5), 1u, CHECK_SIX_TENTHS,
                                CHECK_EIGHT_TENTHS, 0},
                 &manifold, "two segments on one line that is not flat touch at their ends");
    case_checked(&(ContactCase){capsule_at(0, 0, 50, 0, 5), capsule_at(20000, 0, 20050, 0, 5), 0u, 0, 0, 0}, &manifold,
                 "two segments on one line far apart do not touch");
    case_checked(&(ContactCase){capsule_at(0, 0, 50, 0, 5), circle_at(60, 0, 6), 1u, CHECK_FINE, 0, -PHYSICS_ONE},
                 &manifold, "a circle on the line of a capsule touches the end of the capsule");
    case_checked(&(ContactCase){upright, capsule_at(49, -25, 49, 25, 25), 2u, CHECK_FINE, 0, -PHYSICS_ONE}, &manifold,
                 "two capsules side by side have 2 points");
    case_checked(
        &(ContactCase){capsule_at(-50, 0, 50, 0, 5), capsule_at(10, -9, 10, -80, 5), 1u, 0, -CHECK_FINE, -PHYSICS_ONE},
        &manifold, "the end of a capsule on the side of a capsule has one point");
}

// The gap of a sharp corner from the lines of its two sides is near 0 far before the corner. The circle must keep its
// contact there
static void corner_checked(void)
{
    PhysicsManifold manifold = {0};
    const PhysicsHull sharp = {
        .x = {CHECK_PIXELS(-100), 0, CHECK_PIXELS(-100)}, .y = {CHECK_PIXELS(-5), 0, CHECK_PIXELS(5)}, .count = 3u};
    case_checked(&(ContactCase){sharp, circle_at(1, 0, 10), 1u, CHECK_FINE, 0, CHECK_PIXELS(-9)}, &manifold,
                 "a circle 1 pixel before a sharp corner keeps its contact");
    const PhysicsHull at_corner = circle_at(0, 0, 10);
    cli_check(touched(&sharp, &at_corner, &manifold) == 1u, "a circle on a sharp corner keeps its contact");
}

static void features_checked(void)
{
    const PhysicsHull box = box_at(0, 0);
    const PhysicsHull first = box_at(CHECK_PIXELS(3), CHECK_PIXELS(-99));
    const PhysicsHull second = box_at(CHECK_PIXELS(4), CHECK_PIXELS(-99) - 100);
    PhysicsManifold before = {0};
    PhysicsManifold after = {0};
    cli_check((touched(&box, &first, &before) == 2u) && (touched(&box, &second, &after) == 2u) &&
                  (before.point[0].feature == after.point[0].feature) &&
                  (before.point[1].feature == after.point[1].feature),
              "a box that slides on a box keeps the features of its points");
    // an upright capsule that leans by a part of a pixel to each side
    PhysicsHull lean = capsule_at(0, -124, 0, -74, 25);
    lean.x[0] = 40;
    const unsigned int right = touched(&box, &lean, &before);
    lean.x[0] = -40;
    const unsigned int left = touched(&box, &lean, &after);
    cli_check((right == 1u) && (left == 1u) && (before.point[0].feature == after.point[0].feature),
              "a capsule that leans to each side in turn keeps its feature");
}

// the least gap of the hulls of `wanted` in both orders, against its `separation` and its unit
static void apart_case(const ContactCase *wanted, const char *what)
{
    embed_i64 unit[2] = {1LL, 1LL};
    embed_i64 over[2] = {1LL, 1LL};
    const embed_i32 gap = EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &wanted->one,
                                     .other = &wanted->other, .unit_out = unit);
    const embed_i32 gap_over = EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &wanted->other,
                                          .other = &wanted->one, .unit_out = over);
    cli_check(near_to(gap, wanted->separation, 2LL) && near_to(gap_over, wanted->separation, 2LL) &&
                  near_to(unit[0], wanted->normal_x, 2LL) && near_to(unit[1], wanted->normal_y, 2LL) &&
                  near_to(over[0], -wanted->normal_x, 2LL) && near_to(over[1], -wanted->normal_y, 2LL),
              what);
}

static void apart_checked(void)
{
    const PhysicsHull box = box_at(0, 0);
    apart_case(
        &(ContactCase){capsule_at(0, 0, 50, 0, 0), capsule_at(58, 0, 108, 0, 0), 0u, CHECK_FINE, 0, CHECK_PIXELS(8)},
        "two flat segments on one line are 8 pixels apart");
    apart_case(&(ContactCase){capsule_at(-16000, -16000, -1000, -1000, 0), capsule_at(-994, -992, 15000, 15002, 0), 0u,
                              CHECK_SIX_TENTHS, CHECK_EIGHT_TENTHS, CHECK_PIXELS(10)},
               "two long segments near one line are apart by the way between their ends");
    apart_case(&(ContactCase){capsule_at(0, 0, 50, 0, 0), circle_at(60, 0, 0), 0u, CHECK_FINE, 0, CHECK_PIXELS(10)},
               "a place on the line of a segment is apart from its end");
    apart_case(&(ContactCase){box, circle_at(0, -200, 10), 0u, 0, -CHECK_FINE, CHECK_PIXELS(140)},
               "a circle over a side is apart by the way to the side");
    apart_case(&(ContactCase){box, circle_at(58, 56, 4), 0u, CHECK_EIGHT_TENTHS, CHECK_SIX_TENTHS, CHECK_PIXELS(6)},
               "a circle at a corner is apart by the way to the corner");
    apart_case(&(ContactCase){box, circle_at(55, 0, 10), 0u, CHECK_FINE, 0, 0},
               "a circle whose radius reaches into a box is 0 apart, with its unit");
    apart_case(&(ContactCase){box, circle_at(3, 4, 1), 0u, 0, 0, 0}, "a circle inside a box is 0 apart with no unit");
    apart_case(&(ContactCase){capsule_at(-10, 0, 10, 0, 0), capsule_at(0, -10, 0, 10, 0), 0u, 0, 0, 0},
               "two segments that cross are 0 apart");
    apart_case(&(ContactCase){circle_at(0, 0, 10), circle_at(12, 16, 7), 0u, CHECK_SIX_TENTHS, CHECK_EIGHT_TENTHS,
                              CHECK_PIXELS(3)},
               "two circles are apart by the way between them less their radii");
}

// the next number of a fixed sequence, the same on each run
static embed_u32 next_number(void)
{
    s_seed = (s_seed * 1664525u) + 1013904223u;
    return s_seed >> 8u;
}

// The shape `kind` of a sweep turned by the next number of the sequence, with its origin at `x`, `y` in 16.16
static PhysicsHull turned_at(unsigned int kind, embed_i32 x, embed_i32 y)
{
    static const PhysicsHull shapes[CHECK_SHAPES] = {
        {.count = 1u},
        {.x = {CHECK_PIXELS(-30), CHECK_PIXELS(45)}, .count = 2u},
        {.x = {CHECK_PIXELS(-20), CHECK_PIXELS(50), CHECK_PIXELS(-10)},
         .y = {CHECK_PIXELS(-9), CHECK_PIXELS(-4), CHECK_PIXELS(13)},
         .count = 3u},
        {.x = {CHECK_PIXELS(-40), CHECK_PIXELS(40), CHECK_PIXELS(40), CHECK_PIXELS(-40)},
         .y = {CHECK_PIXELS(-25), CHECK_PIXELS(-25), CHECK_PIXELS(25), CHECK_PIXELS(25)},
         .count = 4u},
        {.x = {CHECK_PIXELS(-10), CHECK_PIXELS(10), CHECK_PIXELS(24), CHECK_PIXELS(24), CHECK_PIXELS(10),
               CHECK_PIXELS(-10), CHECK_PIXELS(-24), CHECK_PIXELS(-24)},
         .y = {CHECK_PIXELS(-24), CHECK_PIXELS(-24), CHECK_PIXELS(-10), CHECK_PIXELS(10), CHECK_PIXELS(24),
               CHECK_PIXELS(24), CHECK_PIXELS(10), CHECK_PIXELS(-10)},
         .count = 8u}};
    // a turn below 2 pi in 16.16
    const embed_i64 angle = (embed_i64)(next_number() % 411774u);
    const PhysicsPose pose = {.x = x, .y = y, .sine = physics_sine(angle), .cosine = physics_cosine(angle)};
    PhysicsHull placed;
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = &shapes[kind], .pose = &pose, .hull_out = &placed);
    return placed;
}

// `hull` moved by the minus of `way` along `unit`
static void hull_drawn(PhysicsHull *hull, const embed_i64 *unit, embed_i64 way)
{
    for (unsigned int point = 0u; point < hull->count; point += 1u)
    {
        // a way below 200 pixels keeps each place inside 32 bits
        hull->x[point] -= (embed_i32)physics_scaled(way, unit[0], PHYSICS_FINE_SHIFT);
        hull->y[point] -= (embed_i32)physics_scaled(way, unit[1], PHYSICS_FINE_SHIFT);
    }
}

// whether the contact of `one` and `other`, whose cores are `gap` apart along `unit`, has a point at that gap and a
// unit near `unit`. An edge can win over an end by 1/16 of a pixel
static int gap_kept(const PhysicsHull *one, const PhysicsHull *other, embed_i64 gap, const embed_i64 *unit)
{
    PhysicsManifold manifold = {0};
    if (touched(one, other, &manifold) == 0u)
    {
        return 0;
    }
    embed_i64 least = manifold.point[0].separation;
    least = ((manifold.count > 1u) && (manifold.point[1].separation < least)) ? manifold.point[1].separation : least;
    const embed_i64 facing = physics_scaled(manifold.normal_x, unit[0], PHYSICS_FINE_SHIFT) +
                             physics_scaled(manifold.normal_y, unit[1], PHYSICS_FINE_SHIFT);
    return near_to(least, gap, 4096LL + 16LL) && ((gap < PHYSICS_ONE) || (facing > ((CHECK_FINE / 100) * 93)));
}

// Each pair of shapes at a turn of its own. `apart` gives the way that brings the two to a gap, and the contact then
// has that gap. Past the margin the two have no point
static void sweep_checked(void)
{
    unsigned int apart_wrong = 0u;
    unsigned int touch_wrong = 0u;
    unsigned int past_wrong = 0u;
    for (unsigned int turn = 0u; turn < CHECK_TURNS; turn += 1u)
    {
        const PhysicsHull one = turned_at(turn % CHECK_SHAPES, 0, 0);
        // a place 100 pixels or more away on each axis: no two shapes meet there
        const embed_i32 x = CHECK_PIXELS(100) + (embed_i32)(next_number() % 3000000u);
        const embed_i32 y = CHECK_PIXELS(100) + (embed_i32)(next_number() % 3000000u);
        PhysicsHull other =
            turned_at((turn / CHECK_SHAPES) % CHECK_SHAPES, ((turn & 1u) != 0u) ? -x : x, ((turn & 2u) != 0u) ? -y : y);
        embed_i64 unit[2];
        const embed_i32 far =
            EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &one, .other = &other, .unit_out = unit);
        // from 1/64 of a pixel up to 1.9 pixels, inside the margin
        const embed_i64 gap = 1024LL + (embed_i64)(next_number() % 123000u);
        hull_drawn(&other, unit, far - gap);
        embed_i64 after[2];
        const embed_i32 found =
            EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &one, .other = &other, .unit_out = after);
        apart_wrong += (near_to(found, gap, 16LL) != 0) ? 0u : 1u;
        touch_wrong += (gap_kept(&one, &other, gap, unit) != 0) ? 0u : 1u;
        const embed_i64 back[2] = {-unit[0], -unit[1]};
        touch_wrong += (gap_kept(&other, &one, gap, back) != 0) ? 0u : 1u;
        hull_drawn(&other, unit, gap - PHYSICS_CONTACT_MARGIN - 8192);
        PhysicsManifold manifold = {0};
        past_wrong += touched(&one, &other, &manifold);
    }
    cli_check(apart_wrong == 0u, "two turned hulls that move along their unit keep the gap that is left");
    cli_check(touch_wrong == 0u, "the contact of two turned hulls has the gap and the unit of the way between them");
    cli_check(past_wrong == 0u, "two turned hulls past the margin have no point");
}

// Two turned shapes, one of them with an area, that overlap by up to 6 pixels. The least gap of the contact moves the
// other hull back along the unit, and the two then touch
static void overlap_checked(void)
{
    unsigned int overlaps = 0u;
    unsigned int wrong = 0u;
    for (unsigned int turn = 0u; turn < CHECK_TURNS; turn += 1u)
    {
        const PhysicsHull one = turned_at(2u + (turn % (CHECK_SHAPES - 2u)), 0, 0);
        const embed_i32 x = CHECK_PIXELS(100) + (embed_i32)(next_number() % 3000000u);
        const embed_i32 y = CHECK_PIXELS(100) + (embed_i32)(next_number() % 3000000u);
        PhysicsHull other =
            turned_at((turn / CHECK_SHAPES) % CHECK_SHAPES, ((turn & 1u) != 0u) ? -x : x, ((turn & 2u) != 0u) ? -y : y);
        embed_i64 unit[2];
        const embed_i32 far =
            EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &one, .other = &other, .unit_out = unit);
        hull_drawn(&other, unit, far + 1024LL + (embed_i64)(next_number() % 390000u));
        PhysicsManifold manifold = {0};
        // a shape that goes in at a thin corner and out again is apart, and the sweep of the gaps has that case
        if (EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &one, .other = &other, .unit_out = unit) > 0)
        {
            continue;
        }
        overlaps += 1u;
        if (touched(&one, &other, &manifold) == 0u)
        {
            wrong += 1u;
            continue;
        }
        embed_i64 least = manifold.point[0].separation;
        least =
            ((manifold.count > 1u) && (manifold.point[1].separation < least)) ? manifold.point[1].separation : least;
        const embed_i64 back[2] = {manifold.normal_x, manifold.normal_y};
        // 16 parts more part the two hulls, so that the round of each place does not leave them in touch
        hull_drawn(&other, back, least - 16);
        const embed_i32 after =
            EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &one, .other = &other, .unit_out = unit);
        wrong += ((least <= 0) && near_to(after, 16LL, 32LL)) ? 0u : 1u;
    }
    cli_check((overlaps > (CHECK_TURNS / 2u)) && (wrong == 0u),
              "the least gap of a contact takes two turned hulls that overlap to where they touch");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    lines_checked();
    polygons_checked();
    circles_checked();
    corner_checked();
    features_checked();
    apart_checked();
    sweep_checked();
    overlap_checked();
    return cli_on_check();
}
