// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_test.c: the check of the bodies with no contact, against numbers worked out by hand. The mass, the
// center and the inertia of a body come from its pieces, or from the call. A body falls, takes a force, a torque and a
// push, and loses speed by its damping. A static body, a frozen axis and a body with no PHYSICS_RIGID_SIMULATED stay.
// The compaction moves each column of a row, and it takes out the contacts of a row that goes
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_rigid.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
#define CHECK_FINE (1LL << PHYSICS_FINE_SHIFT)
// 1 kilogram in 31.32
#define CHECK_KILOGRAM (1LL << 32u)
// the gravity of 9.81 units a second at 60 steps, and a force of 10 newtons and a torque of 1 newton meter there
#define CHECK_GRAVITY 17858
#define CHECK_NEWTONS 4660337LL
#define CHECK_TORQUE 46603377LL
#define CHECK_STEPS 60u
#define CHECK_PIECES 8u

static PhysicsRigid s_rigid;
static PhysicsPiece s_pieces[CHECK_PIECES];
// a surface with a density of 1, and one of an edge
static const PhysicsSurface s_surfaces[2] = {{.density = PHYSICS_ONE}, {.density = PHYSICS_ONE, .edge = 1u}};

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// the box from `left`, `top` to `right`, `bottom` as a piece with the surface 0, all in whole pixels
static PhysicsPiece box_of(embed_i32 left, embed_i32 top, embed_i32 right, embed_i32 bottom)
{
    return (PhysicsPiece){
        .hull = {.x = {CHECK_PIXELS(left), CHECK_PIXELS(right), CHECK_PIXELS(right), CHECK_PIXELS(left)},
                 .y = {CHECK_PIXELS(top), CHECK_PIXELS(top), CHECK_PIXELS(bottom), CHECK_PIXELS(bottom)},
                 .count = 4u}};
}

// a world with no body and the gravity `gravity` down
static void world_begun(embed_i32 gravity)
{
    const PhysicsRules rules = {.gravity_y = gravity};
    EMBED_CALL(physics_rigid.begun, PhysicsRigidCfg, .rigid = &s_rigid, .rules = &rules);
    s_rigid.pieces = s_pieces;
    s_rigid.surfaces = s_surfaces;
}

// a row more of the type `type` at 0, 0, with the `count` pieces from `first`. The answer is the row
static unsigned int row_made(unsigned int type, unsigned int first, unsigned int count)
{
    const unsigned int row = s_rigid.count;
    s_rigid.count += 1u;
    s_rigid.type[row] = type;
    s_rigid.flags[row] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED;
    s_rigid.serial[row] = 10u + row;
    s_rigid.piece_first[row] = first;
    s_rigid.piece_count[row] = count;
    s_rigid.cosine[row] = CHECK_FINE;
    s_rigid.gravity_scale[row] = PHYSICS_ONE;
    s_rigid.linear_kept[row] = CHECK_FINE;
    s_rigid.angular_kept[row] = CHECK_FINE;
    s_rigid.island[row] = row;
    return row;
}

static unsigned int row_massed(unsigned int row, embed_i64 mass)
{
    return EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = row,
                      .given = (mass != 0) ? PHYSICS_RIGID_GIVEN_MASS : 0u, .mass = mass);
}

static void stepped(unsigned int count)
{
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(physics_rigid.stepped, PhysicsRigidCfg, .rigid = &s_rigid);
    }
}

static void falls_checked(void)
{
    world_begun(CHECK_GRAVITY);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, 0u, 0u);
    (void)row_massed(0u, CHECK_KILOGRAM);
    // a fall at 17858: each substep adds 17858 / 4 = 4464 to the speed and a quarter of the speed to the place. After
    // one step the speed is 17856, and the place is 1116 * (1 + 2 + 3 + 4) = 11160. The next step adds 1116 * (5 + 6 +
    // 7 + 8)
    stepped(1u);
    cli_check((s_rigid.vspeed[0] == 17856) && (s_rigid.y[0] == 11160), "one step of a fall");
    stepped(1u);
    cli_check((s_rigid.vspeed[0] == 35712) && (s_rigid.y[0] == 40176) && (s_rigid.x[0] == 0), "two steps of a fall");
    s_rigid.gravity_scale[0] = 0;
    stepped(1u);
    cli_check(s_rigid.vspeed[0] == 35712, "a gravity scale of 0 leaves the speed");
    s_rigid.vspeed[0] = 20000LL * PHYSICS_ONE;
    s_rigid.hspeed[0] = -20000LL * PHYSICS_ONE;
    stepped(1u);
    cli_check((s_rigid.vspeed[0] == (16383LL * PHYSICS_ONE)) && (s_rigid.hspeed[0] == (-16383LL * PHYSICS_ONE)),
              "a speed stops at 16383 pixels for each step");
}

