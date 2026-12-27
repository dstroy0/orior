// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid.h: the bodies of a world, as columns with a row for each instance. A body has pieces, and each piece is
// a hull with a surface. The step finds the contacts of the pieces. In PHYSICS_SUBSTEPS substeps it adds the forces,
// solves the contacts, and moves and turns each body. The record belongs to the caller, near 4 MB at its static bounds,
// and no call takes memory (physics_rigid.c, physics_rigid_pairs.c, physics_rigid_contact.c, physics_rigid_sweep.c,
// physics_rigid_island.c)
#ifndef PHYSICS_RIGID_H
#define PHYSICS_RIGID_H
#include "physics_contact.h"
#include "physics_hull.h"

typedef struct PhysicsRigidCfg PhysicsRigidCfg;
// an effector of a collider (physics_effector.h)
typedef struct PhysicsEffector PhysicsEffector;

#define PHYSICS_RIGID_BODIES 4096u
// The row past the bodies: the fixed ground of a room, at 0, 0, with no turn and no mass. Its serial is one that no
// body has, and it comes after each other one
#define PHYSICS_RIGID_GROUND PHYSICS_RIGID_BODIES
#define PHYSICS_RIGID_GROUND_SERIAL 0xffffffffu
#define PHYSICS_RIGID_ROWS (PHYSICS_RIGID_BODIES + 1u)
#define PHYSICS_RIGID_PIECES 8192u
#define PHYSICS_RIGID_CONTACTS 8192u
#define PHYSICS_LAYERS 32u

#define PHYSICS_RIGID_STATIC 0u
#define PHYSICS_RIGID_KINEMATIC 1u
#define PHYSICS_RIGID_DYNAMIC 2u

// The bits of a body. A row with no PHYSICS_RIGID_USED is no body. SIMULATED takes part in the step. SLEEPS may sleep,
// and ASLEEP does. CONTINUOUS stops a fast dynamic body at the first piece on its way, where a force of that piece
// could move it. The last three freeze an axis or the turn
#define PHYSICS_RIGID_USED 1u
#define PHYSICS_RIGID_SIMULATED 2u
#define PHYSICS_RIGID_SLEEPS 4u
#define PHYSICS_RIGID_ASLEEP 8u
#define PHYSICS_RIGID_CONTINUOUS 16u
#define PHYSICS_RIGID_FULL_CONTACTS 32u
#define PHYSICS_RIGID_FREEZE_X 64u
#define PHYSICS_RIGID_FREEZE_Y 128u
#define PHYSICS_RIGID_FREEZE_TURN 256u

// the bits of `given`: the values that physics_rigid_massed takes from its call and not from the pieces
#define PHYSICS_RIGID_GIVEN_MASS 1u
#define PHYSICS_RIGID_GIVEN_INERTIA 2u
#define PHYSICS_RIGID_GIVEN_CENTER 4u

#define PHYSICS_MIX_AVERAGE 0u
#define PHYSICS_MIX_MEAN 1u
#define PHYSICS_MIX_MULTIPLY 2u
#define PHYSICS_MIX_MINIMUM 3u
#define PHYSICS_MIX_MAXIMUM 4u

#define PHYSICS_NO_EFFECTOR 0xffffffffu

// The bits of the state of a contact. TOUCHES is a point with a gap of 0 or less, or with an impulse in the step.
// TRIGGER is a contact with a trigger, which has no point and no force. HIT is the first step that touches, at a speed
// past `hit_speed`. PASSES is a contact that an effector lets through. ONE_FREE and OTHER_FREE are a side that takes no
// force, by the layers of the two surfaces
#define PHYSICS_CONTACT_TOUCHES 1u
#define PHYSICS_CONTACT_TRIGGER 2u
#define PHYSICS_CONTACT_PASSES 4u
#define PHYSICS_CONTACT_HIT 8u
#define PHYSICS_CONTACT_ONE_FREE 16u
#define PHYSICS_CONTACT_OTHER_FREE 32u

