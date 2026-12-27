// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_body_test.c: the check of a body as one rigid mass, against numbers worked out by hand. An impulse adds to
// the speed by the inverse mass, and its turn adds to the spin by the inverse inertia. The vector form gives the values
// of the scalar form, at the bounds of the contract too.
//
// The mass of a rod and of a lump has its center and its inertia by the parallel axis. A spin keeps its momentum where
// the inertia changes. A turn of a quarter takes x onto y. The heavier end of a link moves less
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics.h"
#include "../../../ui/cli/cli_check.h"
#include "memoria_operor/memoria_operor.h"

// a count of bodies that fills four vectors and leaves five
#define CHECK_BODIES 37u
// the tables of a body, then the tables of an impulse
#define CHECK_TABLES 11u
#define CHECK_IMPULSE_TABLES 4u
#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
// one in 8.24
#define CHECK_INVERSE_ONE (1 << PHYSICS_INVERSE_SHIFT)

// the two worlds of the impulse check, and the impulses that both take
static embed_i32 s_values[2][CHECK_TABLES][CHECK_BODIES];
static embed_i32 s_impulses[CHECK_IMPULSE_TABLES][CHECK_BODIES];
static PhysicsRagdoll s_ragdoll;
static embed_u32 s_seed = 54321u;

// the next number of a fixed sequence, the same on each run
static embed_u32 next_number(void)
{
    s_seed = (s_seed * 1664525u) + 1013904223u;
    return s_seed;
}

// a number of the sequence from `low` up to `high`, which it does not reach
static embed_i32 number_between(embed_i64 low, embed_i64 high)
{
    // the span fits 32 bits, and the number is inside it
    return (embed_i32)(low + (embed_i64)(next_number() % (embed_u32)(high - low)));
}

// the bodies of the world `world` over its tables
static PhysicsBodies bodies_of(unsigned int world)
{
    return (PhysicsBodies){.x = s_values[world][0],
                           .y = s_values[world][1],
                           .hspeed = s_values[world][2],
                           .vspeed = s_values[world][3],
                           .gravity_x = s_values[world][4],
                           .gravity_y = s_values[world][5],
                           .friction = s_values[world][6],
                           .angle = s_values[world][7],
                           .spin = s_values[world][8],
                           .inverse_mass = s_values[world][9],
                           .inverse_inertia = s_values[world][10],
                           .count = CHECK_BODIES};
}

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

static void impulse_checked(void)
{
    for (unsigned int at = 0u; at < CHECK_BODIES; at += 1u)
    {
        for (unsigned int value = 0u; value < CHECK_TABLES; value += 1u)
        {
            s_values[0][value][at] = number_between(-CHECK_PIXELS(64), CHECK_PIXELS(64));
        }
        // the edges of the contract: places near 16384 pixels, impulses near 32768, and inverses up to the most
        s_impulses[0][at] = number_between(-CHECK_PIXELS(16383), CHECK_PIXELS(16383));
        s_impulses[1][at] = number_between(-CHECK_PIXELS(16383), CHECK_PIXELS(16383));
        s_impulses[2][at] = number_between(-CHECK_PIXELS(4), CHECK_PIXELS(4));
        s_impulses[3][at] = number_between(-CHECK_PIXELS(4), CHECK_PIXELS(4));
        s_values[0][9][at] = number_between(0, CHECK_INVERSE_ONE);
        s_values[0][10][at] = number_between(0, 2147483647LL) / 65536;
    }
    // the last body takes the whole impulse at the far place, and the most inverse inertia that keeps its spin inside
    s_impulses[0][CHECK_BODIES - 1u] = CHECK_PIXELS(16383);
    s_impulses[3][CHECK_BODIES - 1u] = CHECK_PIXELS(32767);
    s_values[0][10][CHECK_BODIES - 1u] = 1;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values[1], .src = s_values[0], .bytes = EMBED_SIZEOF(s_values[0]));
    PhysicsBodies vector = bodies_of(0u);
    PhysicsBodies scalar = bodies_of(1u);
    const PhysicsImpulses impulses = {
        .rx = s_impulses[0], .ry = s_impulses[1], .jx = s_impulses[2], .jy = s_impulses[3]};
    EMBED_CALL(physics_body.impulsed, PhysicsCfg, .bodies = &vector, .impulses = &impulses);
    EMBED_CALL(physics_body.impulsed_scalar, PhysicsCfg, .bodies = &scalar, .impulses = &impulses);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_values[0], .other = s_values[1],
                         .bytes = EMBED_SIZEOF(s_values[0])) == 0,
              "the vector impulses give the speeds and the spins of the scalar impulses, at the edges of the contract");
    // a mass of 2 and an inertia of 4. An impulse of 4 across, 2 pixels above the center, adds 2 to the speed. Its turn
    // is 0 * 0 - (-2) * 4 = 8, and a quarter of it, 2 radians, adds to the spin
    embed_i32 one[CHECK_TABLES] = {0, 0, 0, 0, 0, 0, 0, 0, 0, CHECK_INVERSE_ONE / 2, CHECK_INVERSE_ONE / 4};
    const embed_i32 place_x = 0;
    const embed_i32 place_y = CHECK_PIXELS(-2);
    const embed_i32 impulse_x = CHECK_PIXELS(4);
    const embed_i32 impulse_y = 0;
    const PhysicsImpulses single = {.rx = &place_x, .ry = &place_y, .jx = &impulse_x, .jy = &impulse_y};
    PhysicsBodies body = {.x = &one[0],
                          .y = &one[1],
                          .hspeed = &one[2],
                          .vspeed = &one[3],
                          .gravity_x = &one[4],
                          .gravity_y = &one[5],
                          .friction = &one[6],
                          .angle = &one[7],
                          .spin = &one[8],
                          .inverse_mass = &one[9],
                          .inverse_inertia = &one[10],
                          .count = 1u};
    EMBED_CALL(physics_body.impulsed, PhysicsCfg, .bodies = &body, .impulses = &single);
    cli_check((one[2] == CHECK_PIXELS(2)) && (one[3] == 0) && (one[8] == CHECK_PIXELS(2)),
              "an impulse adds itself over the mass to the speed, and its turn over the inertia to the spin");
    // the inertia goes from 4 to 2: the spin of 2 doubles to 4
    const embed_i64 before = 4LL * PHYSICS_ONE;
    one[10] = CHECK_INVERSE_ONE / 2;
    EMBED_CALL(physics_body.spun, PhysicsCfg, .bodies = &body, .inertia = &before);
    cli_check(one[8] == CHECK_PIXELS(4), "a spin keeps its momentum where the inertia halves");
}