static void masses_checked(void)
{
    world_begun(0);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    s_pieces[1] = box_of(0, 0, 100, 100);
    s_pieces[2] = box_of(100, 0, 200, 100);
    s_pieces[3] =
        (PhysicsPiece){.hull = {.x = {0, CHECK_PIXELS(400)}, .count = 2u, .radius = CHECK_PIXELS(2)}, .surface = 1u};
    s_pieces[4] = box_of(-600, 0, 600, 20);
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    // the box of 1 kilogram: the inverse mass is 2^32, the reach of its corner at 70.7 pixels is 2^7, and the inverse
    // turn is 2^56 / (27962026666 / 16384) = 42221262999, near 9.83
    cli_check((row_massed(box, CHECK_KILOGRAM) == 1u) && (s_rigid.inverse_x[box] == 4294967296LL) &&
                  (s_rigid.inverse_y[box] == 4294967296LL) && (s_rigid.reach[box] == 7u) &&
                  near_to(s_rigid.inverse_turn[box], 42221262999LL, 10307925LL),
              "the inverses of a box");
    // 200 by 100 pixels: 2 kilograms, and 2 * (200^2 + 100^2) / 12 = 8333.33. The corner is at 111.8 pixels
    const unsigned int pair = row_made(PHYSICS_RIGID_DYNAMIC, 1u, 2u);
    const unsigned int massed = row_massed(pair, 0);
    // 2^56 / (8333.33 * 2^24 / 2^14) = 8444249301
    cli_check((massed == 1u) && near_to(s_rigid.mass[pair], 2LL * CHECK_KILOGRAM, 2097152LL) &&
                  near_to(s_rigid.center_x[pair], CHECK_PIXELS(100), 16LL) &&
                  near_to(s_rigid.center_y[pair], CHECK_PIXELS(50), 16LL) && (s_rigid.reach[pair] == 7u) &&
                  near_to(s_rigid.inverse_turn[pair], 8444249301LL, 4000000LL),
              "two boxes side by side have the mass, the center and the inertia of one box");
    cli_check((row_massed(pair, CHECK_KILOGRAM / 2) == 1u) && (s_rigid.mass[pair] == (CHECK_KILOGRAM / 2)) &&
                  near_to(s_rigid.inverse_x[pair], 2LL * CHECK_KILOGRAM, 4LL) &&
                  near_to(s_rigid.inverse_turn[pair], 33776997205LL, 16000000LL),
              "a mass of the call scales the inertia by the same factor");
    const unsigned int given =
        EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = box, .mass = CHECK_KILOGRAM,
                   .inertia = 1024LL << 24u, .center_x = CHECK_PIXELS(-60), .center_y = CHECK_PIXELS(3),
                   .given = PHYSICS_RIGID_GIVEN_MASS | PHYSICS_RIGID_GIVEN_INERTIA | PHYSICS_RIGID_GIVEN_CENTER);
    // the farthest corner is at 110, 53 from that center: 122.1 pixels. 2^14 / 1024 = 16
    cli_check((given == 1u) && (s_rigid.center_x[box] == CHECK_PIXELS(-60)) &&
                  (s_rigid.center_y[box] == CHECK_PIXELS(3)) && (s_rigid.reach[box] == 7u) &&
                  (s_rigid.inverse_turn[box] == (16LL * CHECK_KILOGRAM)),
              "an inertia and a center of the call hold as they are");
    s_rigid.flags[box] |= PHYSICS_RIGID_FREEZE_Y | PHYSICS_RIGID_FREEZE_TURN;
    (void)row_massed(box, CHECK_KILOGRAM);
    cli_check((s_rigid.inverse_x[box] == CHECK_KILOGRAM) && (s_rigid.inverse_y[box] == 0) &&
                  (s_rigid.inverse_turn[box] == 0),
              "a frozen axis has an inverse of 0");
    const unsigned int edge = row_made(PHYSICS_RIGID_DYNAMIC, 3u, 1u);
    cli_check((row_massed(edge, 0) == 0u) && (row_massed(edge, CHECK_KILOGRAM) == 1u) &&
                  (s_rigid.inverse_x[edge] == CHECK_KILOGRAM) && (s_rigid.inverse_turn[edge] == 0),
              "a body of an edge has no mass of its own, and with a mass it does not turn");
    const unsigned int wide = row_made(PHYSICS_RIGID_DYNAMIC, 4u, 1u);
    s_rigid.mass[wide] = 77;
    cli_check((row_massed(wide, CHECK_KILOGRAM) == 0u) && (s_rigid.mass[wide] == 77),
              "a hull past 1024 pixels gives 0, and the row keeps its mass");
    s_rigid.type[wide] = PHYSICS_RIGID_STATIC;
    cli_check((row_massed(wide, 0) == 1u) && (s_rigid.inverse_x[wide] == 0) && (s_rigid.inverse_y[wide] == 0) &&
                  (s_rigid.inverse_turn[wide] == 0) && (s_rigid.reach[wide] == 10u),
              "a static body takes a hull past 1024 pixels, and its inverses are 0");
}