// The surface and the filter of a collider. First its material: the numbers in 16.16, the mixes and their priorities.
// The tangent speed is in 16.16 pixels for each step. Then its layer and the bits of its layer overrides, with their
// priority and its group. Then whether it is a trigger or an edge, and its effector, PHYSICS_NO_EFFECTOR for none.
//
// Last is its density, as physics_hull_massed takes it. An edge has no mass at any density
typedef struct
{
    embed_i32 friction;
    embed_i32 bounciness;
    unsigned int friction_mix;
    unsigned int bounciness_mix;
    embed_i32 friction_priority;
    embed_i32 bounciness_priority;
    embed_i32 rolling_resistance;
    embed_i32 tangent_speed;
    unsigned int layer;
    embed_u32 include_layers;
    embed_u32 exclude_layers;
    embed_u32 send_layers;
    embed_u32 receive_layers;
    embed_u32 capture_layers;
    embed_u32 callback_layers;
    embed_i32 priority;
    embed_i32 group;
    unsigned int trigger;
    unsigned int edge;
    unsigned int effector;
    embed_i32 density;
} PhysicsSurface;

// A piece of a collider: its hull from the place of the instance, and the place of its surface. `ghost` holds the
// points before the start and after the end of a segment of an edge, and `ghosts` a bit for each that is there
typedef struct
{
    PhysicsHull hull;
    unsigned int surface;
    unsigned int ghosts;
    embed_i32 ghost[2][2];
} PhysicsPiece;

// The rules of a world of bodies. The gravity is in 16.16 pixels for each square step. The speeds are in 16.16 pixels
// for each step. `matrix` holds, for each layer, a bit for each layer that it hits. With a `continuous` of 0, no body
// has continuous collision.
//
// A body rests where no force acts on it and each of its two speeds is at most `sleep_speed`. `sleep_steps` is the
// count of the steps at rest before a sleep, 0 for no sleep
typedef struct
{
    embed_i32 gravity_x;
    embed_i32 gravity_y;
    embed_i32 bounce_speed;
    embed_i32 contact_speed;
    embed_i32 sleep_speed;
    embed_i32 hit_speed;
    unsigned int sleep_steps;
    unsigned int continuous;
    embed_u32 matrix[PHYSICS_LAYERS];
} PhysicsRules;

// What a step keeps of a contact: the serials of its bodies, the lower first, and the places of their pieces in their
// bodies. Then its state, its features, and the impulses of its points in 39.24
typedef struct
{
    embed_u32 serial_one;
    embed_u32 serial_other;
    embed_u32 pieces;
    unsigned int state;
    unsigned int count;
    embed_u32 feature[PHYSICS_CONTACT_POINTS];
    embed_i64 normal[PHYSICS_CONTACT_POINTS];
    embed_i64 tangent[PHYSICS_CONTACT_POINTS];
} PhysicsRigidKept;

// A point of a contact in the solver. Its place in each body comes first, from the center of the mass before a turn, in
// 16.16. Then come the arms of the two bodies across the normal and across the tangent, as parts of the reach in 2.30.
// The masses that the point shows along the two are in 33.30. Then come the impulses along the two, and the most one
// along the normal in the step, in 39.24. Last come the speed along the normal before the step, the gap that the turned
// places leave out, and the feature
typedef struct
{
    embed_i32 one_x;
    embed_i32 one_y;
    embed_i32 other_x;
    embed_i32 other_y;
    embed_i64 arm_one;
    embed_i64 arm_other;
    embed_i64 slide_one;
    embed_i64 slide_other;
    embed_i64 mass_normal;
    embed_i64 mass_tangent;
    embed_i64 normal;
    embed_i64 tangent;
    embed_i64 most;
    embed_i64 speed_before;
    embed_i32 separation;
    embed_u32 feature;
} PhysicsRigidPoint;

