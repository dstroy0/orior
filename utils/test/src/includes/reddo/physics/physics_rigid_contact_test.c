// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_contact_test.c: the check of the contacts between bodies, against numbers worked out by hand. Two
// circles change their speeds by their masses and their bounce. A box rests, slides and stops by its friction, and a
// stack stays. The filter goes by the types, the triggers, the groups and the layers. A body goes over the seam of an
// edge with no catch. The same start gives the same bytes, in each order of the rows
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
#define CHECK_SURFACES 8u
#define CHECK_PIECES 256u
// the circles of a crowd at one place. Their 9730 pairs pass the table of the contacts
#define CHECK_CROWD 140u
#define CHECK_FIXED (PHYSICS_RIGID_PIECES + 1u)
#define CHECK_ALL_LAYERS 0xffffffffu
// the bodies of the scene that each order of the rows gives the same bytes
#define CHECK_BODIES 14u
#define CHECK_LINE 256u
// the most of a value of 32 bits with a sign
#define CHECK_WORD_MOST 2147483647

static PhysicsRigid s_rigid;
static PhysicsPiece s_pieces[CHECK_PIECES];
static PhysicsPiece s_fixed[CHECK_FIXED];
static PhysicsSurface s_surfaces[CHECK_SURFACES];
static unsigned int s_pieces_count;
// the place and the angle of each body of the scene in the first run, by its serial
static embed_i64 s_places[CHECK_BODIES][3];

// whether `value` is inside `reach` of `expected`
static int near_to(embed_i64 value, embed_i64 expected, embed_i64 reach)
{
    return ((value - expected) <= reach) && ((expected - value) <= reach);
}

// the check `what`, printed with the value `value` that it read
static void check_measured(int passed, const char *what, embed_i64 value)
{
    char text[CHECK_LINE];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, what);
    mmgr_line_put(&line, ", measured ");
    mmgr_line_decimal_signed(&line, value);
    (void)mmgr_line_finish(&line);
    cli_check(passed, text);
}

// the box of `width` by `height` whole pixels about 0, 0
static PhysicsHull box_of(embed_i32 width, embed_i32 height)
{
    const embed_i32 right = CHECK_PIXELS(width) / 2;
    const embed_i32 bottom = CHECK_PIXELS(height) / 2;
    return (PhysicsHull){.x = {-right, right, right, -right}, .y = {-bottom, -bottom, bottom, bottom}, .count = 4u};
}

static PhysicsHull circle_of(embed_i32 radius)
{
    return (PhysicsHull){.count = 1u, .radius = CHECK_PIXELS(radius)};
}

// a capsule that stands, with its two centers `length` whole pixels apart
static PhysicsHull capsule_of(embed_i32 length, embed_i32 radius)
{
    return (PhysicsHull){
        .y = {-CHECK_PIXELS(length) / 2, CHECK_PIXELS(length) / 2}, .count = 2u, .radius = CHECK_PIXELS(radius)};
}

// a world with no body and the gravity `gravity` down. Each layer hits each layer, and each surface has a friction of 0
// and no bounce
static void world_begun(embed_i32 gravity)
{
    PhysicsRules rules = {.gravity_y = gravity, .contact_speed = CHECK_CONTACT_SPEED};
    for (unsigned int layer = 0u; layer < PHYSICS_LAYERS; layer += 1u)
    {
        rules.matrix[layer] = CHECK_ALL_LAYERS;
    }
    for (unsigned int surface = 0u; surface < CHECK_SURFACES; surface += 1u)
    {
        s_surfaces[surface] = (PhysicsSurface){.friction_mix = PHYSICS_MIX_MEAN,
                                               .bounciness_mix = PHYSICS_MIX_MAXIMUM,
                                               .send_layers = CHECK_ALL_LAYERS,
                                               .receive_layers = CHECK_ALL_LAYERS,
                                               .effector = PHYSICS_NO_EFFECTOR,
                                               .density = PHYSICS_ONE};
    }
    EMBED_CALL(physics_rigid.begun, PhysicsRigidCfg, .rigid = &s_rigid, .rules = &rules);
    s_rigid.pieces = s_pieces;
    s_rigid.surfaces = s_surfaces;
    s_rigid.fixed = s_fixed;
    s_pieces_count = 0u;
}

