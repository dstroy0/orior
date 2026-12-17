// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics.h: the physics of the pose of a skeleton and of the world of a game, on one fixed step. The clock turns the
// time since the last call into whole steps, and it keeps the rest for the next call. The spring is the spring of the
// physics constraint of Spine. One step pulls its offset back to 0 by its strength, and slows it by its damping.
//
// The world of a game moves in 16.16, the place of a pixel times 65536, so that each run of the same inputs gives the
// same places. The motion is that of GameMaker for each tick: friction, then gravity, then the move. The sweep finds
// each pair of boxes that overlap. The tiles stop a box at the edge of a solid tile.
//
// Each call works on the records that the caller gives, and takes no memory (physics_clock.c, physics_spring.c,
// physics_motion.c, physics_sweep.c, physics_tiles.c)
#ifndef PHYSICS_H
#define PHYSICS_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct PhysicsCfg PhysicsCfg;

// the most steps that one call of the clock gives, where the caller gives no cap of its own
#define PHYSICS_STEPS 1024u

// one pixel in 16.16
#define PHYSICS_ONE 65536

// The answers of the sweep. The first gives each pair. The second has more pairs than the room, and gives the count
#define PHYSICS_SWEPT 0u
#define PHYSICS_FULL 1u

// the sides of a box that a move against the tiles stops at, one bit for each
#define PHYSICS_HIT_LEFT 1u
#define PHYSICS_HIT_RIGHT 2u
#define PHYSICS_HIT_TOP 4u
#define PHYSICS_HIT_BOTTOM 8u

// The bodies of a world, a table for each value with `count` rows. Each holds its place, its speed, its gravity and
// its friction, each in 16.16 for each tick
typedef struct
{
    embed_i32 *x;
    embed_i32 *y;
    embed_i32 *hspeed;
    embed_i32 *vspeed;
    embed_i32 *gravity_x;
    embed_i32 *gravity_y;
    embed_i32 *friction;
    unsigned int count;
} PhysicsBodies;

// A box of a body in 16.16, from its left and top edges up to its right and bottom edges, which it does not hold. Then
// comes the body that it belongs to
typedef struct
{
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
    unsigned int body;
} PhysicsBox;

// two bodies whose boxes overlap, the lower first
typedef struct
{
    unsigned int one;
    unsigned int other;
} PhysicsPair;

// A grid of tiles, `columns` across and `rows` down. `solid` holds a byte for each tile row by row, and `solid_down`
// holds the same bytes column by column. The reader of the map fills both as it reads each tile. A byte of 0 is open,
// and any other byte is solid. `size` is the side of a tile in 16.16, above 0. The grid starts at the place 0, 0, and
// a place outside it is open
typedef struct
{
    const unsigned char *solid;
    const unsigned char *solid_down;
    unsigned int columns;
    unsigned int rows;
    embed_i32 size;
} PhysicsTiles;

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

// One tick of the motion of each of `bodies`, as GameMaker moves an instance. Friction takes its amount off the speed,
// and stops a body slower than that. Then the speed takes the gravity, and the place takes the speed. The vector form
// moves eight bodies at a time where the target has vectors.
//
// A place wraps past 32768 pixels from 0. A speed must stay below 16384 pixels for each tick, or the friction wraps
void physics_motion_moved(const PhysicsCfg *args);
// the same tick, one body at a time: the reference that the check holds the vector form to
void physics_motion_moved_scalar(const PhysicsCfg *args);
// The gravity of `gravity` pixels for each tick toward `direction` in degrees, put in 16.16 in `pull_out` as x and y.
// The direction is that of GameMaker: 0 is to the right, 90 is up, and 270 is down. A game finds it once, where the
// gravity changes
void physics_motion_pulled(const PhysicsCfg *args);

// Each pair of the `count` boxes at `boxes` that overlap, into `pairs_out`, which has room for `room` pairs. The boxes
// first go in the order of their left edges, which `scratch`, with room for `count` boxes, helps sort. Then one sweep
// across them tests each box against the boxes that start before its right edge. The count of the pairs goes into
// `pairs_count_out`. The answer is PHYSICS_SWEPT, or PHYSICS_FULL where the count passes the room. A full sweep writes
// the pairs up to the room
unsigned int physics_sweep_pairs(const PhysicsCfg *args);

// The box `box` moved by `dx` across, then by `dy` down, against `tiles`. Each move stops at the edge of the first
// solid tile on its way. The answer holds a PHYSICS_HIT_* bit for each side that stops
unsigned int physics_tiles_moved(const PhysicsCfg *args);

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
    PhysicsBodies *bodies;
    float gravity;
    float direction;
    embed_i32 *pull_out;
    PhysicsBox *boxes;
    PhysicsBox *scratch;
    unsigned int count;
    PhysicsPair *pairs_out;
    unsigned int room;
    unsigned int *pairs_count_out;
    const PhysicsTiles *tiles;
    PhysicsBox *box;
    embed_i32 dx;
    embed_i32 dy;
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

typedef struct
{
    void (*moved)(const PhysicsCfg *args);
    void (*moved_scalar)(const PhysicsCfg *args);
    void (*pulled)(const PhysicsCfg *args);
} PhysicsMotionNs;
EMBED_TABLE_LAYOUT(PhysicsMotionNs, moved, moved_scalar, pulled);
EMBED_TABLE_STORAGE PhysicsMotionNs physics_motion EMBED_UNUSED = {
    .moved = physics_motion_moved,
    .moved_scalar = physics_motion_moved_scalar,
    .pulled = physics_motion_pulled,
};

typedef struct
{
    unsigned int (*pairs)(const PhysicsCfg *args);
} PhysicsSweepNs;
EMBED_TABLE_LAYOUT(PhysicsSweepNs, pairs);
EMBED_TABLE_STORAGE PhysicsSweepNs physics_sweep EMBED_UNUSED = {
    .pairs = physics_sweep_pairs,
};

typedef struct
{
    unsigned int (*moved)(const PhysicsCfg *args);
} PhysicsTilesNs;
EMBED_TABLE_LAYOUT(PhysicsTilesNs, moved);
EMBED_TABLE_STORAGE PhysicsTilesNs physics_tiles EMBED_UNUSED = {
    .moved = physics_tiles_moved,
};

#endif
