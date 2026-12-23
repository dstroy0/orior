// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_cast_test.c: the check of a ray, of the cast of a hull and of an overlap, against numbers worked out by hand.
// A ray stops at the first surface on its way. It gives the part of its move, the place, and the unit out of the
// surface. A cast that grazes a side, and a cast along the line of a segment, reach their surface too
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_cast.h"
#include "../../../../../../includes/reddo/physics/physics_contact.h"
#include "../../../../../../includes/reddo/physics/physics_internal.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)
// 1/64 of a pixel, the gap that ends a cast
#define CHECK_REACHED (PHYSICS_ONE / 64)
// the shapes of the sweep: a place, a segment, a triangle with a radius and a box. Then come its turns, and the parts
// of each way that it reads
#define CHECK_SHAPES 4u
#define CHECK_TURNS 2000u
#define CHECK_PARTS 200u

static embed_u32 s_seed = 54321u;

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// a circle at `x`, `y`, all in whole pixels
static PhysicsHull circle_at(embed_i32 x, embed_i32 y, embed_i32 radius)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(x)}, .y = {CHECK_PIXELS(y)}, .count = 1u, .radius = CHECK_PIXELS(radius)};
}

// a segment from `x`, `y` to `end_x`, `end_y`, all in whole pixels
static PhysicsHull segment_at(embed_i32 x, embed_i32 y, embed_i32 end_x, embed_i32 end_y)
{
    return (PhysicsHull){
        .x = {CHECK_PIXELS(x), CHECK_PIXELS(end_x)}, .y = {CHECK_PIXELS(y), CHECK_PIXELS(end_y)}, .count = 2u};
}

// a box of 100 by 100 pixels with its middle at `x`, `y` in whole pixels
static PhysicsHull box_at(embed_i32 x, embed_i32 y)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(x - 50), CHECK_PIXELS(x + 50), CHECK_PIXELS(x + 50), CHECK_PIXELS(x - 50)},
                         .y = {CHECK_PIXELS(y - 50), CHECK_PIXELS(y - 50), CHECK_PIXELS(y + 50), CHECK_PIXELS(y + 50)},
                         .count = 4u};
}

// the ray from `x`, `y` by `across`, `down`, all in whole pixels, against `hull`
static unsigned int ray_of(const PhysicsHull *hull, embed_i32 x, embed_i32 y, embed_i32 across, embed_i32 down,
                           PhysicsHit *hit)
{
    return EMBED_CALL(physics_cast.ray, PhysicsCastCfg, .hull = hull, .from_x = CHECK_PIXELS(x),
                      .from_y = CHECK_PIXELS(y), .delta_x = CHECK_PIXELS(across), .delta_y = CHECK_PIXELS(down),
                      .hit_out = hit);
}

static void lines_checked(void)
{
    // the two segments of the contact check, with no radius: a gap of 8 pixels
    const PhysicsHull first = segment_at(0, 0, 50, 0);
    const PhysicsHull second = segment_at(58, 0, 108, 0);
    embed_i64 unit[2] = {0};
    const embed_i32 gap =
        EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &first, .other = &second, .unit_out = unit);
    cli_check((gap == CHECK_PIXELS(8)) && (unit[0] == CHECK_FINE) && (unit[1] == 0),
              "two segments on one line are 8 pixels apart");
    cli_check(EMBED_CALL(physics_cast.overlapped, PhysicsCastCfg, .cast = &first, .hull = &second) == 0u,
              "two segments on one line with a gap do not overlap");
    // a move of 16 pixels along the line reaches the other segment at its half
    PhysicsHit hit = {0};
    cli_check((EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &first, .hull = &second,
                          .delta_x = CHECK_PIXELS(16), .hit_out = &hit) == 1u) &&
                  near_to(hit.fraction, CHECK_FINE / 2, CHECK_FINE / 1024) && (hit.normal_x == -CHECK_FINE) &&
                  (hit.normal_y == 0) && near_to(hit.x, CHECK_PIXELS(58), CHECK_REACHED) && (hit.y == 0),
              "a segment that moves along its line hits the end of the next segment");
    cli_check(ray_of(&second, 0, 0, 40, 0, &hit) == 0u, "a ray on the line of a segment that ends before it hits none");
    cli_check((ray_of(&second, 0, 0, 116, 0, &hit) == 1u) && near_to(hit.fraction, CHECK_FINE / 2, 160000LL) &&
                  near_to(hit.x, CHECK_PIXELS(58), 4LL),
              "a ray on the line of a segment hits its end");
}

