// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_island_test.c: the check of the sleep of the bodies. A box at rest sleeps after its steps at rest, and
// its place and its contact stay to the byte. A body that touches it, a push, a force and a floor that goes wake it. A
// body that never sleeps keeps its whole island awake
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
// 0.05 units a second at 60 steps, 0.05 * 100 / 60 * 65536 = 5461.3, and half of a second
#define CHECK_SLEEP_SPEED 5461
#define CHECK_SLEEP_STEPS 30u
#define CHECK_SURFACES 2u
#define CHECK_PIECES 8u
#define CHECK_ALL_LAYERS 0xffffffffu

static PhysicsRigid s_rigid;
static PhysicsPiece s_pieces[CHECK_PIECES];
// the surface 0 is solid, and the surface 1 is a trigger
static PhysicsSurface s_surfaces[CHECK_SURFACES];

// the box of `width` by `height` whole pixels about 0, 0
static PhysicsHull box_of(embed_i32 width, embed_i32 height)
{
    const embed_i32 right = CHECK_PIXELS(width) / 2;
    const embed_i32 bottom = CHECK_PIXELS(height) / 2;
    return (PhysicsHull){.x = {-right, right, right, -right}, .y = {-bottom, -bottom, bottom, bottom}, .count = 4u};
}

// a world with no body and the gravity `gravity` down, whose bodies sleep after CHECK_SLEEP_STEPS steps at rest
static void world_begun(embed_i32 gravity)
{
    PhysicsRules rules = {.gravity_y = gravity,
                          .contact_speed = CHECK_CONTACT_SPEED,
                          .sleep_speed = CHECK_SLEEP_SPEED,
                          .sleep_steps = CHECK_SLEEP_STEPS};
    for (unsigned int layer = 0u; layer < PHYSICS_LAYERS; layer += 1u)
    {
        rules.matrix[layer] = CHECK_ALL_LAYERS;
    }
    for (unsigned int surface = 0u; surface < CHECK_SURFACES; surface += 1u)
    {
        s_surfaces[surface] = (PhysicsSurface){.friction = PHYSICS_ONE / 2,
                                               .send_layers = CHECK_ALL_LAYERS,
                                               .receive_layers = CHECK_ALL_LAYERS,
                                               .trigger = surface,
                                               .effector = PHYSICS_NO_EFFECTOR,
                                               .density = PHYSICS_ONE};
    }
    EMBED_CALL(physics_rigid.begun, PhysicsRigidCfg, .rigid = &s_rigid, .rules = &rules);
    s_rigid.pieces = s_pieces;
    s_rigid.surfaces = s_surfaces;
}

// A row more of the type `type` with the hull `hull` at `x`, `y` in whole pixels. It has 1 kilogram, and it can sleep.
// The answer is the row
static unsigned int row_made(unsigned int type, PhysicsHull hull, embed_i32 x, embed_i32 y)
{
    const unsigned int row = s_rigid.count;
    s_rigid.count += 1u;
    s_pieces[row] = (PhysicsPiece){.hull = hull};
    s_rigid.type[row] = type;
    s_rigid.flags[row] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED | PHYSICS_RIGID_SLEEPS;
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
                     .given = PHYSICS_RIGID_GIVEN_MASS, .mass = CHECK_KILOGRAM);
    return row;
}

static void stepped(unsigned int count)
{
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(physics_rigid.stepped, PhysicsRigidCfg, .rigid = &s_rigid);
    }
}

static int asleep(unsigned int row)
{
    return (s_rigid.flags[row] & PHYSICS_RIGID_ASLEEP) != 0u;
}

// a floor as the row 0, and `boxes` boxes of 100 pixels on each other as the rows from 1
static void stack_made(unsigned int boxes)
{
    world_begun(CHECK_GRAVITY);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0, 50);
    for (unsigned int at = 0u; at < boxes; at += 1u)
    {
        // a box below 4 fits a value with a sign
        (void)row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0, -50 - (100 * (embed_i32)at));
    }
}