// A row more of the type `type` with the hull `hull` and the surface `surface`, at `x`, `y` in 16.16. Its serial is its
// row plus 10. The answer is the row
static unsigned int row_made(unsigned int type, PhysicsHull hull, unsigned int surface, embed_i32 x, embed_i32 y)
{
    const unsigned int row = s_rigid.count;
    s_rigid.count += 1u;
    s_pieces[s_pieces_count] = (PhysicsPiece){.hull = hull, .surface = surface};
    s_rigid.type[row] = type;
    s_rigid.flags[row] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED;
    s_rigid.serial[row] = 10u + row;
    s_rigid.piece_first[row] = s_pieces_count;
    s_rigid.piece_count[row] = 1u;
    s_rigid.x[row] = x;
    s_rigid.y[row] = y;
    s_rigid.cosine[row] = CHECK_FINE;
    s_rigid.gravity_scale[row] = PHYSICS_ONE;
    s_rigid.linear_kept[row] = CHECK_FINE;
    s_rigid.angular_kept[row] = CHECK_FINE;
    s_rigid.island[row] = row;
    s_pieces_count += 1u;
    (void)EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = row,
                     .given = PHYSICS_RIGID_GIVEN_MASS, .mass = CHECK_KILOGRAM);
    return row;
}

static void row_turned(unsigned int row, embed_i64 sine, embed_i64 cosine, embed_i64 angle)
{
    s_rigid.angle[row] = angle;
    s_rigid.sine[row] = sine;
    s_rigid.cosine[row] = cosine;
}

static void stepped(unsigned int count)
{
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(physics_rigid.stepped, PhysicsRigidCfg, .rigid = &s_rigid);
    }
}

// Two circles of 50 pixels, the first at 1 pixel a step toward the second, with the bounce `bounce` and the kilograms
// `kilograms` of the second. The run ends after their impact
static void circles_met(embed_i32 bounce, embed_i64 kilograms)
{
    world_begun(0);
    s_surfaces[0].bounciness = bounce;
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 0u, 0, 0);
    const unsigned int second = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 0u, CHECK_PIXELS(150), 0);
    (void)EMBED_CALL(physics_rigid.massed, PhysicsRigidCfg, .rigid = &s_rigid, .row = second,
                     .given = PHYSICS_RIGID_GIVEN_MASS, .mass = kilograms * CHECK_KILOGRAM);
    s_rigid.hspeed[0] = PHYSICS_ONE;
    stepped(80u);
}

static void impacts_checked(void)
{
    // circles of 50 pixels and 1 kilogram, bounce 1, no gravity. The first goes 1 pixel a step at the second, 50 pixels
    // away. Equal masses change their speeds
    circles_met(PHYSICS_ONE, 1);
    cli_check(near_to(s_rigid.hspeed[0], 0, 64) && near_to(s_rigid.hspeed[1], PHYSICS_ONE, 64), "equal masses");
    // with 3 kilograms: (1 - 3) / 4 = -0.5 and 2 / 4 = 0.5
    circles_met(PHYSICS_ONE, 3);
    cli_check(near_to(s_rigid.hspeed[0], -32768, 64) && near_to(s_rigid.hspeed[1], 32768, 64), "one against three");
    // no bounce: both go at half of the speed
    circles_met(0, 1);
    cli_check(near_to(s_rigid.hspeed[0], 32768, 64) && near_to(s_rigid.hspeed[1], 32768, 64), "no bounce");
    // a speed at or below the threshold of the bounce does not come back
    world_begun(0);
    s_surfaces[0].bounciness = PHYSICS_ONE;
    s_rigid.rules.bounce_speed = PHYSICS_ONE;
    s_rigid.rules.hit_speed = PHYSICS_ONE / 2;
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(20, 400), 0u, CHECK_PIXELS(80), 0);
    s_rigid.hspeed[0] = PHYSICS_ONE;
    unsigned int hits = 0u;
    unsigned int touches = 0u;
    unsigned int hit_at = 99u;
    unsigned int touch_at = 99u;
    for (unsigned int step = 0u; step < 40u; step += 1u)
    {
        stepped(1u);
        const unsigned int state = (s_rigid.contacts == 1u) ? s_rigid.contact[0].state : 0u;
        hit_at = (((state & PHYSICS_CONTACT_HIT) != 0u) && (hits == 0u)) ? step : hit_at;
        touch_at = (((state & PHYSICS_CONTACT_TOUCHES) != 0u) && (touches == 0u)) ? step : touch_at;
        hits += (unsigned int)((state & PHYSICS_CONTACT_HIT) != 0u);
        touches += (unsigned int)((state & PHYSICS_CONTACT_TOUCHES) != 0u);
    }
    cli_check(near_to(s_rigid.hspeed[0], 0, 64) && near_to(s_rigid.x[0], CHECK_PIXELS(20), PHYSICS_ONE / 32),
              "a slow impact on a wall stops at the wall");
    cli_check((hits == 1u) && (hit_at == touch_at) && (touches > 10u),
              "a fast impact gives the state of a hit once, in the first step that touches");
}

