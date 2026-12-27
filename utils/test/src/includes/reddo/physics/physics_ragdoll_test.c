// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_test.c: the check of the ragdoll against numbers worked out by hand. A point at its target stays. A
// drive with the critical damping comes to its target with no overshoot, and a drive with little damping overshoots.
// A drive with the whole stiffness is rigid.
// A drive follows a target that moves with no lag. A link keeps its length, and the two ends share a throw.
//
// Gravity pulls a point onto the floor and onto a tile. A point that hits the floor comes back by its restitution.
// Static friction holds a slow point on the floor, and dynamic friction slows a fast point by its share of gravity.
//
// A joint limit holds the bone of a joint inside its angles, and a mirrored ragdoll mirrors its limits. The limits of a
// set of poses are the range of each joint and a margin. A stiff ragdoll stands as its pose stands, and a slack ragdoll
// falls flat
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics.h"
#include "../../../ui/cli/cli_check.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)

// the ragdoll of each check, made again by each check
static PhysicsRagdoll s_ragdoll;

// a grid of 8 by 8 tiles of 16 pixels, with a floor along row 7
static unsigned char s_grid[64];
static unsigned char s_grid_down[64];

// The point `at` at rest at `x`, `y` in pixels, with its target there, linked to `parent`
static void point_put(unsigned int at, embed_i32 x, embed_i32 y, unsigned int parent)
{
    s_ragdoll.x[at] = CHECK_PIXELS(x);
    s_ragdoll.y[at] = CHECK_PIXELS(y);
    s_ragdoll.x_previous[at] = CHECK_PIXELS(x);
    s_ragdoll.y_previous[at] = CHECK_PIXELS(y);
    s_ragdoll.target_x[at] = CHECK_PIXELS(x);
    s_ragdoll.target_y[at] = CHECK_PIXELS(y);
    s_ragdoll.target_x_previous[at] = CHECK_PIXELS(x);
    s_ragdoll.target_y_previous[at] = CHECK_PIXELS(y);
    // the parent of a point is below PHYSICS_POINTS, or PHYSICS_NO_PARENT, which a byte holds
    s_ragdoll.parent[at] = (unsigned char)parent;
}

// whether `value` lies within `reach` of `expected`
static int near_to(embed_i32 value, embed_i32 expected, embed_i32 reach)
{
    const embed_i32 apart = value - expected;
    return (apart <= reach) && (apart >= -reach);
}

// The angle in radians of the bone from `parent` to `at` from the bone from `base` to `parent`
static double bend_of(unsigned int base, unsigned int parent, unsigned int at)
{
    const double reference_x = (double)(s_ragdoll.x[parent] - s_ragdoll.x[base]);
    const double reference_y = (double)(s_ragdoll.y[parent] - s_ragdoll.y[base]);
    const double bone_x = (double)(s_ragdoll.x[at] - s_ragdoll.x[parent]);
    const double bone_y = (double)(s_ragdoll.y[at] - s_ragdoll.y[parent]);
    return arith_atan2((reference_x * bone_y) - (reference_y * bone_x),
                       (reference_x * bone_x) + (reference_y * bone_y));
}

// One point pulled toward a target 10 pixels away by the stiffness `stiffness` and the damping ratio `ratio`. The
// answer is the most place across that the point reaches in 60 steps, and `last_out` takes its place after them
static embed_i32 drive_most(embed_i32 stiffness, embed_i32 ratio, embed_i32 *last_out)
{
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    s_ragdoll.target_x[0] = CHECK_PIXELS(10);
    s_ragdoll.target_x_previous[0] = CHECK_PIXELS(10);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    embed_i32 most = 0;
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = stiffness,
                   .damping_ratio = ratio);
        most = (s_ragdoll.x[0] > most) ? s_ragdoll.x[0] : most;
    }
    *last_out = s_ragdoll.x[0];
    return most;
}

