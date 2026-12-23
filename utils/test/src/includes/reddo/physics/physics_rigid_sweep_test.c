// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_sweep_test.c: the check of the bodies with continuous collision. A fast circle stops at a thin wall
// that a discrete one passes. A trigger stops nothing, and neither does a wall that gives no force. A fast body slides
// along a floor and over its seams, and it loses no part of its way there
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_rigid.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)
// 1 kilogram in 31.32
#define CHECK_KILOGRAM (1LL << 32u)
// the gravity of 9.81 units a second at 60 steps, and a contact speed of 3 units a second there
#define CHECK_GRAVITY 17858
#define CHECK_CONTACT_SPEED CHECK_PIXELS(5)
#define CHECK_SURFACES 2u
#define CHECK_PIECES 256u
// the shots of a crowd at one place. Their pairs pass the table of the pairs
#define CHECK_CROWD 140u
#define CHECK_SEGMENTS 40u
#define CHECK_ALL_LAYERS 0xffffffffu
// the gap that a cast leaves at the surface is 1/64 pixel at most
#define CHECK_NEAR (PHYSICS_ONE / 32)

static PhysicsRigid s_rigid;
static PhysicsPiece s_pieces[CHECK_PIECES];
static PhysicsPiece s_fixed[CHECK_SEGMENTS];
// the surface 0 is that of the bodies, and the surface 1 is that of the walls
static PhysicsSurface s_surfaces[CHECK_SURFACES];

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// the box from `left`, `top` to `right`, `bottom`, all in whole pixels
static PhysicsHull box_of(embed_i32 left, embed_i32 top, embed_i32 right, embed_i32 bottom)
{
    return (PhysicsHull){.x = {CHECK_PIXELS(left), CHECK_PIXELS(right), CHECK_PIXELS(right), CHECK_PIXELS(left)},
                         .y = {CHECK_PIXELS(top), CHECK_PIXELS(top), CHECK_PIXELS(bottom), CHECK_PIXELS(bottom)},
                         .count = 4u};
}

static PhysicsHull circle_of(embed_i32 radius)
{
    return (PhysicsHull){.count = 1u, .radius = CHECK_PIXELS(radius)};
}

// a world with no body and the gravity `gravity` down, with no friction
static void world_begun(embed_i32 gravity)
{
    PhysicsRules rules = {.gravity_y = gravity, .contact_speed = CHECK_CONTACT_SPEED, .continuous = 1u};
    for (unsigned int layer = 0u; layer < PHYSICS_LAYERS; layer += 1u)
    {
        rules.matrix[layer] = CHECK_ALL_LAYERS;
    }
    for (unsigned int surface = 0u; surface < CHECK_SURFACES; surface += 1u)
    {
        s_surfaces[surface] = (PhysicsSurface){.send_layers = CHECK_ALL_LAYERS,
                                               .receive_layers = CHECK_ALL_LAYERS,
                                               .layer = surface,
                                               .effector = PHYSICS_NO_EFFECTOR,
                                               .density = PHYSICS_ONE};
    }
    EMBED_CALL(physics_rigid.begun, PhysicsRigidCfg, .rigid = &s_rigid, .rules = &rules);
    s_rigid.pieces = s_pieces;
    s_rigid.surfaces = s_surfaces;
    s_rigid.fixed = s_fixed;
}

// A row more of the type `type` with the hull `hull` and the surface `surface`, at `x`, `y` in whole pixels. It has 1
// kilogram and continuous collision. The answer is the row
static unsigned int row_made(unsigned int type, PhysicsHull hull, unsigned int surface, embed_i32 x, embed_i32 y)
{
    const unsigned int row = s_rigid.count;
    s_rigid.count += 1u;
    s_pieces[row] = (PhysicsPiece){.hull = hull, .surface = surface};
    s_rigid.type[row] = type;
    s_rigid.flags[row] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED | PHYSICS_RIGID_CONTINUOUS;
    s_rigid.serial[row] = 10u + row;
    s_rigid.piece_first[row] = row;
    s_rigid.piece_count[row] = 1u;
    s_rigid.x[row] = CHECK_PIXELS(x);
    s_rigid.y[row] = CHECK_PIXELS(y);
    s_rigid.cosine[row] = CHECK_FINE;
    s_rigid.gravity_scale[row] = PHYSICS_ONE;
    s_rigid.linear_kept[row] = CHECK_FINE;
    s_rigid.angular_kept[row] = CHECK_FINE;
    s_rigid.island[row] = row;
    (void)EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = row,
                     .given = PHYSICS_RIGID_GIVEN_MASS | PHYSICS_RIGID_GIVEN_CENTER, .mass = CHECK_KILOGRAM);
    return row;
}