static void rests_checked(void)
{
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(50));
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, 0, CHECK_PIXELS(-50));
    int still = 1;
    embed_i64 lowest = 0;
    embed_i64 leaned = 0;
    for (unsigned int step = 0u; step < 120u; step += 1u)
    {
        stepped(1u);
        const embed_i64 sunk = (embed_i64)s_rigid.y[box] - CHECK_PIXELS(-50);
        lowest = (sunk > lowest) ? sunk : lowest;
        leaned = (s_rigid.angle[box] > leaned) ? s_rigid.angle[box] : leaned;
        still = still && near_to(s_rigid.x[box], 0, PHYSICS_ONE - 1) && near_to(sunk, 0, PHYSICS_ONE - 1) &&
                near_to(s_rigid.angle[box], 0, 1073742);
    }
    check_measured(still && (s_rigid.contact[0].count == 2u), "a box on a floor rests for 120 steps on 2 points",
                   lowest);
    check_measured(still, "its angle stays inside 0.001 radians", leaned);
    // the impulses of 4 substeps hold the weight: 2 points of 17858 / 4 / 2 for 1 kilogram, 571456 in 39.24
    cli_check(near_to(s_rigid.kept_contact[0].normal[0], 571456, 4000) &&
                  near_to(s_rigid.kept_contact[0].normal[1], 571456, 4000),
              "the two points share the weight");
}

static void slides_checked(void)
{
    world_begun(CHECK_GRAVITY);
    // the mean of 1 and 0.25 is 0.5
    s_surfaces[0].friction = PHYSICS_ONE;
    s_surfaces[1].friction = PHYSICS_ONE / 4;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 1u, 0, CHECK_PIXELS(50));
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, 0, CHECK_PIXELS(-50));
    s_rigid.hspeed[box] = CHECK_PIXELS(4);
    // it slows by 0.5 * 0.2725 = 0.13625 a step, and it stops after 30 steps, 16 / (2 * 0.13625) = 58.7 pixels on
    stepped(28u);
    const embed_i64 late = s_rigid.hspeed[box];
    stepped(4u);
    const embed_i64 stopped = s_rigid.hspeed[box];
    stepped(20u);
    check_measured((late > 0) && near_to(stopped, 0, 64) && near_to(s_rigid.x[box], 3846963, PHYSICS_ONE),
                   "a box slides 58.7 pixels and stops after 30 steps", s_rigid.x[box]);
}

// The speed along the slope and the move of a box of 100 after 60 steps on a slope with a tangent of 0.5, at the
// friction `friction`
static embed_i64 slope_run(embed_i32 friction, embed_i64 *move)
{
    // the sine and the cosine of the slope are 0.4472136 and 0.8944272, and its angle is 0.4636476
    const embed_i64 sine = 480191941LL;
    const embed_i64 cosine = 960383882LL;
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = friction;
    const unsigned int slope = row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, 0);
    row_turned(slope, sine, cosine, 497837829LL);
    // the center of the box is 100 pixels along the way out of the slope, 0.4472136, -0.8944272
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, 2930859, -5861718);
    row_turned(box, sine, cosine, 497837829LL);
    stepped(60u);
    const embed_i64 across = (embed_i64)s_rigid.x[box] - 2930859;
    const embed_i64 down = (embed_i64)s_rigid.y[box] + 5861718;
    *move = ((across * cosine) + (down * sine)) / CHECK_FINE;
    return ((s_rigid.hspeed[box] * cosine) + (s_rigid.vspeed[box] * sine)) / CHECK_FINE;
}