static void turns_checked(void)
{
    // the corner of a box of 100 pixels is at 70.7 pixels, and that of a box of 200 at 141.4: the reach goes from 2^7
    // to 2^8
    world_begun(0);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    s_pieces[1] = box_of(-100, -100, 100, 100);
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    (void)row_massed(box, CHECK_KILOGRAM);
    s_rigid.turn[box] = PHYSICS_ONE;
    stepped(1u);
    const embed_i64 angle = s_rigid.angle[box];
    s_rigid.piece_first[box] = 1u;
    (void)row_massed(box, CHECK_KILOGRAM);
    stepped(1u);
    cli_check((s_rigid.reach[box] == 8u) && (angle > 0) && near_to(s_rigid.angle[box], 2 * angle, 8),
              "a body whose pieces grow keeps its spin");
    s_rigid.piece_first[box] = 0u;
    (void)row_massed(box, CHECK_KILOGRAM);
    cli_check((s_rigid.reach[box] == 7u) && (s_rigid.turn[box] == PHYSICS_ONE), "and so does one whose pieces shrink");
}

static void extremes_checked(void)
{
    // A circle of 20430 parts of a pixel at the least density has a mass of 2 parts of 2^32. Twice 2^62 passes the most
    // of 64 bits with a sign
    static const PhysicsSurface light[1] = {{.density = 1}};
    world_begun(0);
    s_rigid.surfaces = light;
    s_pieces[0] = (PhysicsPiece){.hull = {.count = 1u, .radius = 20430}};
    const unsigned int speck = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    cli_check((row_massed(speck, 0) == 1u) && (s_rigid.mass[speck] == 2) && (s_rigid.inverse_x[speck] > 0),
              "the least mass has an inverse above 0");
    // a box of 1000 pixels at the most density has 409600 kilograms. At 12000 pixels from the center of the call, its
    // inertia is 5.9 * 10^13, past the 2^39 of 39.24
    static const PhysicsSurface heavy[1] = {{.density = 4096 * PHYSICS_ONE}};
    world_begun(0);
    s_rigid.surfaces = heavy;
    s_pieces[0] = box_of(-500, -500, 500, 500);
    const unsigned int block = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    cli_check((row_massed(block, 0) == 1u) && (s_rigid.inverse_turn[block] > 0), "a heavy box turns about its center");
    s_rigid.mass[block] = 77;
    cli_check((EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = block,
                          .center_x = CHECK_PIXELS(12000), .given = PHYSICS_RIGID_GIVEN_CENTER) == 0u) &&
                  (s_rigid.mass[block] == 77),
              "an inertia past its bits gives 0, and the row stays as it is");
}