// the point `at` of the ragdoll at `x`, `y` with the parent `parent` and the bone mass `mass`, all in whole pixels
static void point_put(unsigned int at, embed_i32 x, embed_i32 y, unsigned int parent, embed_i32 mass)
{
    s_ragdoll.x[at] = CHECK_PIXELS(x);
    s_ragdoll.y[at] = CHECK_PIXELS(y);
    s_ragdoll.target_x[at] = CHECK_PIXELS(x);
    s_ragdoll.target_y[at] = CHECK_PIXELS(y);
    s_ragdoll.parent[at] = (unsigned char)parent;
    s_ragdoll.mass[at] = CHECK_PIXELS(mass);
}

static void mass_checked(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_ragdoll, .val = 0u, .bytes = EMBED_SIZEOF(s_ragdoll));
    // a rod of mass 2 from 0 to 10 pixels: its center is at 5, and its inertia 2 * 100 / 12 = 16.67
    point_put(0u, 0, 0, PHYSICS_NO_PARENT, 0);
    point_put(1u, 10, 0, 0u, 2);
    s_ragdoll.count = 2u;
    PhysicsMass mass = {0};
    EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = &s_ragdoll, .mass_out = &mass);
    cli_check((mass.mass == CHECK_PIXELS(2)) && (mass.inverse_mass == (CHECK_INVERSE_ONE / 2)) &&
                  (mass.x == CHECK_PIXELS(5)) && (mass.y == 0) && near_to(mass.inertia, 1092267, 256),
              "a rod has its mass at its middle and the inertia of a rod about it");
    // a lump of 2 at the root moves the center to 2.5. The inertia is 2 * 2.5^2 + 2 * (100 / 12 + 2.5^2) = 41.67
    s_ragdoll.mass[0] = CHECK_PIXELS(2);
    EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = &s_ragdoll, .mass_out = &mass);
    cli_check((mass.mass == CHECK_PIXELS(4)) && (mass.inverse_mass == (CHECK_INVERSE_ONE / 4)) &&
                  (mass.x == (CHECK_PIXELS(5) / 2)) && near_to(mass.inertia, 2730667, 512) &&
                  near_to(mass.inverse_inertia, 402653, 64),
              "the parallel axis moves the inertia of each part to the center of the whole mass");
    // the targets are the pose: the same mass from them
    PhysicsMass posed = {0};
    EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = &s_ragdoll, .posed = 1, .mass_out = &posed);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = &posed, .other = &mass, .bytes = EMBED_SIZEOF(mass)) == 0,
              "the mass of the pose comes from the targets");
    s_ragdoll.mass[0] = 0;
    s_ragdoll.mass[1] = 0;
    EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = &s_ragdoll, .mass_out = &mass);
    cli_check((mass.mass == 0) && (mass.inverse_mass == 0) && (mass.inverse_inertia == 0) && (mass.x == 0),
              "a ragdoll with no mass has its center at its first point and inverses of 0");
    // a box of 10 by 20 pixels at a density of 0.5: a mass of 100, and an inertia of 100 * (100 + 400) / 12 = 4166.67
    PhysicsBox box = {.left = 0, .top = 0, .right = CHECK_PIXELS(10), .bottom = CHECK_PIXELS(20)};
    EMBED_CALL(physics_body.boxed, PhysicsCfg, .box = &box, .density = PHYSICS_ONE / 2, .mass_out = &mass);
    cli_check((mass.mass == CHECK_PIXELS(100)) && (mass.x == CHECK_PIXELS(5)) && (mass.y == CHECK_PIXELS(10)) &&
                  near_to(mass.inertia, 273066667, 4096) && near_to(mass.inverse_mass, 167772, 1),
              "a box has the mass of its area and the inertia of a box about its middle");
    // A box of 4096 by 4096 pixels has the most mass, 2147483647. The squares of its sides are 8589934592 in 1/256 of a
    // square pixel, which 3072 divides into 2796202 with a rest of 2048
    PhysicsBox large = {.left = 0, .top = 0, .right = CHECK_PIXELS(4096), .bottom = CHECK_PIXELS(4096)};
    EMBED_CALL(physics_body.boxed, PhysicsCfg, .box = &large, .density = PHYSICS_ONE, .mass_out = &mass);
    cli_check((mass.mass == 2147483647) && (mass.inertia == 6004799500364458LL),
              "a box with a side past 1024 pixels has the inertia of a box, and no product wraps");
}