static void slopes_checked(void)
{
    embed_i64 move = 0;
    (void)slope_run(39322, &move);
    check_measured(near_to(move, 0, PHYSICS_ONE - 1), "a friction of 0.6 holds a box on a slope of 0.5", move);
    // 60 * 0.2725 * (0.44721 - 0.4 * 0.89443) = 1.462 pixels a step
    const embed_i64 slides = slope_run(26214, &move);
    check_measured(near_to(slides, 95814, 6554), "a friction of 0.4 lets it slide at 1.462 pixels a step", slides);
}

static void stacks_checked(void)
{
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(50));
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        // a row below 5 fits a value with a sign
        (void)row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, 0, CHECK_PIXELS(-50 - (100 * (embed_i32)at)));
    }
    embed_i64 most_x = 0;
    embed_i64 most_y = 0;
    for (unsigned int step = 0u; step < 300u; step += 1u)
    {
        stepped(1u);
        for (unsigned int row = 1u; row < 6u; row += 1u)
        {
            const embed_i64 across = s_rigid.x[row];
            const embed_i64 down = (embed_i64)s_rigid.y[row] + CHECK_PIXELS(100 * (embed_i32)row) - CHECK_PIXELS(50);
            most_x = ((across < 0) ? -across : across) > most_x ? ((across < 0) ? -across : across) : most_x;
            most_y = ((down < 0) ? -down : down) > most_y ? ((down < 0) ? -down : down) : most_y;
        }
    }
    check_measured(most_y < PHYSICS_ONE, "5 boxes on each other stay within 1 pixel down", most_y);
    check_measured(most_x < PHYSICS_ONE, "5 boxes on each other stay within 1 pixel across", most_x);
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(50));
    // each capsule is 90 pixels high
    (void)row_made(PHYSICS_RIGID_DYNAMIC, capsule_of(50, 20), 0u, 0, CHECK_PIXELS(-45));
    (void)row_made(PHYSICS_RIGID_DYNAMIC, capsule_of(50, 20), 0u, 0, CHECK_PIXELS(-135));
    stepped(60u);
    check_measured(near_to(s_rigid.x[2], 0, PHYSICS_ONE) && near_to(s_rigid.y[2], CHECK_PIXELS(-135), PHYSICS_ONE) &&
                       near_to(s_rigid.y[1], CHECK_PIXELS(-45), PHYSICS_ONE),
                   "a capsule that stands on a capsule rests for 60 steps", s_rigid.y[2]);
}

// The state of the contact of two boxes after a step, or 99 where they have none. They overlap by 2 pixels, and they
// have the two types and the surfaces 0 and 1
static unsigned int pair_state(unsigned int type, unsigned int other_type)
{
    s_rigid.count = 0u;
    s_rigid.kept = 0u;
    s_pieces_count = 0u;
    (void)row_made(type, box_of(100, 100), 0u, 0, 0);
    (void)row_made(other_type, box_of(100, 100), 1u, CHECK_PIXELS(98), 0);
    stepped(1u);
    return (s_rigid.contacts == 1u) ? s_rigid.contact[0].state : 99u;
}

static void filters_checked(void)
{
    const unsigned int none = 99u;
    const unsigned int trigger = PHYSICS_CONTACT_TOUCHES | PHYSICS_CONTACT_TRIGGER;
    world_begun(0);
    cli_check((pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_STATIC) == PHYSICS_CONTACT_TOUCHES) &&
                  (s_rigid.hspeed[0] < 0),
              "a dynamic box parts from a static one");
    cli_check((pair_state(PHYSICS_RIGID_KINEMATIC, PHYSICS_RIGID_STATIC) == none) &&
                  (pair_state(PHYSICS_RIGID_KINEMATIC, PHYSICS_RIGID_KINEMATIC) == none),
              "a kinematic box meets no box that is not dynamic");
    s_surfaces[0].trigger = 1u;
    cli_check(pair_state(PHYSICS_RIGID_STATIC, PHYSICS_RIGID_STATIC) == none,
              "two static boxes with a trigger give no contact");
    cli_check((pair_state(PHYSICS_RIGID_KINEMATIC, PHYSICS_RIGID_STATIC) == trigger) &&
                  (pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_STATIC) == trigger) && (s_rigid.hspeed[0] == 0),
              "a trigger has its state and no force");
    s_surfaces[1].trigger = 1u;
    cli_check((pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_STATIC) == trigger) && (s_rigid.hspeed[0] == 0) &&
                  (s_rigid.contact[0].count == 0u),
              "two triggers, one of them on a dynamic box, give their state and no force");
    world_begun(0);
    s_surfaces[0].edge = 1u;
    s_surfaces[1].edge = 1u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none, "two edges give no contact");
    world_begun(0);
    s_surfaces[0].group = 3;
    s_surfaces[1].group = 3;
    s_rigid.rules.matrix[0] = 0u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == PHYSICS_CONTACT_TOUCHES,
              "one group above 0 gives a contact past the layers");
    s_surfaces[0].group = -3;
    s_surfaces[1].group = -3;
    s_rigid.rules.matrix[0] = CHECK_ALL_LAYERS;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none, "one group below 0 gives none");
    s_surfaces[1].group = 3;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == PHYSICS_CONTACT_TOUCHES,
              "two groups leave the pair to the layers");
}

