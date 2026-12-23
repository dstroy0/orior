// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_effector_test.c: the check of the effectors, against numbers worked out by hand. An area and a point push a
// box, and a fluid carries it. A platform lets a box through from below and holds it from above. A belt takes a box
// along. The part of a hull under a level has its area, its mass and its center
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_effector.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)
// 1 kilogram in 31.32
#define CHECK_KILOGRAM (1LL << 32u)
// the gravity of 9.81 units a second at 60 steps, a contact speed of 3 units a second, and a force of 10 newtons there
#define CHECK_GRAVITY 17858
#define CHECK_CONTACT_SPEED CHECK_PIXELS(5)
#define CHECK_NEWTONS 4660337LL
// the speed that 10 newtons give 1 kilogram in a step
#define CHECK_PUSH 18204
#define CHECK_QUARTER 102944
#define CHECK_STEPS 60u
#define CHECK_SURFACES 4u
#define CHECK_PIECES 8u
#define CHECK_ALL_LAYERS 0xffffffffu

static PhysicsRigid s_rigid;
static PhysicsPiece s_pieces[CHECK_PIECES];
// the surface 0 is that of the effector, and the others are those of the bodies
static PhysicsSurface s_surfaces[CHECK_SURFACES];
static PhysicsEffector s_effector;
static unsigned int s_pieces_count;

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// the box of `width` by `height` whole pixels about `x`, `y`
static PhysicsHull box_at(embed_i32 x, embed_i32 y, embed_i32 width, embed_i32 height)
{
    const embed_i32 left = CHECK_PIXELS(x) - (CHECK_PIXELS(width) / 2);
    const embed_i32 top = CHECK_PIXELS(y) - (CHECK_PIXELS(height) / 2);
    const embed_i32 right = left + CHECK_PIXELS(width);
    const embed_i32 bottom = top + CHECK_PIXELS(height);
    return (PhysicsHull){.x = {left, right, right, left}, .y = {top, top, bottom, bottom}, .count = 4u};
}

static PhysicsHull circle_of(embed_i32 radius)
{
    return (PhysicsHull){.count = 1u, .radius = CHECK_PIXELS(radius)};
}

static embed_i64 kept_of(embed_i32 damping)
{
    return EMBED_CALL(physics_rigid.kept_part, PhysicsRigidCfg, .damping = damping, .speed = CHECK_STEPS);
}

static embed_i64 cosine_of(embed_i32 degrees)
{
    return EMBED_CALL(physics_effector.arc_cosine, PhysicsEffectorCfg, .arc = CHECK_PIXELS(degrees));
}

// A row more of the type `type` with `count` pieces of its own from s_pieces_count, at `x`, `y` in whole pixels. It has
// 1 kilogram, and its center is the center of the pieces. The answer is the row
static unsigned int row_made(unsigned int type, unsigned int count, embed_i32 x, embed_i32 y)
{
    const unsigned int row = s_rigid.count;
    s_rigid.count += 1u;
    s_rigid.type[row] = type;
    s_rigid.flags[row] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED;
    s_rigid.serial[row] = 10u + row;
    s_rigid.piece_first[row] = s_pieces_count;
    s_rigid.piece_count[row] = count;
    s_rigid.cosine[row] = CHECK_FINE;
    s_rigid.gravity_scale[row] = PHYSICS_ONE;
    s_rigid.linear_kept[row] = CHECK_FINE;
    s_rigid.angular_kept[row] = CHECK_FINE;
    s_rigid.island[row] = row;
    s_pieces_count += count;
    (void)EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = row,
                     .given = PHYSICS_RIGID_GIVEN_MASS, .mass = CHECK_KILOGRAM);
    s_rigid.x[row] = CHECK_PIXELS(x) + s_rigid.center_x[row];
    s_rigid.y[row] = CHECK_PIXELS(y) + s_rigid.center_y[row];
    return row;
}

// the row of one piece with the hull `hull` and the surface `surface`
static unsigned int hull_made(unsigned int type, PhysicsHull hull, unsigned int surface, embed_i32 x, embed_i32 y)
{
    s_pieces[s_pieces_count] = (PhysicsPiece){.hull = hull, .surface = surface};
    return row_made(type, 1u, x, y);
}