static void stepped(unsigned int count)
{
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(physics_rigid.stepped, PhysicsRigidCfg, .rigid = &s_rigid);
    }
}

// a circle of 5 pixels at 0, 0 with a speed of 200 pixels a step as the row 0, and a wall from 100 to 104 as the row 1
static void shot_made(void)
{
    world_begun(0);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(5), 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(100, -200, 104, 200), 1u, 0, 0);
    s_rigid.hspeed[0] = CHECK_PIXELS(200);
}

static void walls_checked(void)
{
    shot_made();
    s_rigid.flags[0] &= ~PHYSICS_RIGID_CONTINUOUS;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "a discrete circle is past the wall after one step");
    shot_made();
    stepped(1u);
    cli_check(near_to(s_rigid.x[0], CHECK_PIXELS(95), CHECK_NEAR) && (s_rigid.y[0] == 0) &&
                  (s_rigid.hspeed[0] == CHECK_PIXELS(200)),
              "a continuous circle is at the wall after one step, and it keeps its speed");
    stepped(1u);
    cli_check(near_to(s_rigid.hspeed[0], 0, 640), "the next step takes its speed");
    stepped(8u);
    cli_check(near_to(s_rigid.x[0], CHECK_PIXELS(95), PHYSICS_ONE - 1), "after 10 steps it is below 96");
    shot_made();
    s_rigid.rules.continuous = 0u;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "with no continuous collision in the rules it passes");
    shot_made();
    s_surfaces[1].trigger = 1u;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "a trigger in the way stops nothing");
    shot_made();
    s_rigid.rules.matrix[0] = 1u;
    s_rigid.rules.matrix[1] = 0u;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "a layer that the circle does not hit stops nothing");
    shot_made();
    s_surfaces[0].receive_layers = 1u;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "a wall whose force the circle does not receive stops nothing");
    shot_made();
    s_rigid.type[0] = PHYSICS_RIGID_KINEMATIC;
    s_rigid.flags[0] |= PHYSICS_RIGID_FULL_CONTACTS;
    stepped(1u);
    cli_check(s_rigid.x[0] == CHECK_PIXELS(200), "no wall stops a kinematic circle, as no force moves it");
}

static void nearest_checked(void)
{
    // the wall from 100 to 104 as the ground, and a box at 60 that a force can move
    world_begun(0);
    s_fixed[0] = (PhysicsPiece){.hull = box_of(100, -200, 104, 200), .surface = 1u};
    s_rigid.fixed_count = 1u;
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(5), 0u, 0, 0);
    s_rigid.hspeed[0] = CHECK_PIXELS(200);
    stepped(1u);
    cli_check(near_to(s_rigid.x[0], CHECK_PIXELS(95), CHECK_NEAR), "the ground stops a fast circle");
    world_begun(0);
    s_rigid.fixed_count = 1u;
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(5), 0u, 0, 0);
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(-10, -10, 10, 10), 1u, 60, 0);
    s_rigid.hspeed[0] = CHECK_PIXELS(200);
    stepped(1u);
    cli_check(near_to(s_rigid.x[0], CHECK_PIXELS(45), CHECK_NEAR) && (s_rigid.x[box] == CHECK_PIXELS(60)),
              "the nearest of two bodies in the way stops it");
    stepped(1u);
    cli_check(near_to(s_rigid.hspeed[0] + s_rigid.hspeed[box], CHECK_PIXELS(200), 64) &&
                  (s_rigid.x[box] < CHECK_PIXELS(91)) && (s_rigid.hspeed[box] > CHECK_PIXELS(90)),
              "the next step shares the speed of the two, and the wall stops the box");
    // A rod at 45 degrees with a width of 2.8 pixels falls at 15 pixels a step. Its end is at 36, and the floor is from
    // 45 to 47. Its box is 72 pixels wide
    world_begun(0);
    const PhysicsHull rod = {.x = {CHECK_PIXELS(-36), CHECK_PIXELS(-34), CHECK_PIXELS(36), CHECK_PIXELS(34)},
                             .y = {CHECK_PIXELS(-34), CHECK_PIXELS(-36), CHECK_PIXELS(34), CHECK_PIXELS(36)},
                             .count = 4u};
    (void)row_made(PHYSICS_RIGID_DYNAMIC, rod, 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(-200, 45, 200, 47), 1u, 0, 0);
    s_rigid.vspeed[0] = CHECK_PIXELS(15);
    stepped(1u);
    cli_check(near_to(s_rigid.y[0], CHECK_PIXELS(9), CHECK_NEAR), "a thin rod at 45 degrees stops at a thin floor");
}