// whether two kept contacts have the same bytes, member by member
static int kept_same(const PhysicsRigidKept *one, const PhysicsRigidKept *other)
{
    int same = (one->serial_one == other->serial_one) && (one->serial_other == other->serial_other) &&
               (one->pieces == other->pieces) && (one->state == other->state) && (one->count == other->count);
    for (unsigned int point = 0u; point < one->count; point += 1u)
    {
        same = same && (one->feature[point] == other->feature[point]) && (one->normal[point] == other->normal[point]) &&
               (one->tangent[point] == other->tangent[point]);
    }
    return same;
}

static void rests_checked(void)
{
    stack_made(1u);
    stepped(20u);
    cli_check(!asleep(1u) && (s_rigid.rest[1] > 0u), "a box at rest is awake before its steps at rest are over");
    stepped(40u);
    cli_check(asleep(1u) && (s_rigid.hspeed[1] == 0) && (s_rigid.vspeed[1] == 0) && (s_rigid.turn[1] == 0),
              "a box at rest on a floor is asleep after 60 steps, with no speed");
    const embed_i32 x = s_rigid.x[1];
    const embed_i32 y = s_rigid.y[1];
    const embed_i64 angle = s_rigid.angle[1];
    const PhysicsRigidKept kept = s_rigid.kept_contact[0];
    stepped(100u);
    cli_check(asleep(1u) && (s_rigid.x[1] == x) && (s_rigid.y[1] == y) && (s_rigid.angle[1] == angle),
              "its place is the same bytes 100 steps later");
    cli_check((s_rigid.kept == 1u) && (s_rigid.contacts == 1u) && kept_same(&kept, &s_rigid.kept_contact[0]) &&
                  (kept.normal[0] > 0) && (s_rigid.contact[0].state == PHYSICS_CONTACT_TOUCHES),
              "its contact keeps its impulses and its state while it sleeps");
    stack_made(1u);
    s_rigid.rules.sleep_steps = 0u;
    stepped(200u);
    cli_check(!asleep(1u), "with 0 steps to a sleep no box sleeps");
}

static void touches_checked(void)
{
    stack_made(1u);
    stepped(60u);
    // the box falls from 200 pixels over the first one
    const unsigned int second = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0, -350);
    stepped(10u);
    cli_check(asleep(1u) && !asleep(second), "a box in the air over a box that sleeps does not wake it");
    unsigned int woke = 0u;
    embed_i64 deepest = 0;
    for (unsigned int step = 0u; step < 120u; step += 1u)
    {
        stepped(1u);
        woke += asleep(1u) ? 0u : 1u;
        const embed_i64 down = (embed_i64)s_rigid.y[1] + CHECK_PIXELS(50);
        deepest = (down > deepest) ? down : deepest;
    }
    cli_check((woke > CHECK_SLEEP_STEPS) && (deepest < CHECK_PIXELS(2)),
              "a second box that falls on it wakes it, and the floor carries both");
    cli_check(asleep(1u) && asleep(second) && (s_rigid.island[1] == 1u) && (s_rigid.island[second] == 1u),
              "the two then sleep as one island, named by its lowest row");
    stepped(20u);
    EMBED_CALL(physics_rigid.pushed, PhysicsRigidCfg, .rigid = &s_rigid, .row = second, .x = 1LL << 24u,
               .at_x = s_rigid.x[second], .at_y = s_rigid.y[second]);
    cli_check(!asleep(1u) && !asleep(second), "a push on one of them wakes both");
    // a box that never sleeps
    stack_made(2u);
    s_rigid.flags[1] &= ~PHYSICS_RIGID_SLEEPS;
    stepped(200u);
    cli_check(!asleep(1u) && !asleep(2u), "a box that never sleeps keeps the box on top of it awake");
    // two boxes apart, and the first one alone does not sleep
    world_begun(CHECK_GRAVITY);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0, 50);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), -200, -50);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 200, -50);
    s_rigid.flags[1] &= ~PHYSICS_RIGID_SLEEPS;
    stepped(60u);
    cli_check(!asleep(1u) && asleep(2u) && (s_rigid.island[1] == 1u) && (s_rigid.island[2] == 2u) &&
                  (s_rigid.island[0] == 0u),
              "a floor joins no islands, and a body alone is its own island");
}