// A world with the gravity `gravity` down and the effector `effector`. Its surface is a trigger where `trigger` is 1
static void world_begun(embed_i32 gravity, PhysicsEffector effector, unsigned int trigger)
{
    PhysicsRules rules = {.gravity_y = gravity, .contact_speed = CHECK_CONTACT_SPEED, .continuous = 1u};
    for (unsigned int layer = 0u; layer < PHYSICS_LAYERS; layer += 1u)
    {
        rules.matrix[layer] = CHECK_ALL_LAYERS;
    }
    for (unsigned int surface = 0u; surface < CHECK_SURFACES; surface += 1u)
    {
        s_surfaces[surface] = (PhysicsSurface){.friction = PHYSICS_ONE / 2,
                                               .friction_mix = PHYSICS_MIX_MEAN,
                                               .send_layers = CHECK_ALL_LAYERS,
                                               .receive_layers = CHECK_ALL_LAYERS,
                                               .effector = PHYSICS_NO_EFFECTOR,
                                               .density = PHYSICS_ONE};
    }
    s_surfaces[0].effector = 0u;
    s_surfaces[0].trigger = trigger;
    s_effector = effector;
    EMBED_CALL(physics_rigid.begun, PhysicsRigidCfg, .rigid = &s_rigid, .rules = &rules);
    s_rigid.pieces = s_pieces;
    s_rigid.surfaces = s_surfaces;
    s_rigid.effectors = &s_effector;
    s_pieces_count = 0u;
}

static void stepped(unsigned int count)
{
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(physics_rigid.stepped, PhysicsRigidCfg, .rigid = &s_rigid);
    }
}

// An area of 10 newtons to the right with no damping
static PhysicsEffector area_of(void)
{
    return (PhysicsEffector){.kind = PHYSICS_EFFECTOR_AREA,
                             .global_angle = 1u,
                             .force_magnitude = CHECK_NEWTONS,
                             .linear_kept = CHECK_FINE,
                             .angular_kept = CHECK_FINE};
}

// the area of `effector` over 400 by 400 pixels as the row 0, and a box of 100 pixels in it as the row 1
static void area_made(PhysicsEffector effector)
{
    world_begun(0, effector, 1u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 400, 400), 0u, 0, 0);
    (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 100, 100), 1u, 0, 0);
}

static void areas_checked(void)
{
    PhysicsEffector area = area_of();
    area_made(area);
    stepped(1u);
    const embed_i64 first = s_rigid.hspeed[1];
    stepped(1u);
    cli_check((first == 0) && (s_rigid.hspeed[1] == CHECK_PUSH) && (s_rigid.vspeed[1] == 0) && (s_rigid.turn[1] == 0),
              "an area of 10 newtons to the right pushes a box one step after the overlap");
    // a quarter turn of the force goes counterclockwise, and thus up
    area.force_angle = CHECK_QUARTER;
    area_made(area);
    stepped(2u);
    cli_check(near_to(s_rigid.vspeed[1], -CHECK_PUSH, 1) && near_to(s_rigid.hspeed[1], 0, 1),
              "an angle of 90 degrees pushes up");
    // the area turns a quarter clockwise, and its force to the right then goes down
    area = area_of();
    area.global_angle = 0u;
    area_made(area);
    s_rigid.angle[0] = PHYSICS_HALF_PI_FINE;
    s_rigid.sine[0] = CHECK_FINE;
    s_rigid.cosine[0] = 0;
    stepped(2u);
    cli_check(near_to(s_rigid.vspeed[1], CHECK_PUSH, 1) && near_to(s_rigid.hspeed[1], 0, 1),
              "an angle that is not global turns with the area");
    // two colliders of the area touch the box, and the force stays one
    area = area_of();
    world_begun(0, area, 1u);
    s_pieces[0] = (PhysicsPiece){.hull = box_at(-40, 0, 100, 400)};
    s_pieces[1] = (PhysicsPiece){.hull = box_at(40, 0, 100, 400)};
    (void)row_made(PHYSICS_RIGID_STATIC, 2u, 0, 0);
    (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 100, 100), 1u, 0, 0);
    stepped(2u);
    cli_check(s_rigid.hspeed[1] == CHECK_PUSH, "two pieces of an area push a box once");
    // a box with a small collider alone inside the area, 80 pixels over the center of the mass
    for (unsigned int target = 0u; target < 2u; target += 1u)
    {
        area.target_rigidbody = target;
        world_begun(0, area, 1u);
        (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 400, 100), 0u, 0, 0);
        s_pieces[1] = (PhysicsPiece){.hull = box_at(0, 0, 40, 40), .surface = 1u};
        s_pieces[2] = (PhysicsPiece){.hull = box_at(0, 160, 40, 40), .surface = 2u};
        const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, 2u, 0, 0);
        stepped(2u);
        cli_check((s_rigid.hspeed[box] == CHECK_PUSH) &&
                      ((target != 0u) ? (s_rigid.turn[box] == 0) : (s_rigid.turn[box] > 0)),
                  (target != 0u) ? "a force on the rigidbody gives no turn"
                                 : "a force on a collider over the center turns the body");
    }
}