static void point_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 7, 9, PHYSICS_NO_PARENT);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = PHYSICS_ONE / 4,
               .damping_ratio = PHYSICS_ONE);
    cli_check((s_ragdoll.x[0] == CHECK_PIXELS(7)) && (s_ragdoll.y[0] == CHECK_PIXELS(9)),
              "a point at rest at its target stays");
    embed_i32 last = 0;
    const embed_i32 critical = drive_most(PHYSICS_ONE / 2, PHYSICS_ONE, &last);
    // the shares cut toward 0, and the drive can stop a few parts of 65536 past its target
    cli_check((critical <= (CHECK_PIXELS(10) + (PHYSICS_ONE / 256))) &&
                  near_to(last, CHECK_PIXELS(10), PHYSICS_ONE / 16),
              "a drive with the critical damping comes to its target with no overshoot");
    const embed_i32 loose = drive_most(PHYSICS_ONE / 2, PHYSICS_ONE / 10, &last);
    cli_check(loose > (CHECK_PIXELS(10) + PHYSICS_ONE), "a drive with a tenth of the critical damping overshoots");
    const embed_i32 rigid = drive_most(PHYSICS_ONE, PHYSICS_ONE / 10, &last);
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    s_ragdoll.target_x[0] = CHECK_PIXELS(10);
    s_ragdoll.target_x_previous[0] = CHECK_PIXELS(10);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = PHYSICS_ONE,
               .damping_ratio = PHYSICS_ONE / 10);
    cli_check((s_ragdoll.x[0] == CHECK_PIXELS(10)) && (rigid == CHECK_PIXELS(10)) && (last == CHECK_PIXELS(10)),
              "a drive with the whole stiffness is rigid: it comes to its target in one step and stays");
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        s_ragdoll.target_x_previous[0] = s_ragdoll.target_x[0];
        s_ragdoll.target_x[0] += CHECK_PIXELS(2);
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = PHYSICS_ONE / 2,
                   .damping_ratio = PHYSICS_ONE);
    }
    cli_check(near_to(s_ragdoll.x[0], s_ragdoll.target_x[0], PHYSICS_ONE / 16),
              "a drive follows a target that moves 2 pixels for each step with no lag");
}

static void link_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 2u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    point_put(1u, 10, 0, 0u);
    s_ragdoll.rest[1] = CHECK_PIXELS(10);
    s_ragdoll.x_previous[1] = CHECK_PIXELS(5);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll);
    cli_check((s_ragdoll.x[0] == (CHECK_PIXELS(5) / 2)) && (s_ragdoll.x[1] == (CHECK_PIXELS(25) / 2)),
              "a throw of one end of a link of 10 pixels at 5 pixels moves both ends 2.5 pixels");
}

static void floor_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    for (unsigned int step = 0u; step < 3u; step += 1u)
    {
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .pull_y = PHYSICS_ONE,
                   .floor = CHECK_PIXELS(5) / 2);
    }
    cli_check(s_ragdoll.y[0] == (CHECK_PIXELS(5) / 2), "gravity pulls a point onto the floor, and the floor stops it");
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_grid[56u + at] = 1u;
        s_grid_down[(at * 8u) + 7u] = 1u;
    }
    const PhysicsTiles tiles = {.solid = s_grid,
                                .solid_down = s_grid_down,
                                .columns = 8u,
                                .rows = 8u,
                                .width = CHECK_PIXELS(16),
                                .height = CHECK_PIXELS(16)};
    point_put(0u, 40, 100, PHYSICS_NO_PARENT);
    s_ragdoll.y_previous[0] = CHECK_PIXELS(80);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .tiles = &tiles);
    cli_check(s_ragdoll.y[0] == (CHECK_PIXELS(112) - 1), "a point that falls 20 pixels stops on the top of a tile");
    point_put(0u, 0, 96, PHYSICS_NO_PARENT);
    s_ragdoll.y_previous[0] = CHECK_PIXELS(88);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .restitution = PHYSICS_ONE / 2,
               .floor = CHECK_PIXELS(100));
    cli_check((s_ragdoll.y[0] - s_ragdoll.y_previous[0]) == -CHECK_PIXELS(4),
              "a point that hits the floor at 8 pixels for each step comes back at 4");
}

static void friction_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 1u};
    point_put(0u, 20, 50, PHYSICS_NO_PARENT);
    s_ragdoll.x_previous[0] = CHECK_PIXELS(20) - (PHYSICS_ONE / 10);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .pull_y = PHYSICS_ONE,
               .static_friction = PHYSICS_ONE, .floor = CHECK_PIXELS(50));
    cli_check((s_ragdoll.x[0] == CHECK_PIXELS(20)) && (s_ragdoll.x_previous[0] == CHECK_PIXELS(20)),
              "static friction holds a point that slides a tenth of a pixel for each step on the floor");
    point_put(0u, 20, 50, PHYSICS_NO_PARENT);
    s_ragdoll.x_previous[0] = CHECK_PIXELS(16);
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .pull_y = PHYSICS_ONE,
               .static_friction = PHYSICS_ONE, .dynamic_friction = PHYSICS_ONE / 2, .floor = CHECK_PIXELS(50));
    cli_check((s_ragdoll.x[0] - s_ragdoll.x_previous[0]) == ((CHECK_PIXELS(7)) / 2),
              "dynamic friction takes half of the gravity off a slide of 4 pixels for each step");
}

