// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_internal.h: the math of a body that its contacts and its joints share. A place of a body has an arm
// across a unit, as a part of the reach of the body. The arm gives the speed of that place along the unit, and the
// inverse of the mass that it shows. An impulse at the arm changes the speeds of the body. Each value is whole, so that
// each target gives the same values
#ifndef PHYSICS_RIGID_INTERNAL_H
#define PHYSICS_RIGID_INTERNAL_H
#include "physics_internal.h"
#include "physics_rigid.h"

// the substeps of a step, with a sign for the math of the speeds
#define RIGID_SUBSTEPS ((embed_i64)PHYSICS_SUBSTEPS)

// 1 where the row `row` takes part in the step, awake, and is not static
static inline unsigned int rigid_active(const PhysicsRigid *rigid, unsigned int row)
{
    const embed_u32 kinds = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED | PHYSICS_RIGID_ASLEEP;
    return (unsigned int)((rigid->type[row] != PHYSICS_RIGID_STATIC) &&
                          ((rigid->flags[row] & kinds) == (PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED)));
}

// The arm of the place `x`, `y` in 16.16 from the center of the row `row`, across the unit, as a part of the reach in
// 2.30
static inline embed_i64 rigid_arm(const PhysicsRigid *rigid, unsigned int row, embed_i64 x, embed_i64 y,
                                  embed_i64 unit_x, embed_i64 unit_y)
{
    // a place inside 2^30 times a unit of 2^30 fits 60 bits, and 2^16 takes the product to 2.30 at a reach of 1
    return ((x * unit_y) - (y * unit_x)) / (1LL << (16u + rigid->reach[row]));
}

// the speed of the row `row` along the unit at the arm `arm`, in 16.16 pixels for each step
static inline embed_i64 rigid_speed(const PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y,
                                    embed_i64 arm)
{
    return physics_scaled(rigid->hspeed[row], unit_x, 30u) + physics_scaled(rigid->vspeed[row], unit_y, 30u) +
           physics_scaled(rigid->turn[row], arm, 30u);
}

// the inverse of the mass that the row `row` shows along the unit at the arm `arm`, in 31.32
static inline embed_i64 rigid_inverse(const PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y,
                                      embed_i64 arm)
{
    return physics_scaled(physics_scaled(unit_x, unit_x, 30u), rigid->inverse_x[row], 30u) +
           physics_scaled(physics_scaled(unit_y, unit_y, 30u), rigid->inverse_y[row], 30u) +
           physics_scaled(physics_scaled(arm, arm, 30u), rigid->inverse_turn[row], 30u);
}

// the impulse `impulse` in 39.24 along the unit at the arm `arm` on the row `row`. A minus turns it round
static inline void rigid_put(PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y, embed_i64 arm,
                             embed_i64 impulse)
{
    // an impulse in 39.24 times an inverse in 31.32 over 2^40 is a speed in 16.16
    rigid->hspeed[row] += physics_scaled(physics_scaled(impulse, unit_x, 30u), rigid->inverse_x[row], 40u);
    rigid->vspeed[row] += physics_scaled(physics_scaled(impulse, unit_y, 30u), rigid->inverse_y[row], 40u);
    rigid->turn[row] += physics_scaled(physics_scaled(impulse, arm, 30u), rigid->inverse_turn[row], 40u);
}

#endif
