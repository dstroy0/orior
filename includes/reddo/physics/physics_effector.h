// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_effector.h: the effectors of the bodies, as the Effectors 2D of Unity. An area pushes at an angle, a fluid
// carries by its density, and a point pushes away or pulls. A platform lets a body through from one side, and a surface
// moves a body along itself. A collider names its effector in its surface. The table of the effectors belongs to the
// caller, and no call takes memory (physics_effector.c, physics_effector_sunk.c)
#ifndef PHYSICS_EFFECTOR_H
#define PHYSICS_EFFECTOR_H
#include "physics_rigid.h"

typedef struct PhysicsEffectorCfg PhysicsEffectorCfg;

#define PHYSICS_EFFECTOR_AREA 0u
#define PHYSICS_EFFECTOR_BUOYANCY 1u
#define PHYSICS_EFFECTOR_POINT 2u
#define PHYSICS_EFFECTOR_PLATFORM 3u
#define PHYSICS_EFFECTOR_SURFACE 4u

#define PHYSICS_FORCE_CONSTANT 0u
#define PHYSICS_FORCE_INVERSE_LINEAR 1u
#define PHYSICS_FORCE_INVERSE_SQUARED 2u

// An effector. `mask` holds the layers that it moves, and `masked` whether the mask stands in place of the matrix. The
// angles are in 16.16 radians, counterclockwise. The forces are in 39.24 for each step. The speeds are in 16.16 pixels
// for each step. The dampings are the parts that one substep keeps in 2.30, as physics_rigid_kept_part gives them.
//
// `source_rigidbody` and `target_rigidbody` take the body in place of the collider for the point of a force. A
// `force_mode` is a PHYSICS_FORCE_*. `distance_scale` and `force_scale` are in 16.16. `surface_level` is the level of a
// fluid from the place of its instance, in 16.16 pixels down. `density` is that of a collider.
//
// The cosines of a half of each arc of a platform are in 2.30, and physics_effector_arc_cosine gives them. `up_offset`
// turns its way up, in 16.16 radians counterclockwise. `contact_force`, `friction` and `bounce` are of a surface
struct PhysicsEffector
{
    unsigned int kind;
    unsigned int masked;
    embed_u32 mask;
    unsigned int global_angle;
    embed_i32 force_angle;
    embed_i64 force_magnitude;
    embed_i64 force_variation;
    unsigned int source_rigidbody;
    unsigned int target_rigidbody;
    unsigned int force_mode;
    embed_i32 distance_scale;
    embed_i64 linear_kept;
    embed_i64 angular_kept;
    embed_i32 surface_level;
    embed_i32 density;
    unsigned int one_way;
    unsigned int one_way_grouping;
    embed_i64 surface_cosine;
    embed_i64 side_cosine;
    embed_i32 up_offset;
    unsigned int side_friction;
    unsigned int side_bounce;
    embed_i32 speed;
    embed_i32 speed_variation;
    embed_i32 force_scale;
    unsigned int contact_force;
    unsigned int friction;
    unsigned int bounce;
};

// The forces of each effector on the dynamic rows that its pieces touch, by the contacts of the last step, into `force`
// and `torque` of the rows. An effector pushes each collider of a row once, and it slows each row once. The dampings go
// into `linear_kept` and `angular_kept` of the rows. The step calls it at its start, and gives the rows their own
// parts back at its end
void physics_effector_forced(const PhysicsEffectorCfg *args);
// 1 where the contact `contact` stays solid under the platform effector `effector` of the row `row`, else 0. A platform
// with no one way is solid. So is one whose surface arc holds the unit from it to the body. Outside the arc, the body
// must move down against the platform
unsigned int physics_effector_solid(const PhysicsEffectorCfg *args);
// The mass and the center of the part of the placed hull `hull` under the level `level` in 16.16, into `mass_out`. The
// density `density` is as physics_hull_massed takes it. The inertia of the part is 0. The radius of a polygon does not
// count. A hull past the span of physics_hull_massed has no mass
void physics_effector_sunk(const PhysicsEffectorCfg *args);
// the cosine in 2.30 of a half of the arc `arc`, degrees in 16.16 from 0 to 360
embed_i64 physics_effector_arc_cosine(const PhysicsEffectorCfg *args);

struct PhysicsEffectorCfg
{
    PhysicsRigid *rigid;
    const PhysicsEffector *effector;
    const PhysicsRigidContact *contact;
    unsigned int row;
    const PhysicsHull *hull;
    embed_i32 level;
    embed_i32 density;
    embed_i32 arc;
    PhysicsHullMass *mass_out;
};

typedef struct
{
    void (*forced)(const PhysicsEffectorCfg *args);
    unsigned int (*solid)(const PhysicsEffectorCfg *args);
    void (*sunk)(const PhysicsEffectorCfg *args);
    embed_i64 (*arc_cosine)(const PhysicsEffectorCfg *args);
} PhysicsEffectorNs;
EMBED_TABLE_LAYOUT(PhysicsEffectorNs, forced, solid, sunk, arc_cosine);
EMBED_TABLE_STORAGE PhysicsEffectorNs physics_effector EMBED_UNUSED = {
    .forced = physics_effector_forced,
    .solid = physics_effector_solid,
    .sunk = physics_effector_sunk,
    .arc_cosine = physics_effector_arc_cosine,
};

#endif