// A chain of three points from 0, 0 along x, with its tip bent a quarter turn down. The joint of the tip has the
// limits `low` and `high` where `limited` is 1. The answer is the bend of the tip after one step
static double limit_bend(embed_i32 low, embed_i32 high, int limited, int mirrored)
{
    s_ragdoll = (PhysicsRagdoll){.count = 3u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    point_put(1u, 10, 0, 0u);
    point_put(2u, 10, 10, 1u);
    s_ragdoll.target_x[2] = CHECK_PIXELS(20);
    s_ragdoll.target_y[2] = 0;
    s_ragdoll.target_x_previous[2] = CHECK_PIXELS(20);
    s_ragdoll.target_y_previous[2] = 0;
    s_ragdoll.rest[1] = CHECK_PIXELS(10);
    s_ragdoll.rest[2] = CHECK_PIXELS(10);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    s_ragdoll.low[2] = low;
    s_ragdoll.high[2] = high;
    s_ragdoll.limited = limited ? (1u << 2u) : 0u;
    EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .mirrored = mirrored);
    return bend_of(0u, 1u, 2u);
}

static void limit_checked(void)
{
    const double held = limit_bend(-PHYSICS_ONE / 10, PHYSICS_ONE / 10, 1, 0);
    cli_check((held <= 0.11) && (held >= -0.11),
              "a limit of a tenth of a radian either way holds a tip bent a quarter turn");
    const double free = limit_bend(-PHYSICS_ONE / 10, PHYSICS_ONE / 10, 0, 0);
    cli_check(free > 1.2, "a joint with no limit stays bent near a quarter turn");
    const double mirrored = limit_bend(-(PHYSICS_ONE * 3) / 10, -(PHYSICS_ONE * 2) / 10, 1, 1);
    // the turn onto a limit gives the tip a speed, and the tip comes to rest inside the limits
    cli_check(
        (mirrored <= 0.31) && (mirrored >= 0.19),
        "a mirrored ragdoll mirrors the limits of -0.3 to -0.2 radians to 0.2 to 0.3, and holds the tip inside them");
}

// The limits of three poses of a chain from 0, 0 along x, whose tip bends 0, 0.2 and -0.1 radians, with a margin of
// 0.05 radians. Then a margin of 4 radians passes a whole turn, and the joint takes no limit
static void limited_checked(void)
{
    static embed_i32 poses[3u * PHYSICS_POINTS * 2u];
    const double bends[3] = {0.0, 0.2, -0.1};
    for (unsigned int pose = 0u; pose < 3u; pose += 1u)
    {
        embed_i32 *const place = &poses[pose * PHYSICS_POINTS * 2u];
        place[2] = CHECK_PIXELS(10);
        place[4] = CHECK_PIXELS(10) + (embed_i32)arith_round_whole(arith_cos(bends[pose]) * 655360.0);
        place[5] = (embed_i32)arith_round_whole(arith_sin(bends[pose]) * 655360.0);
    }
    s_ragdoll = (PhysicsRagdoll){.count = 3u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    point_put(1u, 10, 0, 0u);
    point_put(2u, 20, 0, 1u);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    EMBED_CALL(physics_ragdoll.limited, PhysicsCfg, .ragdoll = &s_ragdoll, .poses = poses, .count = 3u,
               .margin = PHYSICS_ONE / 20);
    const embed_i32 low = (embed_i32)arith_round_whole(-0.15 * 65536.0);
    const embed_i32 high = (embed_i32)arith_round_whole(0.25 * 65536.0);
    cli_check((s_ragdoll.limited == (1u << 2u)) && near_to(s_ragdoll.low[2], low, 32) &&
                  near_to(s_ragdoll.high[2], high, 32),
              "the limits of a tip that bends from -0.1 to 0.2 radians, with a margin of 0.05, are -0.15 and 0.25");
    EMBED_CALL(physics_ragdoll.limited, PhysicsCfg, .ragdoll = &s_ragdoll, .poses = poses, .count = 3u,
               .margin = PHYSICS_ONE * 4);
    cli_check(s_ragdoll.limited == 0u, "a range and a margin past a whole turn give no limit");
}

static void ragdoll_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 2u};
    point_put(0u, 50, 20, PHYSICS_NO_PARENT);
    point_put(1u, 50, 30, 0u);
    s_ragdoll.rest[1] = CHECK_PIXELS(10);
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    for (unsigned int step = 0u; step < 120u; step += 1u)
    {
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = PHYSICS_ONE / 2,
                   .damping_ratio = PHYSICS_ONE, .pull_y = PHYSICS_ONE / 5, .floor = CHECK_PIXELS(60));
    }
    cli_check(near_to(s_ragdoll.y[0], CHECK_PIXELS(20), PHYSICS_ONE / 32) &&
                  near_to(s_ragdoll.y[1], CHECK_PIXELS(30), PHYSICS_ONE / 32) && (s_ragdoll.x[0] == CHECK_PIXELS(50)) &&
                  (s_ragdoll.x[1] == CHECK_PIXELS(50)),
              "a stiff ragdoll stands at its pose, and its springs hold the gravity of the body");
    s_ragdoll.x[1] += PHYSICS_ONE;
    for (unsigned int step = 0u; step < 240u; step += 1u)
    {
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .pull_y = PHYSICS_ONE / 5,
                   .floor = CHECK_PIXELS(60));
    }
    const embed_i32 across = s_ragdoll.x[1] - s_ragdoll.x[0];
    cli_check((s_ragdoll.y[0] == CHECK_PIXELS(60)) && (s_ragdoll.y[1] == CHECK_PIXELS(60)) &&
                  near_to((across < 0) ? -across : across, CHECK_PIXELS(10), PHYSICS_ONE / 8),
              "a slack ragdoll falls flat on the floor, and its link keeps 10 pixels");
}

