// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_variable.c: the read and the write of a variable of an instance, as GameMaker gives each one. Most variables
// are a row of their table. `speed` and `direction` come from `hspeed` and `vspeed`, and a write of either keeps the
// other. A write of the gravity or its direction works out the pull of the gravity across and down once. A write of
// `image_angle` works out its cosine and its sine once, and a write of a scale keeps its value. A strength or a damping
// stays from 0 to 1.
//
// `phy_mass` reads the mass of the body, and a write leaves it. `phy_rotation` is its angle in degrees, and
// `phy_angular_velocity` is its spin in degrees for each second
#include "../../base/arith/arith.h"
#include "world_internal.h"

// the pixels of a value in 16.16, and the value in 16.16 of a number of pixels inside its range
static double variable_pixels(embed_i32 value)
{
    return (double)value / 65536.0;
}

static embed_i32 variable_fixed(double pixels)
{
    const double bounded = (pixels < -32768.0) ? -32768.0 : ((pixels > 32767.0) ? 32767.0 : pixels);
    // a number from -32768 to 32767 times 65536 lies inside 32 bits
    return (embed_i32)arith_round_whole(bounded * 65536.0);
}

// the speed of the row, and its direction in degrees from 0 up to 360, as GameMaker turns: 90 is up
static double variable_speed(const Reddo2dWorld *world, unsigned int row)
{
    return arith_hypot(variable_pixels(world->hspeed[row]), variable_pixels(world->vspeed[row]));
}

static double variable_direction(const Reddo2dWorld *world, unsigned int row)
{
    const double turn = arith_atan2(-variable_pixels(world->vspeed[row]), variable_pixels(world->hspeed[row])) *
                        (180.0 / 3.14159265358979323846);
    return (turn < 0.0) ? (turn + 360.0) : turn;
}

// the degrees of a turn of one radian
#define VARIABLE_DEGREES (180.0 / 3.14159265358979323846)

// the steps of the game in each second, at least 1
static double variable_steps(const Reddo2dWorld *world)
{
    return (world->game->speed != 0u) ? (double)world->game->speed : 1.0;
}

// The mass of the row in 16.16. A row whose inverse mass the world keeps has the inverse of it. Else the row has the
// mass of the box of its mask at the density of its object
static embed_i32 variable_mass(const Reddo2dWorld *world, unsigned int row)
{
    const embed_i32 inverse = world->inverse_mass[row];
    if (inverse > 0)
    {
        // an inverse in 8.24 gives a mass of 2 to the power 24 over it, in pixels
        return variable_fixed(16777216.0 / (double)inverse);
    }
    PhysicsBox box = world_box_still(world, row);
    PhysicsMass mass = {0};
    EMBED_CALL(physics_body.boxed, PhysicsCfg, .box = &box,
               .density = world->game->objects[world->object[row]].value[REDDO2D_OBJECT_DENSITY], .mass_out = &mass);
    return mass.mass;
}

// the speed `speed` toward the direction `direction` in degrees, put in the speed across and down of the row
static void variable_moved(Reddo2dWorld *world, unsigned int row, double speed, double direction)
{
    const double turn = direction * (3.14159265358979323846 / 180.0);
    world->hspeed[row] = variable_fixed(speed * arith_cos(turn));
    world->vspeed[row] = variable_fixed(-speed * arith_sin(turn));
}

void world_unweighed(Reddo2dWorld *world, unsigned int row)
{
    const int boned = world->ragdoll[row] != REDDO2D_NONE;
    world->inverse_mass[row] = boned ? world->inverse_mass[row] : 0;
    world->inverse_inertia[row] = boned ? world->inverse_inertia[row] : 0;
}

void world_angle_put(Reddo2dWorld *world, unsigned int row, embed_i32 value)
{
    Reddo2dTransform turned = {.angle = value, .shear = world->image_shear[row]};
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &turned);
    world->image_angle[row] = value;
    world->turn_cosine[row] = turned.turn[0];
    world->turn_sine[row] = turned.turn[1];
    world->rise_cosine[row] = turned.turn[2];
    world->rise_sine[row] = turned.turn[3];
}