static void rays_checked(void)
{
    const PhysicsHull box = box_at(0, 0);
    PhysicsHit hit = {0};
    // 150 / 300 of the way. A gap of 1/64 pixel is 55924 of the move in 2.30
    cli_check((ray_of(&box, 0, -200, 0, 300, &hit) == 1u) && near_to(hit.fraction, 536870912LL, 60000LL) &&
                  (hit.normal_x == 0) && (hit.normal_y == -CHECK_FINE) && (hit.x == 0) &&
                  near_to(hit.y, CHECK_PIXELS(-50), 4LL),
              "a ray down hits the top of a box at the half of its way");
    cli_check(ray_of(&box, 60, -200, 0, 300, &hit) == 0u, "a ray beside a box hits none");
    cli_check(ray_of(&box, 0, -200, 0, 100, &hit) == 0u, "a ray that ends before a box hits none");
    cli_check(ray_of(&box, 0, -200, 0, -300, &hit) == 0u, "a ray away from a box hits none");
    // the ray falls 2 pixels in 200. A gap of 1/64 pixel is 1.56 pixels of that way
    cli_check((ray_of(&box, -200, -52, 400, 4, &hit) == 1u) && near_to(hit.fraction, 536870912LL, 6000000LL) &&
                  (hit.normal_x == 0) && (hit.normal_y == -CHECK_FINE) && near_to(hit.y, CHECK_PIXELS(-50), 4LL),
              "a ray that grazes a box hits its top at the half of its way");
    cli_check((ray_of(&box, 5, 6, 300, 0, &hit) == 1u) && (hit.fraction == 0) && (hit.normal_x == 0) &&
                  (hit.normal_y == 0) && (hit.x == CHECK_PIXELS(5)) && (hit.y == CHECK_PIXELS(6)),
              "a ray from inside a box hits at 0 with no unit");
    const PhysicsHull circle = circle_at(0, 0, 10);
    cli_check((ray_of(&circle, -30, 0, 40, 0, &hit) == 1u) && near_to(hit.fraction, CHECK_FINE / 2, 450000LL) &&
                  (hit.normal_x == -CHECK_FINE) && near_to(hit.x, CHECK_PIXELS(-10), 4LL),
              "a ray hits a circle at its radius");
}

static void hulls_checked(void)
{
    const PhysicsHull box = box_at(0, 0);
    PhysicsHit hit = {0};
    // the circle of 10 at 0, -200 touches after 140 of 300 pixels
    const PhysicsHull circle = circle_at(0, -200, 10);
    cli_check((EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &circle, .hull = &box,
                          .delta_y = CHECK_PIXELS(300), .hit_out = &hit) == 1u) &&
                  near_to(hit.fraction, 501079518LL, 60000LL) && (hit.normal_x == 0) && (hit.normal_y == -CHECK_FINE) &&
                  near_to(hit.x, 0, 2LL) && near_to(hit.y, CHECK_PIXELS(-50), CHECK_REACHED),
              "a circle that falls on a box stops at its radius");
    // the lower side of the box above is level with the top of the box: the place is the middle of the side they share
    const PhysicsHull above = box_at(20, -150);
    cli_check((EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &above, .hull = &box, .delta_y = CHECK_PIXELS(100),
                          .hit_out = &hit) == 1u) &&
                  near_to(hit.fraction, CHECK_FINE / 2, 180000LL) && near_to(hit.x, CHECK_PIXELS(10), 2LL) &&
                  near_to(hit.y, CHECK_PIXELS(-50), CHECK_REACHED),
              "a box that falls flat on a box hits at the middle of the side they share");
    // a box that slides on a level side at no gap does not run into it
    const PhysicsHull level = box_at(0, 100);
    const PhysicsHull slide = {.x = {CHECK_PIXELS(-20), CHECK_PIXELS(20), CHECK_PIXELS(20), CHECK_PIXELS(-20)},
                               .y = {CHECK_PIXELS(9), CHECK_PIXELS(9), CHECK_PIXELS(50) - 256, CHECK_PIXELS(50) - 256},
                               .count = 4u};
    cli_check(EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &slide, .hull = &level,
                         .delta_x = CHECK_PIXELS(200), .hit_out = &hit) == 0u,
              "a box that moves along a side above it hits none");
    const PhysicsHull inside = circle_at(0, 0, 10);
    cli_check((EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &inside, .hull = &box,
                          .delta_x = CHECK_PIXELS(200), .hit_out = &hit) == 1u) &&
                  (hit.fraction == 0) && (hit.normal_x == 0) && (hit.normal_y == 0),
              "a circle from inside a box hits at 0 with no unit");
}

