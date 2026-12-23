// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_hull_test.c: the check of a convex hull, against numbers worked out by hand. A pose turns and moves each
// point, and the box of a hull holds its radius. A mirror keeps the points clockwise. The mass of a box, of a circle
// and of a capsule has its area, its center and its inertia. A segment has no mass, and a hull past 1024 pixels gives 0
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_hull.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// the box from `left`, `top` to `right`, `bottom` as a hull, all in whole pixels
static PhysicsHull box_of(embed_i32 left, embed_i32 top, embed_i32 right, embed_i32 bottom)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(left), CHECK_PIXELS(right), CHECK_PIXELS(right), CHECK_PIXELS(left)},
                         .y = {CHECK_PIXELS(top), CHECK_PIXELS(top), CHECK_PIXELS(bottom), CHECK_PIXELS(bottom)},
                         .count = 4u};
}

static void placed_checked(void)
{
    const PhysicsHull point = {.x = {CHECK_PIXELS(10)}, .count = 1u, .radius = 7};
    const PhysicsPose quarter = {.sine = CHECK_FINE};
    PhysicsHull placed;
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = &point, .pose = &quarter, .hull_out = &placed);
    cli_check((placed.x[0] == 0) && (placed.y[0] == CHECK_PIXELS(10)) && (placed.count == 1u) && (placed.radius == 7),
              "a quarter turn takes the point 10, 0 to 0, 10");
    const PhysicsPose far = {.x = CHECK_PIXELS(103), .y = CHECK_PIXELS(54), .cosine = CHECK_FINE};
    EMBED_CALL(physics_hull.placed, PhysicsHullCfg, .hull = &point, .pose = &far, .origin_x = CHECK_PIXELS(100),
               .origin_y = CHECK_PIXELS(50), .hull_out = &placed);
    cli_check((placed.x[0] == CHECK_PIXELS(13)) && (placed.y[0] == CHECK_PIXELS(4)),
              "a place counts from the origin of the call");
}

static void boxed_checked(void)
{
    const PhysicsHull circle = {.x = {CHECK_PIXELS(3)}, .y = {CHECK_PIXELS(4)}, .count = 1u, .radius = CHECK_PIXELS(5)};
    PhysicsBox box;
    EMBED_CALL(physics_hull.boxed, PhysicsHullCfg, .hull = &circle, .body = 9u, .box_out = &box);
    cli_check((box.left == CHECK_PIXELS(-2)) && (box.top == CHECK_PIXELS(-1)) && (box.right == CHECK_PIXELS(8)) &&
                  (box.bottom == CHECK_PIXELS(9)) && (box.body == 9u),
              "the box of a circle of 5 at 3, 4 is -2, -1, 8, 9");
    const PhysicsHull square = box_of(-7, 20, 11, 60);
    EMBED_CALL(physics_hull.boxed, PhysicsHullCfg, .hull = &square, .box_out = &box);
    cli_check((box.left == CHECK_PIXELS(-7)) && (box.top == CHECK_PIXELS(20)) && (box.right == CHECK_PIXELS(11)) &&
                  (box.bottom == CHECK_PIXELS(60)),
              "the box of a polygon holds each point");
}

static void scaled_checked(void)
{
    // clockwise on the screen: right, then down and left. Its area is 450 square pixels
    const PhysicsHull triangle = {
        .x = {0, CHECK_PIXELS(30), 0}, .y = {0, 0, CHECK_PIXELS(30)}, .count = 3u, .radius = CHECK_PIXELS(2)};
    PhysicsHullMass plain = {0};
    PhysicsHullMass mass = {0};
    PhysicsHull scaled;
    (void)EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &triangle, .density = PHYSICS_ONE,
                     .mass_out = &plain);
    EMBED_CALL(physics_hull.scaled, PhysicsHullCfg, .hull = &triangle, .xscale = -PHYSICS_ONE, .yscale = PHYSICS_ONE,
               .hull_out = &scaled);
    const unsigned int massed =
        EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &scaled, .density = PHYSICS_ONE, .mass_out = &mass);
    cli_check((massed == 1u) && (mass.mass > 0) && near_to(mass.mass, plain.mass, 16LL) &&
                  near_to(mass.x, -(embed_i64)plain.x, 32LL) && near_to(mass.y, plain.y, 32LL),
              "a scale of -1 across keeps the area above 0");
    EMBED_CALL(physics_hull.scaled, PhysicsHullCfg, .hull = &triangle, .xscale = -2 * PHYSICS_ONE,
               .yscale = -PHYSICS_ONE / 2, .hull_out = &scaled);
    cli_check((scaled.x[1] == CHECK_PIXELS(-60)) && (scaled.y[2] == CHECK_PIXELS(-15)) &&
                  (scaled.radius == CHECK_PIXELS(4)),
              "two scales below 0 keep the order, and the radius takes the greater scale");
}