static void forces_checked(void)
{
    world_begun(0);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    for (unsigned int row = 0u; row < 4u; row += 1u)
    {
        (void)row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
        (void)row_massed(row, CHECK_KILOGRAM);
    }
    // 10 newtons on 1 kilogram: 4660337 * 2^32 / 2^40 = 18204 for each step, 4551 in each substep
    s_rigid.force_x[1] = CHECK_NEWTONS;
    s_rigid.hspeed[2] = PHYSICS_ONE;
    s_rigid.turn[2] = PHYSICS_ONE;
    s_rigid.linear_kept[2] =
        EMBED_CALL(physics_rigid.kept_part, PhysicsRigidCfg, .damping = PHYSICS_ONE, .speed = CHECK_STEPS);
    s_rigid.angular_kept[2] = s_rigid.linear_kept[2];
    s_rigid.torque[3] = CHECK_TORQUE;
    stepped(1u);
    cli_check(s_rigid.hspeed[1] == 18204, "a force");
    cli_check((s_rigid.force_x[1] == 0) && (s_rigid.torque[3] == 0), "a force and a torque hold for one step");
    // a damping of 1 at 60 steps keeps 240 / 241 in each substep: 65536 goes to 64454 after 4, near 64456 with no cut
    cli_check(near_to(s_rigid.hspeed[2], 64454, 2) && near_to(s_rigid.turn[2], 64454, 2), "a damping");
    cli_check(EMBED_CALL(physics_rigid.kept_part, PhysicsRigidCfg, .speed = CHECK_STEPS) == CHECK_FINE,
              "a damping of 0 keeps the whole speed");
    // 10000 square pixels over 1666.67 are 6 radians a square second, 1 / 600 a square step. That is 0.21333 pixels at
    // the reach of 128, 13981 in 16.16. The angle takes 1 / 600 * (1 + 2 + 3 + 4) / 16 = 0.00104167, 1118481 in 2.30
    cli_check(near_to(s_rigid.turn[3], 13981, 6) && near_to(s_rigid.angle[3], 1118481, 600), "a torque");
    // the series of physics_sine_fine is 60 below 1 at a quarter turn, and that is the cosine of 0
    cli_check(near_to(s_rigid.sine[3], 1118481, 600) && near_to(s_rigid.cosine[3], CHECK_FINE - 583, 68) &&
                  (s_rigid.cosine[1] == CHECK_FINE),
              "the sine and the cosine follow the angle, and a body that does not turn keeps them");
    // An impulse of 1 kilogram times 1 pixel goes to the right, 50 pixels under the center. Its turn is below 0.
    // -50 / 1666.67 is -0.03 radians for each step, and that is -3.84 pixels at the reach
    s_rigid.flags[0] |= PHYSICS_RIGID_ASLEEP;
    s_rigid.rest[0] = 9u;
    s_rigid.island[1] = 0u;
    s_rigid.flags[1] |= PHYSICS_RIGID_ASLEEP;
    s_rigid.flags[3] |= PHYSICS_RIGID_ASLEEP;
    s_rigid.x[0] = CHECK_PIXELS(7);
    s_rigid.y[0] = CHECK_PIXELS(80);
    EMBED_CALL(physics_rigid.pushed, PhysicsRigidCfg, .rigid = &s_rigid, .row = 0u, .x = 1LL << 24u,
               .at_x = CHECK_PIXELS(7), .at_y = CHECK_PIXELS(130));
    cli_check((s_rigid.hspeed[0] == PHYSICS_ONE) && (s_rigid.vspeed[0] == 0) && near_to(s_rigid.turn[0], -251658, 65),
              "an impulse under the center moves the body and turns it");
    cli_check(((s_rigid.flags[0] & PHYSICS_RIGID_ASLEEP) == 0u) && (s_rigid.rest[0] == 0u) &&
                  ((s_rigid.flags[1] & PHYSICS_RIGID_ASLEEP) == 0u) &&
                  ((s_rigid.flags[3] & PHYSICS_RIGID_ASLEEP) != 0u),
              "a push wakes the body and its island, and no other body");
}