static void layers_checked(void)
{
    const unsigned int none = 99u;
    world_begun(0);
    s_surfaces[0].layer = 2u;
    s_surfaces[1].layer = 31u;
    s_rigid.rules.matrix[2] = 1u << 2u;
    s_rigid.rules.matrix[31] = 1u << 31u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none,
              "two layers that do not hit in the matrix give no contact");
    s_surfaces[0].include_layers = 1u << 31u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == PHYSICS_CONTACT_TOUCHES,
              "one side with an include layer decides alone");
    s_surfaces[0].exclude_layers = 1u << 31u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none,
              "an exclude layer wins over an include layer");
    s_surfaces[0].exclude_layers = 0u;
    s_surfaces[1].exclude_layers = 1u << 2u;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none,
              "two views that differ with a priority of 0 each give no contact");
    s_surfaces[0].priority = 1;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == PHYSICS_CONTACT_TOUCHES,
              "with priorities of 1 and 0 the first side decides");
    s_surfaces[1].priority = 2;
    cli_check(pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC) == none,
              "with priorities of 1 and 2 the second side decides");
    // the box is on the layer 2 and the floor on the layer 31
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].layer = 31u;
    s_surfaces[1].layer = 2u;
    s_surfaces[1].receive_layers = ~(1u << 31u);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(50));
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 1u, 0, CHECK_PIXELS(-50));
    stepped(10u);
    cli_check((s_rigid.vspeed[box] == 178560) && (s_rigid.contacts == 1u) &&
                  ((s_rigid.contact[0].state & PHYSICS_CONTACT_TOUCHES) != 0u),
              "a box that receives no force from the layer of the floor falls through it and touches it");
    // the lower box sends no force to the upper one, and it takes one from it
    world_begun(0);
    s_surfaces[1].send_layers = 0u;
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 1u, CHECK_PIXELS(100), 0);
    s_rigid.hspeed[0] = PHYSICS_ONE;
    stepped(2u);
    cli_check((s_rigid.hspeed[0] == PHYSICS_ONE) && near_to(s_rigid.hspeed[1], PHYSICS_ONE, 64),
              "a side that takes no force keeps its speed, and the other side takes the whole change");
}

// the friction and the bounce of the contact of the surfaces 0 and 1
static int mixes_to(embed_i32 friction, embed_i32 bounciness, embed_i32 reach)
{
    (void)pair_state(PHYSICS_RIGID_DYNAMIC, PHYSICS_RIGID_DYNAMIC);
    return near_to(s_rigid.contact[0].friction, friction, reach) &&
           near_to(s_rigid.contact[0].bounciness, bounciness, reach);
}