static void bent_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 3u};
    point_put(0u, 0, 0, PHYSICS_NO_PARENT);
    point_put(1u, 10, 0, 0u);
    point_put(2u, 20, 0, 1u);
    s_ragdoll.rest[1] = CHECK_PIXELS(10);
    s_ragdoll.rest[2] = CHECK_PIXELS(10);
    for (unsigned int at = 1u; at < 3u; at += 1u)
    {
        s_ragdoll.y[at] = s_ragdoll.x[at];
        s_ragdoll.x[at] = 0;
        s_ragdoll.y_previous[at] = s_ragdoll.y[at];
        s_ragdoll.x_previous[at] = 0;
    }
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = PHYSICS_ONE / 4,
                   .falloff = PHYSICS_ONE, .damping_ratio = PHYSICS_ONE);
    }
    const double bend = bend_of(0u, 1u, 2u);
    cli_check((s_ragdoll.x[1] > CHECK_PIXELS(9)) && (bend < 0.05) && (bend > -0.05),
              "a joint on the root swings to the pose in 60 steps, and the tip keeps the straight bend of its pose");
}

// The batches of a body of 20 points. It has a spine of 4 from the root, and four limbs of 4 from the root and the top
// of the spine. No two joints of a batch meet, and the batches hold each joint once
static void batch_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 20u};
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        const unsigned int limb = (at < 4u) ? 0u : ((at - 4u) / 4u);
        const unsigned int first = (at < 4u) ? 0u : (4u + (limb * 4u));
        const unsigned int start = (limb < 2u) ? 0u : 3u;
        const unsigned int parent = (at == 0u) ? PHYSICS_NO_PARENT : ((at == first) ? start : (at - 1u));
        point_put(at, 100 + (embed_i32)(at * 3u), 80 - (embed_i32)(at * 2u), parent);
        s_ragdoll.upright[at] = (unsigned char)(at < 4u);
    }
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    embed_u32 seen = 0u;
    int apart = 1;
    unsigned int first = 0u;
    for (unsigned int batch = 0u; batch < s_ragdoll.batches; batch += 1u)
    {
        embed_u32 touched = 0u;
        for (unsigned int joint = first; joint < s_ragdoll.batch_end[batch]; joint += 1u)
        {
            const unsigned int at = s_ragdoll.order[joint];
            const embed_u32 points = (1u << at) | (1u << s_ragdoll.parent[at]);
            apart = apart && ((touched & points) == 0u) && ((seen & (1u << at)) == 0u);
            touched |= points;
            seen |= 1u << at;
        }
        apart = apart && ((s_ragdoll.batch_end[batch] - first) <= PHYSICS_LANES);
        first = s_ragdoll.batch_end[batch];
    }
    cli_check(apart && (seen == 0x000ffffeu), "each joint is in one batch, and no two joints of a batch share a point");
    cli_check(
        (s_ragdoll.base[4] == 1u) && (s_ragdoll.base[5] == 0u) && (s_ragdoll.base[1] == PHYSICS_NO_PARENT),
        "a joint on the root takes the upright child of the root as its base, and a deeper joint its grandparent");
}