static void kinds_checked(void)
{
    world_begun(CHECK_GRAVITY);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    const unsigned int kinematic = row_made(PHYSICS_RIGID_KINEMATIC, 0u, 1u);
    const unsigned int still = row_made(PHYSICS_RIGID_STATIC, 0u, 1u);
    const unsigned int frozen = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    const unsigned int out = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    const unsigned int asleep = row_made(PHYSICS_RIGID_DYNAMIC, 0u, 1u);
    const unsigned int spinning = row_made(PHYSICS_RIGID_KINEMATIC, 0u, 1u);
    s_rigid.flags[frozen] |= PHYSICS_RIGID_FREEZE_X;
    s_rigid.flags[out] &= ~PHYSICS_RIGID_SIMULATED;
    s_rigid.flags[asleep] |= PHYSICS_RIGID_ASLEEP;
    for (unsigned int row = 0u; row < s_rigid.count; row += 1u)
    {
        (void)row_massed(row, CHECK_KILOGRAM);
    }
    s_rigid.hspeed[kinematic] = PHYSICS_ONE;
    s_rigid.hspeed[still] = PHYSICS_ONE;
    s_rigid.hspeed[frozen] = PHYSICS_ONE;
    s_rigid.force_x[frozen] = CHECK_NEWTONS;
    s_rigid.turn[spinning] = 16383LL * PHYSICS_ONE;
    stepped(1u);
    cli_check((s_rigid.x[kinematic] == PHYSICS_ONE) && (s_rigid.y[kinematic] == 0),
              "a kinematic body goes 1 pixel in a step and takes no gravity");
    cli_check((s_rigid.x[still] == 0) && (s_rigid.y[still] == 0) && (s_rigid.hspeed[still] == 0),
              "a static body stays, and it has no speed");
    cli_check((s_rigid.x[frozen] == 0) && (s_rigid.hspeed[frozen] == 0) && (s_rigid.y[frozen] == 11160),
              "a frozen x keeps the place across under a force, and the body falls");
    cli_check((s_rigid.y[out] == 0) && (s_rigid.y[asleep] == 0), "a body that is not simulated or sleeps stays");
    int inside = 1;
    for (unsigned int step = 0u; step < 1000u; step += 1u)
    {
        stepped(1u);
        inside = inside && near_to(s_rigid.angle[spinning], 0, (1LL << 44u) - 1);
    }
    const embed_i64 sine = s_rigid.sine[spinning];
    const embed_i64 cosine = s_rigid.cosine[spinning];
    // each square is 2^60 at most
    const embed_i64 squares = ((sine * sine) + (cosine * cosine)) / CHECK_FINE;
    cli_check(inside && near_to(squares, CHECK_FINE, 136), "an angle stays inside 2^44, and its sine keeps its length");
}