static void materials_checked(void)
{
    world_begun(0);
    // 0.25 and 0.64: the average is 0.445, the root of the product 0.4 and the product 0.16
    s_surfaces[0].friction = 16384;
    s_surfaces[1].friction = 41943;
    s_surfaces[0].bounciness = 16384;
    s_surfaces[1].bounciness = 41943;
    s_surfaces[0].friction_mix = PHYSICS_MIX_AVERAGE;
    s_surfaces[1].friction_mix = PHYSICS_MIX_AVERAGE;
    s_surfaces[0].bounciness_mix = PHYSICS_MIX_AVERAGE;
    s_surfaces[1].bounciness_mix = PHYSICS_MIX_MEAN;
    cli_check(mixes_to(29163, 26214, 2), "the average, and the mean over the average");
    s_surfaces[0].friction_mix = PHYSICS_MIX_MULTIPLY;
    s_surfaces[1].bounciness_mix = PHYSICS_MIX_MINIMUM;
    cli_check(mixes_to(10486, 16384, 2), "the product, and the least");
    s_surfaces[1].friction_mix = PHYSICS_MIX_MAXIMUM;
    s_surfaces[0].bounciness_priority = 1;
    cli_check(mixes_to(41943, 29163, 2), "the greatest, and the mix of the greater priority");
}

static void products_checked(void)
{
    // a bounce of 200 on each side has a product of 40000, and a resistance of 100 at a radius of 500 pixels gives
    // 50000 pixels. Each passes 32 bits in 16.16
    world_begun(0);
    s_surfaces[0].bounciness = CHECK_PIXELS(200);
    s_surfaces[0].bounciness_mix = PHYSICS_MIX_MULTIPLY;
    s_surfaces[0].rolling_resistance = CHECK_PIXELS(100);
    (void)row_made(PHYSICS_RIGID_STATIC, circle_of(500), 0u, 0, 0);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(500), 0u, CHECK_PIXELS(1000), 0);
    stepped(1u);
    cli_check((s_rigid.contacts == 1u) && (s_rigid.contact[0].bounciness == CHECK_WORD_MOST),
              "a product of two bounces stays at the most of 32 bits");
    cli_check((s_rigid.contacts == 1u) && (s_rigid.contact[0].rolling == CHECK_WORD_MOST),
              "a resistance times a radius stays at the most of 32 bits");
}

static void surfaces_checked(void)
{
    // a belt at 2 pixels a step to the right on the upper side
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    s_surfaces[1].friction = PHYSICS_ONE / 2;
    s_surfaces[1].tangent_speed = CHECK_PIXELS(2);
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 1u, 0, CHECK_PIXELS(50));
    const unsigned int box = row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, 0, CHECK_PIXELS(-50));
    stepped(60u);
    cli_check(near_to(s_rigid.hspeed[box], CHECK_PIXELS(2), 640), "a tangent speed takes a box along to the right");
    // the same belt with the higher serial, and thus the second body of the contact
    s_rigid.serial[0] = 99u;
    s_rigid.hspeed[box] = 0;
    stepped(60u);
    cli_check(near_to(s_rigid.hspeed[box], CHECK_PIXELS(2), 640),
              "a belt goes the same way in each order of the serials");
    // a circle that rolls at 2 pixels a step on 0.5 pixels of resistance slows by 0.5 / 50 * 0.2725 / 1.5 = 0.00182 a
    // step
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE;
    s_surfaces[1].friction = PHYSICS_ONE;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(4000, 100), 1u, 0, CHECK_PIXELS(50));
    const unsigned int ball = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(50), 0u, 0, CHECK_PIXELS(-50));
    s_rigid.hspeed[ball] = CHECK_PIXELS(2);
    // the reach of the ball is 2^6
    s_rigid.turn[ball] = (CHECK_PIXELS(2) / 50) * 64LL;
    stepped(120u);
    const embed_i64 free = s_rigid.hspeed[ball];
    s_surfaces[1].rolling_resistance = 655;
    stepped(120u);
    // 120 steps of 0.01 * 0.2725 / 1.5 are 0.218 pixels a step, 14287
    check_measured(near_to(free, CHECK_PIXELS(2), 640), "a ball with no rolling resistance rolls on", free);
    check_measured(near_to(free - s_rigid.hspeed[ball], 14287, 640), "a rolling resistance slows a ball",
                   free - s_rigid.hspeed[ball]);
}

// A floor of segments of 100 pixels from -500 to 500 at `down`, as one edge with its ghost points
static void seams_made(void)
{
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        // a place below 10 fits a value with a sign
        const embed_i32 left = CHECK_PIXELS(-500 + (100 * (embed_i32)at));
        s_fixed[at] = (PhysicsPiece){.hull = {.x = {left, left + CHECK_PIXELS(100)}, .count = 2u},
                                     .surface = 1u,
                                     .ghosts = ((at > 0u) ? 1u : 0u) | ((at < 9u) ? 2u : 0u),
                                     .ghost = {{left - CHECK_PIXELS(100), 0}, {left + CHECK_PIXELS(200), 0}}};
    }
    s_rigid.fixed_count = 10u;
}