embed_i32 world_variable(const Reddo2dWorld *world, unsigned int row, unsigned int variable)
{
    if (variable >= REDDO2D_VARIABLE_OWN)
    {
        return world->variable[variable - REDDO2D_VARIABLE_OWN][row];
    }
    if (variable >= REDDO2D_VARIABLE_ALARM)
    {
        return REDDO2D_FIXED(world->alarm[variable - REDDO2D_VARIABLE_ALARM][row]);
    }
    if (REDDO2D_VARIABLE_OF_PARENT(variable))
    {
        return world_tree_local(world, row, variable - REDDO2D_VARIABLE_LOCAL_X);
    }
    switch (variable)
    {
    case REDDO2D_VARIABLE_X:
        return world->x[row];
    case REDDO2D_VARIABLE_Y:
        return world->y[row];
    case REDDO2D_VARIABLE_HSPEED:
        return world->hspeed[row];
    case REDDO2D_VARIABLE_VSPEED:
        return world->vspeed[row];
    case REDDO2D_VARIABLE_SPEED:
        return variable_fixed(variable_speed(world, row));
    case REDDO2D_VARIABLE_DIRECTION:
        return variable_fixed(variable_direction(world, row));
    case REDDO2D_VARIABLE_GRAVITY:
        return world->gravity[row];
    case REDDO2D_VARIABLE_GRAVITY_DIRECTION:
        return world->gravity_direction[row];
    case REDDO2D_VARIABLE_FRICTION:
        return world->friction[row];
    case REDDO2D_VARIABLE_IMAGE_INDEX:
        return world->image_index[row];
    case REDDO2D_VARIABLE_IMAGE_SPEED:
        return world->image_speed[row];
    case REDDO2D_VARIABLE_IMAGE_XSCALE:
        return world->image_xscale[row];
    case REDDO2D_VARIABLE_IMAGE_YSCALE:
        return world->image_yscale[row];
    case REDDO2D_VARIABLE_IMAGE_ANGLE:
        return world->image_angle[row];
    case REDDO2D_VARIABLE_IMAGE_ALPHA:
        return world->image_alpha[row];
    case REDDO2D_VARIABLE_DEPTH:
        return world->depth[row];
    case REDDO2D_VARIABLE_VISIBLE:
        return ((world->flags[row] & REDDO2D_VISIBLE) != 0u) ? REDDO2D_FIXED(1) : 0;
    case REDDO2D_VARIABLE_ACTIVE:
        return ((world->flags[row] & REDDO2D_INACTIVE_SELF) == 0u) ? REDDO2D_FIXED(1) : 0;
    case REDDO2D_VARIABLE_SPRITE_INDEX:
        // the place of a sprite is far below 32768, and REDDO2D_NONE reads as -1
        return REDDO2D_FIXED((embed_i32)world->sprite[row]);
    case REDDO2D_VARIABLE_STRENGTH:
        return world->strength[row];
    case REDDO2D_VARIABLE_DAMPING:
        return world->damping[row];
    case REDDO2D_VARIABLE_PHY_MASS:
        return variable_mass(world, row);
    case REDDO2D_VARIABLE_PHY_ROTATION:
        return variable_fixed(variable_pixels(world->phy_rotation[row]) * VARIABLE_DEGREES);
    case REDDO2D_VARIABLE_PHY_ANGULAR_VELOCITY:
        return variable_fixed(variable_pixels(world->phy_angular_velocity[row]) * VARIABLE_DEGREES *
                              variable_steps(world));
    default:
        // the place of a sprite is far below 32768, and REDDO2D_NONE reads as -1
        return REDDO2D_FIXED((embed_i32)world->mask[row]);
    }
}

// The pull of the gravity of the row across and down, from its gravity and its direction
static void variable_pulled(Reddo2dWorld *world, unsigned int row)
{
    embed_i32 pull[2] = {0, 0};
    // the gravity and its direction lie far inside the range of a float
    EMBED_CALL(physics_motion.pulled, PhysicsCfg, .gravity = (float)variable_pixels(world->gravity[row]),
               .direction = (float)variable_pixels(world->gravity_direction[row]), .pull_out = pull);
    world->gravity_x[row] = pull[0];
    world->gravity_y[row] = pull[1];
}

// the image `value` of the row inside the frames of its sprite, from 0 up to the count of the frames
static embed_i32 variable_image(const Reddo2dWorld *world, unsigned int row, embed_i32 value)
{
    const unsigned int sprite = world->sprite[row];
    // a sprite has far fewer than 32768 frames
    const embed_i32 frames = (sprite != REDDO2D_NONE) ? REDDO2D_FIXED((embed_i32)world->sprites[sprite].frames) : 0;
    const embed_i32 inside = (frames > 0) ? (value % frames) : 0;
    return (inside < 0) ? (inside + frames) : inside;
}