static void parts_checked(void)
{
    PhysicsEffector area = area_of();
    area.force_magnitude = 0;
    area.linear_kept = kept_of(PHYSICS_ONE);
    area.angular_kept = kept_of(PHYSICS_ONE);
    area_made(area);
    stepped(1u);
    s_rigid.hspeed[1] = PHYSICS_ONE;
    s_rigid.turn[1] = PHYSICS_ONE;
    stepped(1u);
    cli_check(near_to(s_rigid.hspeed[1], 64454, 2) && near_to(s_rigid.turn[1], 64454, 2),
              "a damping of 1 of an area slows the speed and the turn");
    cli_check((s_rigid.linear_kept[1] == CHECK_FINE) && (s_rigid.angular_kept[1] == CHECK_FINE),
              "the row has its own parts again after the step");
    // the variation of 10 newtons more gives a push from 1 to 2 times the first one
    area = area_of();
    area.force_variation = CHECK_NEWTONS;
    embed_i64 pushes[2][8];
    int inside = 1;
    unsigned int differ = 0u;
    for (unsigned int run = 0u; run < 2u; run += 1u)
    {
        area_made(area);
        stepped(1u);
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            const embed_i64 before = s_rigid.hspeed[1];
            stepped(1u);
            pushes[run][at] = s_rigid.hspeed[1] - before;
            inside = inside && (pushes[run][at] >= (CHECK_PUSH - 4)) && (pushes[run][at] <= (2 * CHECK_PUSH));
            differ += (unsigned int)((at > 0u) && (pushes[run][at] != pushes[run][at - 1u]));
        }
    }
    int same = 1;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        same = same && (pushes[0][at] == pushes[1][at]);
    }
    cli_check(inside && same && (differ > 10u), "a variation gives another force in each step, the same in each run");
    area.force_variation = -CHECK_NEWTONS;
    area_made(area);
    stepped(5u);
    cli_check((s_rigid.hspeed[1] > 0) && (s_rigid.hspeed[1] < (4 * CHECK_PUSH)), "a variation below 0 takes force off");
    // the mask stands in place of the matrix
    area = area_of();
    area.masked = 1u;
    area.mask = 1u << 3u;
    area_made(area);
    stepped(2u);
    const embed_i64 none = s_rigid.hspeed[1];
    s_surfaces[1].layer = 3u;
    s_rigid.rules.matrix[0] = 0u;
    s_rigid.rules.matrix[3] = 0u;
    stepped(2u);
    cli_check((none == 0) && (s_rigid.hspeed[1] == CHECK_PUSH), "a mask picks the layers that an area moves");
    // the force of an area wakes a box that sleeps
    area_made(area_of());
    s_rigid.rules.sleep_steps = 30u;
    stepped(1u);
    s_rigid.flags[1] |= PHYSICS_RIGID_SLEEPS | PHYSICS_RIGID_ASLEEP;
    stepped(1u);
    cli_check(((s_rigid.flags[1] & PHYSICS_RIGID_ASLEEP) == 0u) && (s_rigid.hspeed[1] == CHECK_PUSH),
              "an area wakes a box that sleeps in it");
}

// the speed across of a box of 20 pixels at `x` whole pixels in a point effector of 10 newtons, after its first push
static embed_i64 point_run(unsigned int mode, embed_i32 x, embed_i32 scale, embed_i64 force)
{
    const PhysicsEffector point = {.kind = PHYSICS_EFFECTOR_POINT,
                                   .force_magnitude = force,
                                   .force_mode = mode,
                                   .distance_scale = scale,
                                   .linear_kept = CHECK_FINE,
                                   .angular_kept = CHECK_FINE};
    world_begun(0, point, 1u);
    (void)hull_made(PHYSICS_RIGID_STATIC, circle_of(600), 0u, 0, 0);
    (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 20, 20), 1u, x, 0);
    stepped(2u);
    return s_rigid.hspeed[1];
}