// the gap of `cast` to `hull` at the part `fraction` of the move `across`, `down`
static embed_i32 gap_at(const PhysicsHull *cast, const PhysicsHull *hull, embed_i32 across, embed_i32 down,
                        embed_i64 fraction)
{
    // a part of 1 at most keeps the move inside 32 bits
    const PhysicsPose pose = {.x = (embed_i32)physics_scaled(across, fraction, PHYSICS_FINE_SHIFT),
                              .y = (embed_i32)physics_scaled(down, fraction, PHYSICS_FINE_SHIFT),
                              .cosine = CHECK_FINE};
    PhysicsHull moved;
    embed_i64 unit[2];
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = cast, .pose = &pose, .hull_out = &moved);
    return EMBED_CALL(physics_contact.apart, PhysicsContactCfg, .one = &moved, .other = hull, .unit_out = unit);
}

// 1 where the place of `hit` lies on the hull `hull` and on `cast` at the end of the cast, within 1/32 of a pixel
static int place_right(const PhysicsHull *cast, const PhysicsHull *hull, embed_i32 across, embed_i32 down,
                       const PhysicsHit *hit)
{
    const PhysicsHull place = {.x = {hit->x}, .y = {hit->y}, .count = 1u};
    return (gap_at(cast, &place, across, down, hit->fraction) <= (2 * CHECK_REACHED)) &&
           (gap_at(&place, hull, 0, 0, 0) <= (2 * CHECK_REACHED));
}

static void places_checked(void)
{
    // The corner of the moved hull hits the side of the other one near an end of that side. The two gaps of the
    // edges are then nearly the same, and the edge that a contact takes leaves the corner out
    const PhysicsHull cast = {.x = {-983040, -1048576, -1638400, -2162688, -2162688},
                              .y = {-1114112, -1048576, -851968, -1376256, -1507328},
                              .count = 5u};
    const PhysicsHull hull = {.x = {0, -131072, 0, 65536, 262144, 262144},
                              .y = {327680, -262144, -327680, -327680, -196608, -131072},
                              .count = 6u,
                              .radius = CHECK_PIXELS(2)};
    PhysicsHit hit = {0};
    cli_check((EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &cast, .hull = &hull, .delta_x = 1703936,
                          .delta_y = 1048576, .hit_out = &hit) == 1u) &&
                  place_right(&cast, &hull, 1703936, 1048576, &hit),
              "a corner that hits near the end of a side gives its place there");
}