// A contact of two pieces: its key as PhysicsRigidKept has it, and its state. Then come the rows of its bodies and the
// places of its pieces in their tables. The unit from the first body to the second is in 2.30. Then come the numbers of
// its two materials, with `rolling` as a length in 16.16 pixels. Last are the impulse against its roll, and its points
typedef struct
{
    embed_u32 serial_one;
    embed_u32 serial_other;
    embed_u32 pieces;
    unsigned int state;
    unsigned int one;
    unsigned int other;
    unsigned int piece_one;
    unsigned int piece_other;
    embed_i64 normal_x;
    embed_i64 normal_y;
    embed_i32 friction;
    embed_i32 bounciness;
    embed_i32 rolling;
    embed_i32 tangent_speed;
    embed_i64 roll;
    unsigned int count;
    PhysicsRigidPoint point[PHYSICS_CONTACT_POINTS];
} PhysicsRigidContact;

// The bodies of a world, a row for each instance and one for the ground. `x`, `y` is the center of the mass in 16.16,
// and `center_x`, `center_y` its place from the place of the instance before a turn. `angle` is in 2.30 radians, and
// above 0 is clockwise on the screen. Its `sine` and its `cosine` are in 2.30. The speeds are in 16.16 pixels for each
// step, and `turn` is the spin times 2^reach.
//
// The inverses are in 31.32, one for each axis. `linear_kept` and `angular_kept` are the parts of the speeds that one
// substep keeps. `force` and `torque` are in 39.24, and a step sets them to 0 at its end.
//
// `rest` counts the steps at rest of a row. `island` is the lowest row of the bodies that touch each other, and the row
// itself for a body alone.
//
// `piece_first` and `piece_count` are the pieces of a row in `pieces`. `fixed` holds the `fixed_count` pieces of the
// ground. Then come the contacts of the step in the order of their keys, and those that the step before kept. Last are
// the effectors that the surfaces name, EMBED_NULL for none, and the count of the steps. The count picks each variation
// of an effector.
//
// The caller fills each column of a new row, and its first `island` is the row itself. A caller that writes `angle`
// writes the sine and the cosine too. A place wraps past 32768 pixels from 0. A speed and a `turn` stop at 16383 pixels
// for each step
typedef struct
{
    unsigned int count;
    unsigned int refused;
    PhysicsRules rules;
    const PhysicsPiece *pieces;
    const PhysicsSurface *surfaces;
    const PhysicsPiece *fixed;
    unsigned int fixed_count;
    unsigned int type[PHYSICS_RIGID_ROWS];
    embed_u32 flags[PHYSICS_RIGID_ROWS];
    embed_u32 serial[PHYSICS_RIGID_ROWS];
    unsigned int piece_first[PHYSICS_RIGID_ROWS];
    unsigned int piece_count[PHYSICS_RIGID_ROWS];
    embed_i32 x[PHYSICS_RIGID_ROWS];
    embed_i32 y[PHYSICS_RIGID_ROWS];
    embed_i32 center_x[PHYSICS_RIGID_ROWS];
    embed_i32 center_y[PHYSICS_RIGID_ROWS];
    embed_i64 angle[PHYSICS_RIGID_ROWS];
    embed_i64 sine[PHYSICS_RIGID_ROWS];
    embed_i64 cosine[PHYSICS_RIGID_ROWS];
    embed_i64 hspeed[PHYSICS_RIGID_ROWS];
    embed_i64 vspeed[PHYSICS_RIGID_ROWS];
    embed_i64 turn[PHYSICS_RIGID_ROWS];
    unsigned int reach[PHYSICS_RIGID_ROWS];
    embed_i64 inverse_x[PHYSICS_RIGID_ROWS];
    embed_i64 inverse_y[PHYSICS_RIGID_ROWS];
    embed_i64 inverse_turn[PHYSICS_RIGID_ROWS];
    embed_i64 mass[PHYSICS_RIGID_ROWS];
    embed_i32 gravity_scale[PHYSICS_RIGID_ROWS];
    embed_i64 linear_kept[PHYSICS_RIGID_ROWS];
    embed_i64 angular_kept[PHYSICS_RIGID_ROWS];
    embed_i64 force_x[PHYSICS_RIGID_ROWS];
    embed_i64 force_y[PHYSICS_RIGID_ROWS];
    embed_i64 torque[PHYSICS_RIGID_ROWS];
    unsigned int rest[PHYSICS_RIGID_ROWS];
    unsigned int island[PHYSICS_RIGID_ROWS];
    unsigned int contacts;
    PhysicsRigidContact contact[PHYSICS_RIGID_CONTACTS];
    unsigned int kept;
    PhysicsRigidKept kept_contact[PHYSICS_RIGID_CONTACTS];
    PhysicsBox boxes[PHYSICS_RIGID_PIECES];
    PhysicsBox boxes_spare[PHYSICS_RIGID_PIECES];
    PhysicsPair pairs[PHYSICS_RIGID_CONTACTS];
    const PhysicsEffector *effectors;
    unsigned long long step;
} PhysicsRigid;