static void points_checked(void)
{
    cli_check((point_run(PHYSICS_FORCE_CONSTANT, 200, PHYSICS_ONE, CHECK_NEWTONS) == CHECK_PUSH) &&
                  (point_run(PHYSICS_FORCE_CONSTANT, -50, PHYSICS_ONE, CHECK_NEWTONS) == -CHECK_PUSH) &&
                  (point_run(PHYSICS_FORCE_CONSTANT, 200, PHYSICS_ONE, -CHECK_NEWTONS) == -CHECK_PUSH),
              "a point pushes a box away with a constant force, and a force below 0 pulls it");
    cli_check((point_run(PHYSICS_FORCE_INVERSE_LINEAR, 50, PHYSICS_ONE, CHECK_NEWTONS) == CHECK_PUSH) &&
                  (point_run(PHYSICS_FORCE_INVERSE_LINEAR, 100, PHYSICS_ONE, CHECK_NEWTONS) == CHECK_PUSH) &&
                  near_to(point_run(PHYSICS_FORCE_INVERSE_LINEAR, 200, PHYSICS_ONE, CHECK_NEWTONS), CHECK_PUSH / 2, 4),
              "an inverse linear force is whole up to 1 unit and a half at 2");
    cli_check(
        (point_run(PHYSICS_FORCE_INVERSE_SQUARED, 50, PHYSICS_ONE, CHECK_NEWTONS) == CHECK_PUSH) &&
            (point_run(PHYSICS_FORCE_INVERSE_SQUARED, 100, PHYSICS_ONE, CHECK_NEWTONS) == CHECK_PUSH) &&
            near_to(point_run(PHYSICS_FORCE_INVERSE_SQUARED, 200, PHYSICS_ONE, CHECK_NEWTONS), CHECK_PUSH / 4, 4) &&
            near_to(point_run(PHYSICS_FORCE_INVERSE_SQUARED, 100, 2 * PHYSICS_ONE, CHECK_NEWTONS), CHECK_PUSH / 4, 4),
        "an inverse squared force is a quarter at 2 units, or at 1 unit with a scale of 2");
    cli_check((point_run(PHYSICS_FORCE_INVERSE_SQUARED, 0, PHYSICS_ONE, CHECK_NEWTONS) == 0) &&
                  (s_rigid.vspeed[1] == -CHECK_PUSH),
              "at the place of the point the whole force goes up");
}

static PhysicsHullMass sunk_of(PhysicsHull hull, embed_i32 level)
{
    PhysicsHullMass mass;
    EMBED_CALL(physics_effector.sunk, PhysicsEffectorCfg, .hull = &hull, .level = CHECK_PIXELS(level),
               .density = PHYSICS_ONE, .mass_out = &mass);
    return mass;
}

static void sunk_checked(void)
{
    // a half of the box of 100 pixels is 5000 square pixels, 0.5 kilograms, and its center is 25 pixels down
    const PhysicsHullMass half = sunk_of(box_at(0, 0, 100, 100), 0);
    cli_check(near_to(half.mass, CHECK_KILOGRAM / 2, 1048576) && near_to(half.x, 0, 16) &&
                  near_to(half.y, CHECK_PIXELS(25), 16),
              "the half of a box under the level has 0.5 kilograms, and its center is at 0, 25");
    const PhysicsHullMass whole = sunk_of(box_at(300, 7000, 100, 100), 0);
    const PhysicsHullMass none = sunk_of(box_at(0, -51, 100, 100), 0);
    cli_check(near_to(whole.mass, CHECK_KILOGRAM, 2097152) && near_to(whole.x, CHECK_PIXELS(300), 16) &&
                  near_to(whole.y, CHECK_PIXELS(7000), 16) && (none.mass == 0),
              "a box far under the level has its whole mass, and one over it has none");
    // An octagon of 8 points has one corner over the level. The part over the level is a triangle
    const PhysicsHull peak = {.x = {0, CHECK_PIXELS(40), CHECK_PIXELS(50), CHECK_PIXELS(40), 0, CHECK_PIXELS(-40),
                                    CHECK_PIXELS(-50), CHECK_PIXELS(-40)},
                              .y = {CHECK_PIXELS(-50), CHECK_PIXELS(-40), 0, CHECK_PIXELS(40), CHECK_PIXELS(50),
                                    CHECK_PIXELS(40), 0, CHECK_PIXELS(-40)},
                              .count = 8u};
    // the whole is 4 * (0.5 * (50 * 40 + 40 * 50)) = 8000, and the triangle from -50 to -45 is 40 wide: 100
    cli_check(near_to(sunk_of(peak, -45).mass, (CHECK_KILOGRAM * 79) / 100, 4194304),
              "a hull of 8 points loses the corner over the level");
    // the half of a circle of 50 pixels is 3926.99 square pixels, and its center is 4 * 50 / (3 pi) = 21.22 down
    const PhysicsHullMass round = sunk_of(circle_of(50), 0);
    cli_check(near_to(round.mass, 1686629713LL, 4194304) && near_to(round.y, 1390745, 8192) && near_to(round.x, 0, 64),
              "the half of a circle under the level has a half of its mass, and its center 21.2 pixels down");
    PhysicsHullMass mass;
    const PhysicsHull capsule = {.x = {CHECK_PIXELS(-30), CHECK_PIXELS(30)},
                                 .y = {0, CHECK_PIXELS(10)},
                                 .count = 2u,
                                 .radius = CHECK_PIXELS(20)};
    (void)EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &capsule, .density = PHYSICS_ONE, .mass_out = &mass);
    const PhysicsHullMass deep = sunk_of(capsule, -100);
    cli_check(near_to(deep.mass, mass.mass, 16) && near_to(deep.x, mass.x, 256) && near_to(deep.y, mass.y, 256),
              "a capsule under the level has its whole mass and its center");
}