static void starts_checked(void)
{
    // a box that begins asleep in the air, and a kinematic one that goes up to it at 1 pixel a step from 20 pixels
    // below
    world_begun(CHECK_GRAVITY);
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0, 0);
    s_rigid.flags[box] |= PHYSICS_RIGID_ASLEEP;
    const unsigned int lift = row_made(PHYSICS_RIGID_KINEMATIC, box_of(100, 100), 0, 120);
    s_rigid.vspeed[lift] = -PHYSICS_ONE;
    stepped(15u);
    cli_check(asleep(box) && (s_rigid.y[box] == 0) && (s_rigid.kept <= 1u),
              "a box that begins asleep stays in the air until a body touches it");
    stepped(30u);
    cli_check(!asleep(box) && (s_rigid.y[box] < CHECK_PIXELS(-20)), "a lift that touches it wakes it and takes it up");
    // two boxes that begin asleep on each other, and a push of the lower one
    stack_made(2u);
    s_rigid.flags[1] |= PHYSICS_RIGID_ASLEEP;
    s_rigid.flags[2] |= PHYSICS_RIGID_ASLEEP;
    stepped(5u);
    const unsigned int none = s_rigid.contacts;
    EMBED_CALL(physics_rigid.woken, PhysicsRigidCfg, .rigid = &s_rigid, .row = 1u);
    stepped(1u);
    cli_check((none == 0u) && !asleep(1u) && !asleep(2u),
              "two boxes that begin asleep have no contact, and a box awake wakes the one on it");
}

static void triggers_checked(void)
{
    stack_made(1u);
    stepped(60u);
    // a box with a trigger flies over the place of the box that sleeps
    const unsigned int ghost = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), -200, -50);
    s_pieces[ghost].surface = 1u;
    s_rigid.gravity_scale[ghost] = 0;
    s_rigid.hspeed[ghost] = CHECK_PIXELS(10);
    unsigned int touched = 0u;
    int slept = 1;
    for (unsigned int step = 0u; step < 40u; step += 1u)
    {
        stepped(1u);
        slept = slept && asleep(1u);
        for (unsigned int at = 0u; at < s_rigid.contacts; at += 1u)
        {
            touched |= (s_rigid.contact[at].other == ghost) ? s_rigid.contact[at].state : 0u;
        }
    }
    cli_check(slept && (touched == (PHYSICS_CONTACT_TOUCHES | PHYSICS_CONTACT_TRIGGER)),
              "a trigger touches a box that sleeps and does not wake it");
}

static void wakes_checked(void)
{
    stack_made(1u);
    stepped(60u);
    const embed_i32 rested = s_rigid.y[1];
    s_rigid.force_x[1] = 4660337LL;
    stepped(1u);
    cli_check(!asleep(1u) && (s_rigid.hspeed[1] > 0) && (s_rigid.rest[1] == 0u), "a force wakes a box");
    // the floor goes, and the box falls
    stack_made(1u);
    stepped(60u);
    const int slept = asleep(1u);
    const embed_u32 alive[2] = {0u, 1u};
    EMBED_CALL(physics_rigid.compacted, PhysicsRigidCfg, .rigid = &s_rigid, .alive = alive);
    stepped(1u);
    cli_check(slept && !asleep(0u) && (s_rigid.y[0] == (rested + 11160)), "a floor that goes wakes the box on it");
    // the floor moves away, and its caller wakes it
    stack_made(1u);
    stepped(60u);
    s_rigid.y[0] += CHECK_PIXELS(50);
    EMBED_CALL(physics_rigid.woken, PhysicsRigidCfg, .rigid = &s_rigid, .row = 0u);
    stepped(1u);
    cli_check(!asleep(1u) && (s_rigid.y[1] == (rested + 11160)), "a call for a floor wakes the box that touches it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rests_checked();
    touches_checked();
    starts_checked();
    triggers_checked();
    wakes_checked();
    return cli_on_check();
}