static void seams_checked(void)
{
    // a box with no friction goes over 6 seams from 64 places. A catch takes its speed
    embed_i64 slowest = CHECK_PIXELS(4);
    embed_i64 highest = 0;
    for (embed_i32 start = 0; start < 64; start += 1)
    {
        world_begun(CHECK_GRAVITY);
        s_surfaces[1].edge = 1u;
        seams_made();
        const unsigned int box =
            row_made(PHYSICS_RIGID_DYNAMIC, box_of(40, 40), 0u, CHECK_PIXELS(-300) + (start * 4096), CHECK_PIXELS(-20));
        s_rigid.hspeed[box] = CHECK_PIXELS(4);
        stepped(150u);
        const embed_i64 up = CHECK_PIXELS(-20) - (embed_i64)s_rigid.y[box];
        slowest = (s_rigid.hspeed[box] < slowest) ? s_rigid.hspeed[box] : slowest;
        highest = (up > highest) ? up : highest;
    }
    check_measured(near_to(slowest, CHECK_PIXELS(4), 640) && (highest < PHYSICS_ONE),
                   "a box goes over the seams of a level edge with no catch", slowest);
    // The edge goes level to 0 and then down at 45 degrees. A ball on its corner rests on the corner, 20 pixels away
    world_begun(CHECK_GRAVITY);
    s_surfaces[1].edge = 1u;
    s_fixed[0] = (PhysicsPiece){.hull = {.x = {CHECK_PIXELS(-100), 0}, .count = 2u},
                                .surface = 1u,
                                .ghosts = 2u,
                                .ghost = {{0, 0}, {CHECK_PIXELS(100), CHECK_PIXELS(100)}}};
    s_fixed[1] = (PhysicsPiece){.hull = {.x = {0, CHECK_PIXELS(100)}, .y = {0, CHECK_PIXELS(100)}, .count = 2u},
                                .surface = 1u,
                                .ghosts = 1u,
                                .ghost = {{CHECK_PIXELS(-100), 0}, {0, 0}}};
    s_rigid.fixed_count = 2u;
    // 20 pixels from the corner at 22.5 degrees to the right of the way up
    const unsigned int ball = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(20), 0u, 501598, -1210966);
    s_rigid.gravity_scale[ball] = 0;
    stepped(1u);
    cli_check((s_rigid.contacts > 0u) && near_to(s_rigid.x[ball], 501598, 64) && near_to(s_rigid.y[ball], -1210966, 64),
              "a ball on a corner that bends away has the corner, and nothing pushes it off");
    int across = 1;
    for (unsigned int at = 0u; at < s_rigid.contacts; at += 1u)
    {
        // the ground is the second body, and thus the unit points from the ball to the corner
        across = across && near_to(s_rigid.contact[at].normal_x, -410903207LL, 100000) &&
                 near_to(s_rigid.contact[at].normal_y, 992008094LL, 100000);
    }
    cli_check(across, "the unit at such a corner is the line to it");
}

// the scene of CHECK_BODIES bodies that fall on a floor, with the rows in the order that `turned` gives
static void scene_run(unsigned int turned)
{
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    s_surfaces[0].bounciness = PHYSICS_ONE / 4;
    for (unsigned int at = 0u; at < CHECK_BODIES; at += 1u)
    {
        const unsigned int body = (turned != 0u) ? ((at * 5u) + 3u) % CHECK_BODIES : at;
        // a body below 14 fits a value with a sign
        const embed_i32 place = (embed_i32)body;
        const PhysicsHull hulls[3] = {box_of(40 + place, 30), circle_of(15 + place), capsule_of(30, 10 + place)};
        const unsigned int row = (body == 0u)
                                     ? row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(50))
                                     : row_made(PHYSICS_RIGID_DYNAMIC, hulls[body % 3u], 0u,
                                                CHECK_PIXELS((place % 3) * 21), CHECK_PIXELS(-60 * place));
        s_rigid.serial[row] = 100u + body;
    }
    stepped(200u);
}