static void fluids_checked(void)
{
    // a fluid of density 2 from the level 0 down. The box of density 1 floats with a half of it sunk
    PhysicsEffector fluid = {.kind = PHYSICS_EFFECTOR_BUOYANCY,
                             .density = 2 * PHYSICS_ONE,
                             .surface_level = CHECK_PIXELS(-500),
                             .linear_kept = kept_of(CHECK_PIXELS(5)),
                             .angular_kept = kept_of(CHECK_PIXELS(5))};
    world_begun(CHECK_GRAVITY, fluid, 1u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 2000, 1000), 0u, 0, 500);
    const unsigned int box = hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 100, 100), 1u, 0, -150);
    stepped(600u);
    cli_check(near_to(s_rigid.y[box], 0, PHYSICS_ONE) && near_to(s_rigid.x[box], 0, PHYSICS_ONE) &&
                  near_to(s_rigid.vspeed[box], 0, 655),
              "a box of density 1 floats in a fluid of density 2 with its center at the level");
    // a flow of 10 newtons to the left pushes the sunk box, and it does not push one in the air
    fluid.force_angle = 2 * CHECK_QUARTER;
    fluid.force_magnitude = CHECK_NEWTONS;
    fluid.linear_kept = CHECK_FINE;
    fluid.angular_kept = CHECK_FINE;
    world_begun(0, fluid, 1u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 2000, 1200), 0u, 0, 500);
    const unsigned int sunk = hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 50, 50), 1u, 0, 200);
    const unsigned int air = hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 50, 50), 1u, 200, -50);
    stepped(2u);
    cli_check(near_to(s_rigid.hspeed[sunk], -CHECK_PUSH, 1) && (s_rigid.hspeed[air] == 0),
              "the flow of a fluid pushes a box under its level");
}

static PhysicsEffector platform_of(void)
{
    return (PhysicsEffector){.kind = PHYSICS_EFFECTOR_PLATFORM,
                             .one_way = 1u,
                             .surface_cosine = cosine_of(180),
                             .side_cosine = cosine_of(1),
                             .linear_kept = CHECK_FINE,
                             .angular_kept = CHECK_FINE};
}

// A platform of 200 by 20 pixels at 0, 0 is the row 0. A box of 40 pixels at `y` is the row 1, and it goes up at
// `speed` pixels a step
static void jump_made(PhysicsEffector platform, embed_i32 y, embed_i32 speed)
{
    world_begun(CHECK_GRAVITY, platform, 0u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 200, 20), 0u, 0, 0);
    (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 40, 40), 1u, 0, y);
    s_rigid.vspeed[1] = CHECK_PIXELS(-speed);
}

