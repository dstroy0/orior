// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// physics.h: the physics of the pose of a skeleton and of the world of a game, on one fixed step. The clock turns the
// time since the last call into whole steps, and it keeps the rest for the next call. The spring is the spring of the
// physics constraint of Spine. One step pulls its offset back to 0 by its strength, and slows it by its damping.
//
// Each call works on the records that the caller gives, and takes no memory (physics_clock.c, physics_spring.c)
#ifndef PHYSICS_H
#define PHYSICS_H
#include "embed_dispatch_layout.h"

typedef struct PhysicsCfg PhysicsCfg;

// the most steps that one call of the clock gives, where the caller gives no cap of its own
#define PHYSICS_STEPS 1024u

// A clock of fixed steps: the time of one step in seconds, the time not yet stepped, and the most steps of one call. A
// cap of 0 takes PHYSICS_STEPS
typedef struct
{
    float step;
    float remaining;
    unsigned int cap;
} PhysicsClock;

// a spring: its offset from rest, and its velocity
typedef struct
{
    float offset;
    float velocity;
} PhysicsSpring;

// The `elapsed` seconds added to `clock`. The answer is the count of whole steps in the time not yet stepped, at most
// the cap. The rest of a step stays for the next call. The whole steps past the cap do not stay, as a game drops the
// ticks that it cannot run. A step of 0 or less, or an `elapsed` below 0, gives no step
unsigned int physics_clock_steps(const PhysicsCfg *args);

// One step of `step` seconds of `spring`, as the physics constraint of Spine steps it. The velocity takes the force
// less the offset times `strength`, times `mass_step`. `mass_step` is the inverse of the mass times the step. Then the
// offset takes the velocity times the step, and the velocity takes the damping of one step
void physics_spring_stepped(const PhysicsCfg *args);

// The damping of one step of `step` seconds, from the damping `damping` of one sixtieth of a second, as Spine gives it
float physics_spring_damping(const PhysicsCfg *args);

struct PhysicsCfg
{
    PhysicsClock *clock;
    float elapsed;
    PhysicsSpring *spring;
    float force;
    float strength;
    float mass_step;
    float step;
    float damping;
};

typedef struct
{
    unsigned int (*steps)(const PhysicsCfg *args);
} PhysicsClockNs;
EMBED_TABLE_LAYOUT(PhysicsClockNs, steps);
EMBED_TABLE_STORAGE PhysicsClockNs physics_clock EMBED_UNUSED = {
    .steps = physics_clock_steps,
};

typedef struct
{
    void (*stepped)(const PhysicsCfg *args);
    float (*damping)(const PhysicsCfg *args);
} PhysicsSpringNs;
EMBED_TABLE_LAYOUT(PhysicsSpringNs, stepped, damping);
EMBED_TABLE_STORAGE PhysicsSpringNs physics_spring EMBED_UNUSED = {
    .stepped = physics_spring_stepped,
    .damping = physics_spring_damping,
};

#endif