static void thin_checked(void)
{
    // a rod with no width that falls along itself at 200 pixels a step, and a floor from 100 to 104
    world_begun(0);
    const PhysicsHull rod = {.y = {CHECK_PIXELS(-10), CHECK_PIXELS(10)}, .count = 2u};
    (void)row_made(PHYSICS_RIGID_DYNAMIC, rod, 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(-200, 100, 200, 104), 1u, 0, 0);
    s_rigid.vspeed[0] = CHECK_PIXELS(200);
    stepped(1u);
    cli_check(near_to(s_rigid.y[0], CHECK_PIXELS(90), CHECK_NEAR), "a rod with no width stops at a floor");
    // a rod that lies goes along itself at a wall
    world_begun(0);
    const PhysicsHull flat = {.x = {CHECK_PIXELS(-10), CHECK_PIXELS(10)}, .count = 2u};
    (void)row_made(PHYSICS_RIGID_DYNAMIC, flat, 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(100, -200, 104, 200), 1u, 0, 0);
    s_rigid.hspeed[0] = CHECK_PIXELS(200);
    stepped(1u);
    cli_check(near_to(s_rigid.x[0], CHECK_PIXELS(90), CHECK_NEAR), "a flat rod stops at a wall");
}

static void slides_checked(void)
{
    // a circle that comes down on a floor at 60 pixels a step across and 120 down
    world_begun(CHECK_GRAVITY);
    const unsigned int ball = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(20), 0u, 0, -200);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(-1000, 0, 9000, 4), 1u, 0, 0);
    s_rigid.hspeed[ball] = CHECK_PIXELS(60);
    s_rigid.vspeed[ball] = CHECK_PIXELS(120);
    stepped(20u);
    // the step of the impact loses a part of its way, and each other step has its whole way
    cli_check((s_rigid.x[ball] > CHECK_PIXELS(1140)) && near_to(s_rigid.y[ball], CHECK_PIXELS(-20), PHYSICS_ONE - 1),
              "a fast circle that lands slides on along the floor");
    // a floor of segments of 100 pixels from 0 to 4000 at 0, as one edge, and a box at 60 pixels a step on it
    world_begun(CHECK_GRAVITY);
    s_surfaces[1].edge = 1u;
    for (unsigned int at = 0u; at < CHECK_SEGMENTS; at += 1u)
    {
        // a place below 40 fits a value with a sign
        const embed_i32 left = CHECK_PIXELS(100 * (embed_i32)at);
        s_fixed[at] = (PhysicsPiece){.hull = {.x = {left, left + CHECK_PIXELS(100)}, .count = 2u},
                                     .surface = 1u,
                                     .ghosts = ((at > 0u) ? 1u : 0u) | ((at < (CHECK_SEGMENTS - 1u)) ? 2u : 0u),
                                     .ghost = {{left - CHECK_PIXELS(100), 0}, {left + CHECK_PIXELS(200), 0}}};
    }
    s_rigid.fixed_count = CHECK_SEGMENTS;
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(-20, -20, 20, 20), 0u, 130, -20);
    s_rigid.hspeed[box] = CHECK_PIXELS(60);
    stepped(60u);
    cli_check(near_to(s_rigid.x[box], CHECK_PIXELS(130 + 3600), CHECK_NEAR) &&
                  near_to(s_rigid.y[box], CHECK_PIXELS(-20), PHYSICS_ONE - 1),
              "a fast box goes over the seams of a level edge and loses no part of its way");
    // the same edge stops a box that falls on it at 100 pixels a step, over a seam
    s_rigid.x[box] = CHECK_PIXELS(195);
    s_rigid.y[box] = CHECK_PIXELS(-90);
    s_rigid.hspeed[box] = 0;
    s_rigid.vspeed[box] = CHECK_PIXELS(100);
    stepped(1u);
    cli_check(near_to(s_rigid.y[box], CHECK_PIXELS(-20), CHECK_NEAR), "a fast box that falls on a seam stops there");
}

// a crowd of shots at one place, on a layer that does not hit itself, against a body that moves
static void crowds_checked(void)
{
    world_begun(0);
    s_rigid.rules.matrix[0] = ~1u;
    for (unsigned int at = 0u; at < CHECK_CROWD; at += 1u)
    {
        const unsigned int row = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(5), 0u, 0, 0);
        s_rigid.hspeed[row] = CHECK_PIXELS(200);
    }
    (void)row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, -200, 104, 200), 1u, 0, 0);
    stepped(1u);
    unsigned int stopped = 0u;
    for (unsigned int row = 0u; row < CHECK_CROWD; row += 1u)
    {
        stopped += near_to(s_rigid.x[row], CHECK_PIXELS(95), CHECK_NEAR) ? 1u : 0u;
    }
    cli_check((stopped == CHECK_CROWD) && (s_rigid.refused == 0u), "each shot of a crowd stops at a body on its way");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    walls_checked();
    nearest_checked();
    thin_checked();
    slides_checked();
    crowds_checked();
    return cli_on_check();
}