// The body of the batch check stepped 60 times by the vector form and by the scalar form. It starts off its pose,
// with a floor, tiles, limits, friction, restitution and wind. Its mirror changes at the half. The two give the same
// places to the bit
static void lanes_checked(void)
{
    batch_checked();
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        s_ragdoll.x[at] += CHECK_PIXELS((int)(at % 5u)) - (PHYSICS_ONE / 3);
        s_ragdoll.y[at] -= CHECK_PIXELS((int)(at % 3u)) + (PHYSICS_ONE / 7);
        s_ragdoll.rest[at] = (at == 0u) ? 0 : CHECK_PIXELS(4);
        s_ragdoll.mass[at] = CHECK_PIXELS(1 + (int)(at % 4u));
        s_ragdoll.low[at] = -(PHYSICS_ONE * (embed_i32)(1u + (at % 3u))) / 4;
        s_ragdoll.high[at] = (PHYSICS_ONE * (embed_i32)(1u + (at % 2u))) / 3;
    }
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = &s_ragdoll);
    s_ragdoll.limited = 0x000aa5a0u;
    PhysicsRagdoll scalar = s_ragdoll;
    const PhysicsTiles tiles = {.solid = s_grid,
                                .solid_down = s_grid_down,
                                .columns = 8u,
                                .rows = 8u,
                                .width = CHECK_PIXELS(16),
                                .height = CHECK_PIXELS(16)};
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        const embed_i32 stiffness = (step < 30u) ? (PHYSICS_ONE * 9) / 10 : 0;
        const int mirrored = step >= 30u;
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = &s_ragdoll, .stiffness = stiffness,
                   .falloff = (PHYSICS_ONE * 17) / 20, .damping_ratio = (PHYSICS_ONE * 3) / 5,
                   .pull_x = PHYSICS_ONE / 50, .pull_y = PHYSICS_ONE / 4, .static_friction = (PHYSICS_ONE * 4) / 5,
                   .dynamic_friction = PHYSICS_ONE / 2, .restitution = PHYSICS_ONE / 5, .tiles = &tiles,
                   .floor = CHECK_PIXELS(90), .mirrored = mirrored);
        EMBED_CALL(physics_ragdoll.stepped_scalar, PhysicsCfg, .ragdoll = &scalar, .stiffness = stiffness,
                   .falloff = (PHYSICS_ONE * 17) / 20, .damping_ratio = (PHYSICS_ONE * 3) / 5,
                   .pull_x = PHYSICS_ONE / 50, .pull_y = PHYSICS_ONE / 4, .static_friction = (PHYSICS_ONE * 4) / 5,
                   .dynamic_friction = PHYSICS_ONE / 2, .restitution = PHYSICS_ONE / 5, .tiles = &tiles,
                   .floor = CHECK_PIXELS(90), .mirrored = mirrored);
    }
    const int same =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_ragdoll, .other = &scalar, .bytes = EMBED_SIZEOF(scalar)) == 0;
    cli_check(same, "the lanes and the scalar form give the same places over 60 steps, stiff and then limp");
}