static void masses_checked(void)
{
    PhysicsHullMass mass = {0};
    // 100 by 100 pixels at a density of 1: 1 kilogram, and 1 * (100^2 + 100^2) / 12 = 1666.67
    const PhysicsHull square = box_of(100, 200, 200, 300);
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &square, .density = PHYSICS_ONE,
                          .mass_out = &mass) == 1u) &&
                  near_to(mass.mass, 4294967296LL, 1048576LL) && near_to(mass.inertia, 27962026666LL, 6826667LL) &&
                  near_to(mass.x, CHECK_PIXELS(150), 16LL) && near_to(mass.y, CHECK_PIXELS(250), 16LL),
              "a box of one unit has a mass of 1 and an inertia of 1666.67 square pixels, away from the origin too");
    PhysicsHull rounded = square;
    rounded.radius = CHECK_PIXELS(3);
    PhysicsHullMass round_mass = {0};
    (void)EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &rounded, .density = PHYSICS_ONE,
                     .mass_out = &round_mass);
    cli_check((round_mass.mass == mass.mass) && (round_mass.inertia == mass.inertia),
              "the edge radius of a polygon has no mass");
    // a circle of 50 pixels: pi / 4 kilograms, and pi / 4 * 1250 = 981.75
    const PhysicsHull circle = {.x = {CHECK_PIXELS(7)}, .count = 1u, .radius = CHECK_PIXELS(50)};
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &circle, .density = PHYSICS_ONE,
                          .mass_out = &mass) == 1u) &&
                  near_to(mass.mass, 3373259425LL, 823550LL) && near_to(mass.inertia, 16470993291LL, 4021238LL) &&
                  (mass.x == CHECK_PIXELS(7)) && (mass.y == 0),
              "a circle has the mass of its area and half of the square of its radius");
    // a capsule of 50 by 100: radius 25 and L = 50, area 2500 + 625 pi = 4463.5
    const PhysicsHull capsule = {.y = {CHECK_PIXELS(-25), CHECK_PIXELS(25)}, .count = 2u, .radius = CHECK_PIXELS(25)};
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &capsule, .density = PHYSICS_ONE,
                          .mass_out = &mass) == 1u) &&
                  near_to(mass.mass, 1917056680LL, 468031LL) && near_to(mass.inertia, 6583564575LL, 1607316LL) &&
                  (mass.x == 0) && (mass.y == 0),
              "a capsule has the mass of its box and of its two halves of a circle");
}

static void bounds_checked(void)
{
    PhysicsHullMass mass = {0};
    // the widest box at a density of 16: 1677.7216 kilograms, and that times 2 * 1024^2 / 12 for its inertia
    const PhysicsHull widest = box_of(-512, -512, 512, 512);
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &widest, .density = CHECK_PIXELS(16),
                          .mass_out = &mass) == 1u) &&
                  near_to(mass.mass, 7205759403793LL, 1759218604LL) &&
                  near_to(mass.inertia, 4919131752989213LL, 1200959900632LL),
              "a box of 1024 pixels at a density of 16 keeps its mass and its inertia");
    const PhysicsHull past = {.x = {0, CHECK_PIXELS(1025), 0}, .y = {0, 0, CHECK_PIXELS(30)}, .count = 3u};
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &past, .density = PHYSICS_ONE,
                          .mass_out = &mass) == 0u) &&
                  (mass.mass == 0) && (mass.inertia == 0),
              "a triangle that spans 1025 pixels gives 0 and no mass");
    const PhysicsHull segment = {.x = {0, CHECK_PIXELS(100)}, .count = 2u};
    cli_check((EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &segment, .density = PHYSICS_ONE,
                          .mass_out = &mass) == 1u) &&
                  (mass.mass == 0) && (mass.inertia == 0) && (mass.x == CHECK_PIXELS(50)),
              "a segment has no mass and its center in its middle");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    placed_checked();
    boxed_checked();
    scaled_checked();
    masses_checked();
    bounds_checked();
    return cli_on_check();
}