static void compaction_checked(void)
{
    world_begun(0);
    s_pieces[0] = box_of(-50, -50, 50, 50);
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        (void)row_made((row == 2u) ? PHYSICS_RIGID_KINEMATIC : PHYSICS_RIGID_DYNAMIC, row, 1u + row);
    }
    // each column of row 2 has a value of its own
    s_rigid.flags[2] |= PHYSICS_RIGID_SLEEPS;
    s_rigid.x[2] = 101;
    s_rigid.y[2] = 102;
    s_rigid.center_x[2] = 103;
    s_rigid.center_y[2] = 104;
    s_rigid.angle[2] = 105LL << 33u;
    s_rigid.sine[2] = 106;
    s_rigid.cosine[2] = 107;
    s_rigid.hspeed[2] = 108LL << 33u;
    s_rigid.vspeed[2] = 109;
    s_rigid.turn[2] = 110;
    s_rigid.reach[2] = 11u;
    s_rigid.inverse_x[2] = 112;
    s_rigid.inverse_y[2] = 113;
    s_rigid.inverse_turn[2] = 114;
    s_rigid.mass[2] = 115;
    s_rigid.gravity_scale[2] = 116;
    s_rigid.linear_kept[2] = 117;
    s_rigid.angular_kept[2] = 118;
    s_rigid.force_x[2] = 119;
    s_rigid.force_y[2] = 120;
    s_rigid.torque[2] = 121;
    s_rigid.rest[2] = 122u;
    s_rigid.island[2] = 1u;
    s_rigid.contacts = 4u;
    s_rigid.contact[0] = (PhysicsRigidContact){.one = 0u, .other = 1u, .serial_one = 10u, .serial_other = 11u};
    s_rigid.contact[1] = (PhysicsRigidContact){.one = 0u, .other = 2u, .serial_one = 10u, .serial_other = 12u};
    s_rigid.contact[2] = (PhysicsRigidContact){.one = 2u, .other = 1u, .serial_one = 12u, .serial_other = 11u};
    s_rigid.contact[3] = (PhysicsRigidContact){
        .one = 2u, .other = PHYSICS_RIGID_GROUND, .serial_one = 12u, .serial_other = PHYSICS_RIGID_GROUND_SERIAL};
    s_rigid.kept = 3u;
    s_rigid.kept_contact[0] = (PhysicsRigidKept){.serial_one = 10u, .serial_other = 11u};
    s_rigid.kept_contact[1] = (PhysicsRigidKept){.serial_one = 10u, .serial_other = 12u, .normal = {5, 6}};
    s_rigid.kept_contact[2] =
        (PhysicsRigidKept){.serial_one = 12u, .serial_other = PHYSICS_RIGID_GROUND_SERIAL, .count = 2u};
    const embed_u32 alive[3] = {5u, 4u, 1u};
    EMBED_CALL(physics_rigid.compacted, PhysicsRigidCfg, .rigid = &s_rigid, .alive = alive);
    cli_check((s_rigid.count == 2u) && (s_rigid.type[1] == PHYSICS_RIGID_KINEMATIC) &&
                  (s_rigid.flags[1] == (PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED | PHYSICS_RIGID_SLEEPS)) &&
                  (s_rigid.serial[1] == 12u) && (s_rigid.piece_first[1] == 2u) && (s_rigid.piece_count[1] == 3u) &&
                  (s_rigid.x[1] == 101) && (s_rigid.y[1] == 102) && (s_rigid.center_x[1] == 103) &&
                  (s_rigid.center_y[1] == 104) && (s_rigid.reach[1] == 11u) && (s_rigid.gravity_scale[1] == 116) &&
                  (s_rigid.rest[1] == 122u) && (s_rigid.serial[0] == 10u),
              "the compaction moves each column of 32 bits of the row 2 to the row 1");
    cli_check((s_rigid.angle[1] == (105LL << 33u)) && (s_rigid.sine[1] == 106) && (s_rigid.cosine[1] == 107) &&
                  (s_rigid.hspeed[1] == (108LL << 33u)) && (s_rigid.vspeed[1] == 109) && (s_rigid.turn[1] == 110) &&
                  (s_rigid.inverse_x[1] == 112) && (s_rigid.inverse_y[1] == 113) && (s_rigid.inverse_turn[1] == 114) &&
                  (s_rigid.mass[1] == 115) && (s_rigid.linear_kept[1] == 117) && (s_rigid.angular_kept[1] == 118) &&
                  (s_rigid.force_x[1] == 119) && (s_rigid.force_y[1] == 120) && (s_rigid.torque[1] == 121),
              "the compaction moves each column of 64 bits of the row 2 to the row 1");
    cli_check((s_rigid.contacts == 2u) && (s_rigid.contact[0].one == 0u) && (s_rigid.contact[0].other == 1u) &&
                  (s_rigid.contact[1].one == 1u) && (s_rigid.contact[1].other == PHYSICS_RIGID_GROUND),
              "a contact of the rows 0 and 2 names the rows 0 and 1, and a contact of the row 1 goes");
    cli_check((s_rigid.kept == 2u) && (s_rigid.kept_contact[0].serial_other == 12u) &&
                  (s_rigid.kept_contact[0].normal[1] == 6) && (s_rigid.kept_contact[1].count == 2u),
              "a kept contact of a row that went goes, and the others keep their order");
    cli_check((s_rigid.island[0] == 0u) && (s_rigid.island[1] == 1u),
              "an island whose first row went has its lowest row as its first");
    cli_check((s_rigid.cosine[PHYSICS_RIGID_GROUND] == CHECK_FINE) &&
                  (s_rigid.type[PHYSICS_RIGID_GROUND] == PHYSICS_RIGID_STATIC) &&
                  (s_rigid.serial[PHYSICS_RIGID_GROUND] == PHYSICS_RIGID_GROUND_SERIAL),
              "the ground stays at its row with no turn");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    falls_checked();
    masses_checked();
    turns_checked();
    extremes_checked();
    forces_checked();
    kinds_checked();
    compaction_checked();
    return cli_on_check();
}
