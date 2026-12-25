// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_spring.c: one step of a spring, as PhysicsConstraint.update of the runtimes of Spine steps each of its
// springs. The force is the wind or the gravity along the spring. The caller finds the damping of one step once for
// each update, and gives it to each step
#include "../../base/arith/arith.h"
#include "physics.h"

void physics_spring_stepped(const PhysicsCfg *args)
{
    PhysicsSpring *const spring = args->spring;
    spring->velocity += (args->force - (spring->offset * args->strength)) * args->mass_step;
    spring->offset += spring->velocity * args->step;
    spring->velocity *= args->damping;
}

float physics_spring_damping(const PhysicsCfg *args)
{
    return arith_pow_f32(args->damping, 60.0f * args->step);
}
