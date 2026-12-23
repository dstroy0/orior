// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_hull.h: a convex shape of a body, one record for each shape. A circle is 1 point, a capsule or a segment is
// 2, and a polygon is 3 to 8, each with a radius. The calls turn and move a hull, give its box, scale it, and give its
// mass. Each record belongs to the caller, and no call takes memory (physics_hull.c)
#ifndef PHYSICS_HULL_H
#define PHYSICS_HULL_H
#include "physics.h"

typedef struct PhysicsHullCfg PhysicsHullCfg;

#define PHYSICS_HULL_POINTS 8u
_Static_assert(PHYSICS_HULL_POINTS == PHYSICS_LANES, "the points of a hull must fill one vector of lanes");

// A convex shape: `count` points in 16.16, clockwise on the screen, with `radius` round them. No two points are the
// same. One point is a circle. Two points are a capsule, or a segment where the radius is 0. A hull with a mass spans
// 1024 pixels at most each way, and its radius counts
typedef struct
{
    embed_i32 x[PHYSICS_HULL_POINTS];
    embed_i32 y[PHYSICS_HULL_POINTS];
    unsigned int count;
    embed_i32 radius;
} PhysicsHull;

// a place in 16.16, and a turn as its sine and its cosine in 2.30. A positive turn goes from x toward y
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i64 sine;
    embed_i64 cosine;
} PhysicsPose;

// The mass of a hull: kilograms in 31.32, its center in 16.16, and its inertia about that center in 39.24, kilograms
// times square pixels
typedef struct
{
    embed_i64 mass;
    embed_i32 x;
    embed_i32 y;
    embed_i64 inertia;
} PhysicsHullMass;

// `hull` turned and moved by `pose`, from the origin `origin_x`, `origin_y`, into `hull_out`. Each place of the hull
// must fit 32 bits after the move
void physics_hull_placed(const PhysicsHullCfg *args);
// the box of `hull` with its radius into `box_out`, with the body `body`. Each side of the box must fit 32 bits
void physics_hull_boxed(const PhysicsHullCfg *args);
// `hull` scaled by `xscale` and `yscale` in 16.16 into `hull_out`. One scale below 0 turns the order of the points
// round, so that they stay clockwise. The radius takes the greater magnitude of the two scales. Each place must fit 32
// bits after the scale
void physics_hull_scaled(const PhysicsHullCfg *args);
// The mass of `hull` at `density`, kilograms for each 100 by 100 pixels in 16.16, into `mass_out`. The density is from
// 0 to 4096. The radius of a polygon has no mass, and a segment has a mass of 0. The answer is 1, or 0 where the hull
// spans past 1024 pixels, and `mass_out` is then 0
unsigned int physics_hull_massed(const PhysicsHullCfg *args);

struct PhysicsHullCfg
{
    const PhysicsHull *hull;
    const PhysicsPose *pose;
    embed_i32 origin_x;
    embed_i32 origin_y;
    embed_i32 xscale;
    embed_i32 yscale;
    embed_i32 density;
    unsigned int body;
    PhysicsHull *hull_out;
    PhysicsBox *box_out;
    PhysicsHullMass *mass_out;
};

typedef struct
{
    void (*placed)(const PhysicsHullCfg *args);
    void (*boxed)(const PhysicsHullCfg *args);
    void (*scaled)(const PhysicsHullCfg *args);
    unsigned int (*massed)(const PhysicsHullCfg *args);
} PhysicsHullNs;
EMBED_TABLE_LAYOUT(PhysicsHullNs, placed, boxed, scaled, massed);
EMBED_TABLE_STORAGE PhysicsHullNs physics_hull EMBED_UNUSED = {
    .placed = physics_hull_placed,
    .boxed = physics_hull_boxed,
    .scaled = physics_hull_scaled,
    .massed = physics_hull_massed,
};

#endif