static void overlaps_checked(void)
{
    const PhysicsHull circle = circle_at(0, 0, 10);
    const PhysicsHull near_circle = circle_at(19, 0, 10);
    const PhysicsHull far_circle = circle_at(21, 0, 10);
    cli_check(EMBED_CALL(physics_cast.overlapped, PhysicsCastCfg, .cast = &circle, .hull = &near_circle) == 1u,
              "two circles of 10 at 19 pixels overlap");
    cli_check(EMBED_CALL(physics_cast.overlapped, PhysicsCastCfg, .cast = &circle, .hull = &far_circle) == 0u,
              "two circles of 10 at 21 pixels do not overlap");
    const PhysicsHull across = segment_at(-10, 0, 10, 0);
    const PhysicsHull down = segment_at(0, -10, 0, 10);
    cli_check(EMBED_CALL(physics_cast.overlapped, PhysicsCastCfg, .cast = &across, .hull = &down) == 1u,
              "two segments that cross overlap");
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
         .count = 3u,
         .radius = CHECK_PIXELS(3)},
        {.x = {CHECK_PIXELS(-40), CHECK_PIXELS(40), CHECK_PIXELS(40), CHECK_PIXELS(-40)},
         .y = {CHECK_PIXELS(-25), CHECK_PIXELS(-25), CHECK_PIXELS(25), CHECK_PIXELS(25)},
         .count = 4u}};
    // a turn below 2 pi in 16.16
    const embed_i64 angle = (embed_i64)(next_number() % 411774u);
    const PhysicsPose pose = {.x = x, .y = y, .sine = physics_sine(angle), .cosine = physics_cosine(angle)};
    PhysicsHull placed;
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = &shapes[kind], .pose = &pose, .hull_out = &placed);
    return placed;
}

// Casts of turned shapes by moves of the sequence. No place before a hit has a gap of 0, and the hit has a gap of 1/64
// of a pixel at most. Where a cast hits none, no place of its whole way has a gap of 0
static void sweep_checked(void)
{
    unsigned int hits = 0u;
    unsigned int passed = 0u;
    unsigned int short_of = 0u;
    unsigned int misplaced = 0u;
    for (unsigned int turn = 0u; turn < CHECK_TURNS; turn += 1u)
    {
        const PhysicsHull hull = turned_at(turn % CHECK_SHAPES, 0, 0);
        // a start 100 to 140 pixels away on each axis, and a move to a place near the other side of the hull
        const embed_i32 x = CHECK_PIXELS(100) + (embed_i32)(next_number() % 2600000u);
        const embed_i32 y = CHECK_PIXELS(100) + (embed_i32)(next_number() % 2600000u);
        const PhysicsHull cast = turned_at((turn / CHECK_SHAPES) % CHECK_SHAPES, x, y);
        const embed_i32 across = (-2 * x) + ((embed_i32)(next_number() % 10000000u) - 5000000);
        const embed_i32 down = (-2 * y) + ((embed_i32)(next_number() % 10000000u) - 5000000);
        PhysicsHit hit = {0};
        const unsigned int found = EMBED_CALL(physics_cast.hull, PhysicsCastCfg, .cast = &cast, .hull = &hull,
                                              .delta_x = across, .delta_y = down, .hit_out = &hit);
        const embed_i64 last = (found != 0u) ? hit.fraction : CHECK_FINE;
        hits += found;
        short_of += ((found != 0u) && (gap_at(&cast, &hull, across, down, hit.fraction) > CHECK_REACHED)) ? 1u : 0u;
        misplaced += ((found != 0u) && !place_right(&cast, &hull, across, down, &hit)) ? 1u : 0u;
        for (unsigned int part = 0u; part <= CHECK_PARTS; part += 1u)
        {
            passed += (gap_at(&cast, &hull, across, down, (last * part) / CHECK_PARTS) == 0) ? 1u : 0u;
        }
    }
    cli_check((hits > (CHECK_TURNS / 4u)) && (hits < CHECK_TURNS), "the casts of the sweep hit and miss");
    cli_check(passed == 0u, "no cast passes a surface on its way");
    cli_check(short_of == 0u, "each hit is at the surface");
    cli_check(misplaced == 0u, "the place of each hit is on both surfaces");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    lines_checked();
    rays_checked();
    hulls_checked();
    places_checked();
    overlaps_checked();
    sweep_checked();
    return cli_on_check();
}