// A leg of two bones of 20 pixels straight down from 100, 100, with a foot 5 pixels under its end. A reach to 124, 100
// puts the end there, and the knee goes 12 pixels along and 16 pixels up, on the side of the bend. A reach to 200, 100
// is past the leg, and the leg points at it. The foot moves as the end moves
static void reach_checked(void)
{
    s_ragdoll = (PhysicsRagdoll){.count = 4u};
    point_put(0u, 100, 100, PHYSICS_NO_PARENT);
    point_put(1u, 100, 120, 0u);
    point_put(2u, 100, 140, 1u);
    point_put(3u, 100, 145, 2u);
    PhysicsReach reach = {.root = 0u,
                          .joint = 1u,
                          .end = 2u,
                          .target_x = CHECK_PIXELS(124),
                          .target_y = CHECK_PIXELS(100),
                          .mix = PHYSICS_ONE,
                          .bend = 1};
    EMBED_CALL(physics_ragdoll.reached, PhysicsCfg, .ragdoll = &s_ragdoll, .reaches = &reach, .count = 1u);
    cli_check((s_ragdoll.target_x[2] == CHECK_PIXELS(124)) && (s_ragdoll.target_y[2] == CHECK_PIXELS(100)) &&
                  (s_ragdoll.target_x[1] == CHECK_PIXELS(112)) && (s_ragdoll.target_y[1] == CHECK_PIXELS(84)) &&
                  (s_ragdoll.target_x[3] == CHECK_PIXELS(124)) && (s_ragdoll.target_y[3] == CHECK_PIXELS(105)),
              "a reach of two bones puts the end on its place and the knee at 12 along and 16 up");
    reach.target_x = CHECK_PIXELS(200);
    EMBED_CALL(physics_ragdoll.reached, PhysicsCfg, .ragdoll = &s_ragdoll, .reaches = &reach, .count = 1u);
    cli_check((s_ragdoll.target_x[2] == CHECK_PIXELS(140)) && (s_ragdoll.target_y[2] == CHECK_PIXELS(100)) &&
                  (s_ragdoll.target_x[1] == CHECK_PIXELS(120)) && (s_ragdoll.target_y[1] == CHECK_PIXELS(100)),
              "a reach past the length of the leg points the leg straight at its place");
    reach.target_x = CHECK_PIXELS(100);
    const PhysicsRagdoll before = s_ragdoll;
    EMBED_CALL(physics_ragdoll.reached, PhysicsCfg, .ragdoll = &s_ragdoll, .reaches = &reach, .count = 1u);
    const int still =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_ragdoll, .other = &before, .bytes = EMBED_SIZEOF(before)) == 0;
    cli_check(still, "a reach whose place is on its root moves nothing");
}

// The body of the batch check with five reaches: one on each limb of two bones, and one of one bone on the spine.
// The reach on the spine carries the two upper limbs, and it meets their reaches. Each of 40 calls moves the places,
// and the vector form and the scalar form give the same targets to the bit
static void reach_lanes_checked(void)
{
    batch_checked();
    PhysicsRagdoll scalar = s_ragdoll;
    PhysicsReach reaches[5] = {
        {.root = 4u, .joint = 5u, .end = 6u, .mix = PHYSICS_ONE, .bend = 1},
        {.root = 2u, .joint = PHYSICS_NO_PARENT, .end = 3u, .mix = PHYSICS_ONE / 2, .bend = 1},
        {.root = 8u, .joint = 9u, .end = 10u, .mix = PHYSICS_ONE, .softness = CHECK_PIXELS(2), .bend = -1},
        {.root = 12u, .joint = 13u, .end = 14u, .mix = (PHYSICS_ONE * 3) / 4, .bend = 1},
        {.root = 16u, .joint = 17u, .end = 18u, .mix = PHYSICS_ONE, .softness = CHECK_PIXELS(1), .bend = 1},
    };
    for (unsigned int call = 0u; call < 40u; call += 1u)
    {
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            const unsigned int root = reaches[at].root;
            const embed_i32 swing = (embed_i32)(((call * 7u) + (at * 13u)) % 29u) - 14;
            reaches[at].target_x = s_ragdoll.target_x[root] + CHECK_PIXELS(swing) + (PHYSICS_ONE / 5);
            reaches[at].target_y = s_ragdoll.target_y[root] + CHECK_PIXELS(swing / 2) - (PHYSICS_ONE / 9);
        }
        EMBED_CALL(physics_ragdoll.reached, PhysicsCfg, .ragdoll = &s_ragdoll, .reaches = reaches, .count = 5u);
        EMBED_CALL(physics_ragdoll.reached_scalar, PhysicsCfg, .ragdoll = &scalar, .reaches = reaches, .count = 5u);
    }
    const int same =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_ragdoll, .other = &scalar, .bytes = EMBED_SIZEOF(scalar)) == 0;
    const int moved = s_ragdoll.target_x[19] != (CHECK_PIXELS(100 + 57));
    cli_check(same && moved, "the lanes and the scalar form give the same targets over 40 calls of five reaches");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    point_checked();
    link_checked();
    floor_checked();
    friction_checked();
    limit_checked();
    limited_checked();
    ragdoll_checked();
    bent_checked();
    lanes_checked();
    reach_checked();
    reach_lanes_checked();
    return cli_on_check();
}