static void turn_checked(void)
{
    // a quarter turn takes a point 10 pixels across onto 10 pixels down, about the center 5, 5
    point_put(0u, 15, 5, PHYSICS_NO_PARENT, 0);
    s_ragdoll.count = 1u;
    EMBED_CALL(physics_body.turned, PhysicsCfg, .ragdoll = &s_ragdoll, .angle = PHYSICS_PI / 2,
               .center_x = CHECK_PIXELS(5), .center_y = CHECK_PIXELS(5));
    cli_check(near_to(s_ragdoll.target_x[0], CHECK_PIXELS(5), 12) &&
                  near_to(s_ragdoll.target_y[0], CHECK_PIXELS(15), 12),
              "a quarter turn takes x onto y");
    // a turn of pi / 6 takes 10 pixels across to 8.660 across and 5 down. Eleven turns round first change nothing
    point_put(0u, 10, 0, PHYSICS_NO_PARENT, 0);
    EMBED_CALL(physics_body.turned, PhysicsCfg, .ragdoll = &s_ragdoll, .angle = (PHYSICS_PI / 6) + (22 * PHYSICS_PI));
    cli_check(near_to(s_ragdoll.target_x[0], 567557, 128) && near_to(s_ragdoll.target_y[0], CHECK_PIXELS(5), 128),
              "a turn of pi / 6 after whole turns gives the cosine and the sine of pi / 6");
    point_put(0u, 10, 0, PHYSICS_NO_PARENT, 0);
    EMBED_CALL(physics_body.turned, PhysicsCfg, .ragdoll = &s_ragdoll, .angle = -(5 * PHYSICS_PI) / 6);
    cli_check(near_to(s_ragdoll.target_x[0], -567557, 128) && near_to(s_ragdoll.target_y[0], CHECK_PIXELS(-5), 128),
              "a turn past a quarter backward folds onto the mirror of the sine");
    // the same turn after 999 whole turns backward: the floor of the turns keeps a large angle below 0 inside a turn
    point_put(0u, 10, 0, PHYSICS_NO_PARENT, 0);
    EMBED_CALL(physics_body.turned, PhysicsCfg, .ragdoll = &s_ragdoll,
               .angle = (-(5 * PHYSICS_PI) / 6) - (1998 * PHYSICS_PI));
    cli_check(near_to(s_ragdoll.target_y[0], CHECK_PIXELS(-5), 8192) && (s_ragdoll.target_x[0] < -CHECK_PIXELS(8)),
              "a large angle below 0 folds by whole turns");
}

static void share_checked(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_ragdoll, .val = 0u, .bytes = EMBED_SIZEOF(s_ragdoll));
    point_put(0u, 0, 0, PHYSICS_NO_PARENT, 0);
    point_put(1u, 0, 10, 0u, 2);
    point_put(2u, 0, 20, 1u, 2);
    s_ragdoll.count = 3u;
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    // point 1 holds half of each bone, 2, and point 2 half of its own, 1: the parent takes 1 / 3 of a move
    cli_check(s_ragdoll.parent_share[2] == (PHYSICS_ONE / 3), "the lighter end of a link takes the more of its move");
    s_ragdoll.mass[1] = 0;
    s_ragdoll.mass[2] = 0;
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    cli_check((s_ragdoll.parent_share[1] == (PHYSICS_ONE / 2)) && (s_ragdoll.parent_share[2] == (PHYSICS_ONE / 2)),
              "two ends with no mass share a move by half");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    impulse_checked();
    mass_checked();
    turn_checked();
    share_checked();
    return cli_on_check();
}