void world_variable_put(Reddo2dWorld *world, unsigned int row, unsigned int variable, embed_i32 value)
{
    if (variable >= REDDO2D_VARIABLE_OWN)
    {
        world->variable[variable - REDDO2D_VARIABLE_OWN][row] = value;
        return;
    }
    if (variable >= REDDO2D_VARIABLE_ALARM)
    {
        // an alarm counts whole steps, and a part of a step rounds to the nearest. The read gives no time below 0
        world->alarm[variable - REDDO2D_VARIABLE_ALARM][row] = (embed_i32)((value + 32768) >> 16);
        return;
    }
    if (REDDO2D_VARIABLE_OF_PARENT(variable))
    {
        world_tree_local_put(world, row, variable - REDDO2D_VARIABLE_LOCAL_X, value);
        return;
    }
    switch (variable)
    {
    case REDDO2D_VARIABLE_X:
        world->x[row] = value;
        break;
    case REDDO2D_VARIABLE_Y:
        world->y[row] = value;
        break;
    case REDDO2D_VARIABLE_HSPEED:
        world->hspeed[row] = value;
        break;
    case REDDO2D_VARIABLE_VSPEED:
        world->vspeed[row] = value;
        break;
    case REDDO2D_VARIABLE_SPEED:
        variable_moved(world, row, variable_pixels(value), variable_direction(world, row));
        break;
    case REDDO2D_VARIABLE_DIRECTION:
        variable_moved(world, row, variable_speed(world, row), variable_pixels(value));
        break;
    case REDDO2D_VARIABLE_GRAVITY:
        world->gravity[row] = value;
        variable_pulled(world, row);
        break;
    case REDDO2D_VARIABLE_GRAVITY_DIRECTION:
        world->gravity_direction[row] = value;
        variable_pulled(world, row);
        break;
    case REDDO2D_VARIABLE_FRICTION:
        world->friction[row] = value;
        break;
    case REDDO2D_VARIABLE_IMAGE_INDEX:
        world->image_index[row] = variable_image(world, row, value);
        break;
    case REDDO2D_VARIABLE_IMAGE_SPEED:
        world->image_speed[row] = value;
        break;
    case REDDO2D_VARIABLE_IMAGE_XSCALE:
        world->image_xscale[row] = value;
        world_unweighed(world, row);
        break;
    case REDDO2D_VARIABLE_IMAGE_YSCALE:
        world->image_yscale[row] = value;
        world_unweighed(world, row);
        break;
    case REDDO2D_VARIABLE_IMAGE_ANGLE:
        world_angle_put(world, row, value);
        break;
    case REDDO2D_VARIABLE_IMAGE_ALPHA:
        world->image_alpha[row] = (value < 0) ? 0 : ((value > REDDO2D_FIXED(1)) ? REDDO2D_FIXED(1) : value);
        break;
    case REDDO2D_VARIABLE_DEPTH:
        world->depth[row] = value;
        break;
    case REDDO2D_VARIABLE_VISIBLE:
        world->flags[row] = (world->flags[row] & ~REDDO2D_VISIBLE) | ((value != 0) ? REDDO2D_VISIBLE : 0u);
        break;
    case REDDO2D_VARIABLE_ACTIVE:
        world_active_put(world, row, value != 0);
        break;
    case REDDO2D_VARIABLE_SPRITE_INDEX:
        // the write of a sprite gives the place of the sprite in the table of sprites
        world->sprite[row] = (unsigned int)value;
        break;
    case REDDO2D_VARIABLE_STRENGTH:
        world->strength[row] = (value < 0) ? 0 : ((value > REDDO2D_FIXED(1)) ? REDDO2D_FIXED(1) : value);
        break;
    case REDDO2D_VARIABLE_DAMPING:
        world->damping[row] = (value < 0) ? 0 : ((value > REDDO2D_FIXED(1)) ? REDDO2D_FIXED(1) : value);
        break;
    case REDDO2D_VARIABLE_PHY_MASS:
        // the mass comes from the density and the bones, as GameMaker reads phy_mass alone
        break;
    case REDDO2D_VARIABLE_PHY_ROTATION:
        world->phy_rotation[row] = variable_fixed(variable_pixels(value) / VARIABLE_DEGREES);
        break;
    case REDDO2D_VARIABLE_PHY_ANGULAR_VELOCITY:
        world->phy_angular_velocity[row] =
            variable_fixed(variable_pixels(value) / (VARIABLE_DEGREES * variable_steps(world)));
        break;
    default:
        // the write of a mask gives the place of its sprite in the table of sprites
        world->mask[row] = (unsigned int)value;
        world_unweighed(world, row);
        break;
    }
}