static void platforms_checked(void)
{
    PhysicsEffector platform = platform_of();
    // the box goes up 100 / (2 * 0.2725) = 183 pixels, and 160 pixels take it over the platform
    jump_made(platform, 130, 10);
    unsigned int passes = 0u;
    for (unsigned int step = 0u; step < 200u; step += 1u)
    {
        stepped(1u);
        passes +=
            (unsigned int)((s_rigid.contacts == 1u) && ((s_rigid.contact[0].state & PHYSICS_CONTACT_PASSES) != 0u));
    }
    cli_check((passes > 4u) && near_to(s_rigid.y[1], CHECK_PIXELS(-30), PHYSICS_ONE) &&
                  ((s_rigid.contact[0].state & PHYSICS_CONTACT_PASSES) == 0u),
              "a box that jumps from below passes a platform and rests on it");
    // at 8 pixels a step it goes up 117 pixels, and it slows inside the platform
    jump_made(platform, 130, 8);
    stepped(29u);
    const embed_i32 highest = s_rigid.y[1];
    stepped(60u);
    cli_check((highest < CHECK_PIXELS(20)) && (s_rigid.y[1] > CHECK_PIXELS(130)),
              "a box that slows inside the platform falls out of it again");
    platform.one_way = 0u;
    jump_made(platform, 130, 10);
    stepped(20u);
    cli_check(s_rigid.y[1] > CHECK_PIXELS(29), "a platform with no one way stops the box from below");
    // the offset turns the way up of the platform down
    platform = platform_of();
    platform.up_offset = 2 * CHECK_QUARTER;
    jump_made(platform, 130, 10);
    stepped(20u);
    cli_check(s_rigid.y[1] > CHECK_PIXELS(29), "an offset of 180 degrees turns the surface of a platform down");
    // the mask leaves the layer of the box out
    platform = platform_of();
    platform.masked = 1u;
    platform.mask = ~1u;
    jump_made(platform, -60, 0);
    stepped(100u);
    cli_check(s_rigid.y[1] > CHECK_PIXELS(130), "a box on a layer that the mask leaves out falls through");
    // continuous collision, at 170 pixels in the first step
    jump_made(platform_of(), 130, 170);
    s_rigid.flags[1] |= PHYSICS_RIGID_CONTINUOUS;
    stepped(1u);
    cli_check(s_rigid.y[1] < CHECK_PIXELS(-39), "a fast box with continuous collision passes from below");
    jump_made(platform_of(), -200, -400);
    s_rigid.flags[1] |= PHYSICS_RIGID_CONTINUOUS;
    stepped(1u);
    cli_check(near_to(s_rigid.y[1], CHECK_PIXELS(-30), PHYSICS_ONE / 32), "and it stops at the surface from above");
}

// The body of two boxes over and under the platform, which goes up. The answer is the count of its contacts that pass
static unsigned int group_run(unsigned int grouping)
{
    PhysicsEffector platform = platform_of();
    platform.one_way_grouping = grouping;
    world_begun(0, platform, 0u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 200, 20), 0u, 0, 0);
    s_pieces[1] = (PhysicsPiece){.hull = box_at(0, -30, 40, 40), .surface = 1u};
    s_pieces[2] = (PhysicsPiece){.hull = box_at(0, 30, 40, 40), .surface = 2u};
    const unsigned int body = row_made(PHYSICS_RIGID_DYNAMIC, 2u, 0, 0);
    s_rigid.vspeed[body] = -PHYSICS_ONE;
    stepped(1u);
    unsigned int passes = 0u;
    for (unsigned int at = 0u; at < s_rigid.contacts; at += 1u)
    {
        passes += (unsigned int)((s_rigid.contact[at].state & PHYSICS_CONTACT_PASSES) != 0u);
    }
    return (s_rigid.contacts == 2u) ? passes : 99u;
}