static void replays_checked(void)
{
    scene_run(0u);
    for (unsigned int row = 0u; row < CHECK_BODIES; row += 1u)
    {
        s_places[row][0] = s_rigid.x[row];
        s_places[row][1] = s_rigid.y[row];
        s_places[row][2] = s_rigid.angle[row];
    }
    int inside = 1;
    for (unsigned int row = 1u; row < CHECK_BODIES; row += 1u)
    {
        inside = inside && (s_rigid.y[row] < 0);
    }
    cli_check(inside && (s_rigid.contacts > CHECK_BODIES), "13 bodies that fall in a heap stay over the floor");
    for (unsigned int turned = 0u; turned < 2u; turned += 1u)
    {
        scene_run(turned);
        int same = 1;
        for (unsigned int row = 0u; row < CHECK_BODIES; row += 1u)
        {
            const embed_i64 *const place = s_places[s_rigid.serial[row] - 100u];
            same = same && (place[0] == s_rigid.x[row]) && (place[1] == s_rigid.y[row]) &&
                   (place[2] == s_rigid.angle[row]);
        }
        cli_check(same, (turned == 0u) ? "the same start gives the same bytes"
                                       : "the rows in another order with the same serials give the same bytes");
    }
}

static void bounds_checked(void)
{
    world_begun(CHECK_GRAVITY);
    for (unsigned int at = 0u; at < CHECK_FIXED; at += 1u)
    {
        s_fixed[at] = (PhysicsPiece){.hull = circle_of(1)};
    }
    s_rigid.fixed_count = CHECK_FIXED;
    stepped(1u);
    cli_check((s_rigid.refused == 1u) && (s_rigid.contacts == 0u), "a piece past the table of the fixed boxes counts");
    // a body that falls past the end of its places comes back on the other side, and nothing stops the step
    world_begun(CHECK_GRAVITY);
    s_surfaces[0].friction = PHYSICS_ONE / 2;
    (void)row_made(PHYSICS_RIGID_STATIC, box_of(1000, 100), 0u, 0, CHECK_PIXELS(32000));
    const unsigned int box =
        row_made(PHYSICS_RIGID_DYNAMIC, box_of(100, 100), 0u, CHECK_PIXELS(2000), CHECK_PIXELS(32700));
    int past = 0;
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        stepped(1u);
        past = past || (s_rigid.y[box] < 0);
    }
    cli_check(past && (s_rigid.contacts == 0u), "a body past 32768 pixels wraps and meets nothing");
}

// two circles that touch, far to the right of a crowd, and one step. The answer is 1 where the two have their contact
// and no pair stays out
static int crowd_passed(void)
{
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(10), 0u, CHECK_PIXELS(1000), 0);
    (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(10), 0u, CHECK_PIXELS(1015), 0);
    stepped(1u);
    return (s_rigid.contacts == 1u) && ((s_rigid.contact[0].state & PHYSICS_CONTACT_TOUCHES) != 0u) &&
           (s_rigid.refused == 0u);
}

static void crowds_checked(void)
{
    world_begun(0);
    const unsigned int row = row_made(PHYSICS_RIGID_DYNAMIC, circle_of(10), 0u, 0, 0);
    for (unsigned int at = 1u; at < CHECK_CROWD; at += 1u)
    {
        s_pieces[s_pieces_count] = s_pieces[0];
        s_pieces_count += 1u;
    }
    s_rigid.piece_count[row] = CHECK_CROWD;
    cli_check(crowd_passed(), "the pieces of one body take no place of a contact");
    world_begun(0);
    s_surfaces[1].layer = 1u;
    s_rigid.rules.matrix[1] = ~2u;
    for (unsigned int at = 0u; at < CHECK_CROWD; at += 1u)
    {
        (void)row_made(PHYSICS_RIGID_DYNAMIC, circle_of(10), 1u, 0, 0);
    }
    cli_check(crowd_passed(), "the bodies of a layer that does not hit itself take no place of a contact");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    impacts_checked();
    rests_checked();
    slides_checked();
    slopes_checked();
    stacks_checked();
    filters_checked();
    layers_checked();
    materials_checked();
    products_checked();
    surfaces_checked();
    seams_checked();
    replays_checked();
    bounds_checked();
    crowds_checked();
    return cli_on_check();
}