// `rigid` with no body and the rules `rules`, and its ground put at 0, 0. The caller then sets `pieces`, `surfaces`,
// `fixed`, `fixed_count` and `effectors`
void physics_rigid_begun(const PhysicsRigidCfg *args);
// The mass of the row `row` from its pieces, or `mass`, `inertia` and the center of the call where `given` has their
// bit. Then its inverses, its center and its reach. A mass of the call scales the inertia of the pieces. The spin
// stays, and thus `turn` goes to the new reach. The place does not change, and a caller whose center moves puts the row
// again.
//
// The answer is 1. It is 0 for a dynamic row with no mass, or with a hull past the span of physics_hull_massed. It is 0
// too for an inertia of 2^37 kilograms times square pixels or more. The row then stays as it is.
//
// A hull past that span in another row has no mass. A mass of the call is from 1/65536 kilogram up. Each place of a
// piece is less than 16384 pixels from the center on each axis
unsigned int physics_rigid_massed(const PhysicsRigidCfg *args);
// The part of a speed that one substep keeps, in 2.30, at the damping `damping` in 16.16 for each second and `speed`
// steps a second. The damping is 0 or more, and `speed` is from 1 to 16384
embed_i64 physics_rigid_kept_part(const PhysicsRigidCfg *args);
// One step of the bodies
void physics_rigid_stepped(const PhysicsRigidCfg *args);
// The impulse `x`, `y` in 39.24 on the row `row` at the place `at_x`, `at_y` of the room in 16.16. The row wakes
void physics_rigid_pushed(const PhysicsRigidCfg *args);
// The row `row` and each row of its island awake. For a static row, each island that touches it wakes. A caller that
// gives a row a new place, a new speed or a new type wakes it
void physics_rigid_woken(const PhysicsRigidCfg *args);
// The rows without those whose bit 1 in `alive` is 0, in the same order, as world_compacted has it. The contacts and
// the kept contacts of a row that goes go too, and the others name the new rows
void physics_rigid_compacted(const PhysicsRigidCfg *args);

struct PhysicsRigidCfg
{
    PhysicsRigid *rigid;
    const PhysicsRules *rules;
    const embed_u32 *alive;
    unsigned int row;
    embed_i64 x;
    embed_i64 y;
    embed_i32 at_x;
    embed_i32 at_y;
    unsigned int given;
    embed_i64 mass;
    embed_i64 inertia;
    embed_i32 center_x;
    embed_i32 center_y;
    embed_i32 damping;
    unsigned int speed;
};

typedef struct
{
    void (*begun)(const PhysicsRigidCfg *args);
    unsigned int (*massed)(const PhysicsRigidCfg *args);
    embed_i64 (*kept_part)(const PhysicsRigidCfg *args);
    void (*stepped)(const PhysicsRigidCfg *args);
    void (*pushed)(const PhysicsRigidCfg *args);
    void (*woken)(const PhysicsRigidCfg *args);
    void (*compacted)(const PhysicsRigidCfg *args);
} PhysicsRigidNs;
EMBED_TABLE_LAYOUT(PhysicsRigidNs, begun, massed, kept_part, stepped, pushed, woken, compacted);
EMBED_TABLE_STORAGE PhysicsRigidNs physics_rigid EMBED_UNUSED = {
    .begun = physics_rigid_begun,
    .massed = physics_rigid_massed,
    .kept_part = physics_rigid_kept_part,
    .stepped = physics_rigid_stepped,
    .pushed = physics_rigid_pushed,
    .woken = physics_rigid_woken,
    .compacted = physics_rigid_compacted,
};

#endif