static void sides_checked(void)
{
    cli_check((group_run(0u) == 1u) && (group_run(1u) == 2u),
              "with the grouping, one contact that passes takes the other one along");
    PhysicsEffector platform = platform_of();
    platform.one_way = 0u;
    int right = 1;
    for (unsigned int keys = 0u; keys < 4u; keys += 1u)
    {
        platform.side_friction = keys & 1u;
        platform.side_bounce = keys >> 1u;
        world_begun(0, platform, 0u);
        s_surfaces[1].bounciness = PHYSICS_ONE / 2;
        s_surfaces[1].bounciness_mix = PHYSICS_MIX_MAXIMUM;
        (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 200, 200), 0u, 0, 0);
        // a box at the right side, and one on the top
        (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 40, 40), 1u, 120, 0);
        (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 40, 40), 1u, 0, -120);
        stepped(1u);
        right = right && (s_rigid.contacts == 2u) &&
                (s_rigid.contact[0].friction == ((platform.side_friction != 0u) ? (PHYSICS_ONE / 2) : 0)) &&
                (s_rigid.contact[0].bounciness == ((platform.side_bounce != 0u) ? (PHYSICS_ONE / 2) : 0)) &&
                (s_rigid.contact[1].friction == (PHYSICS_ONE / 2)) &&
                (s_rigid.contact[1].bounciness == (PHYSICS_ONE / 2));
    }
    cli_check(right, "a side has the friction and the bounce that its keys turn on, and the top has both");
    cli_check((cosine_of(180) == 0) && near_to(cosine_of(90), 759250125LL, 2) && (cosine_of(0) == CHECK_FINE) &&
                  (cosine_of(360) == -CHECK_FINE) && near_to(cosine_of(270), -759250125LL, 2) &&
                  near_to(cosine_of(120), CHECK_FINE / 2, 2),
              "the cosine of the half of an arc");
}

// a box of 1 kilogram on a belt at 2 pixels a step after `count` steps, its speed
static embed_i64 belt_run(embed_i32 scale, unsigned int contact_force, unsigned int friction, unsigned int count)
{
    const PhysicsEffector belt = {.kind = PHYSICS_EFFECTOR_SURFACE,
                                  .speed = CHECK_PIXELS(2),
                                  .force_scale = scale,
                                  .contact_force = contact_force,
                                  .friction = friction,
                                  .linear_kept = CHECK_FINE,
                                  .angular_kept = CHECK_FINE};
    world_begun(CHECK_GRAVITY, belt, 0u);
    (void)hull_made(PHYSICS_RIGID_STATIC, box_at(0, 0, 2000, 100), 0u, 0, 50);
    (void)hull_made(PHYSICS_RIGID_DYNAMIC, box_at(0, 0, 100, 100), 1u, 0, -50);
    stepped(count);
    return s_rigid.hspeed[1];
}

static void belts_checked(void)
{
    cli_check(near_to(belt_run(PHYSICS_ONE, 0u, 0u, 120u), CHECK_PIXELS(2), PHYSICS_ONE / 10),
              "a belt with a scale of 1 takes a box to its speed");
    cli_check(near_to(s_rigid.angle[1], 0, 1073742) && near_to(s_rigid.y[1], CHECK_PIXELS(-50), PHYSICS_ONE),
              "and the box stays level on it");
    cli_check(belt_run(0, 0u, 0u, 120u) == 0, "a belt with a scale of 0 moves nothing");
    // a scale of 0.01 gives 0.02 pixels a step in each step, and it takes the box to 2 after 100 steps
    cli_check(near_to(belt_run(655, 0u, 0u, 50u), PHYSICS_ONE, PHYSICS_ONE / 10),
              "a scale of 0.01 gives a hundredth of the speed in each step");
    // the friction of 0.5 holds 0.136 pixels a step against it
    cli_check(near_to(belt_run(655, 0u, 1u, 50u), 0, 655),
              "the friction of the surface holds a box against a weak belt");
    // the belt pushes a ball at its foot, and the ball turns against its way
    (void)belt_run(PHYSICS_ONE, 1u, 0u, 0u);
    s_pieces[1].hull = circle_of(50);
    stepped(4u);
    const embed_i64 turned = s_rigid.turn[1];
    (void)belt_run(PHYSICS_ONE, 0u, 0u, 0u);
    s_pieces[1].hull = circle_of(50);
    stepped(4u);
    cli_check((turned < 0) && (s_rigid.turn[1] == 0) && (s_rigid.hspeed[1] > 0),
              "a force at the contact turns a ball, and a force at the center does not");
    // the speed of a belt below 0 goes the other way
    (void)belt_run(PHYSICS_ONE, 0u, 0u, 0u);
    s_effector.speed = CHECK_PIXELS(-3);
    s_effector.speed_variation = CHECK_PIXELS(1);
    stepped(120u);
    cli_check((s_rigid.hspeed[1] > CHECK_PIXELS(-3)) && (s_rigid.hspeed[1] < CHECK_PIXELS(-2)),
              "a belt has its speed and a part of the variation");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    areas_checked();
    parts_checked();
    points_checked();
    sunk_checked();
    fluids_checked();
    platforms_checked();
    sides_checked();
    belts_checked();
    return cli_on_check();
}
