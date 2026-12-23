// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_cast.h: the first impact of a ray or of a moved hull with a placed hull, and whether two placed hulls
// overlap. A cast goes by steps that cannot pass the surface, and the least gap of the two hulls gives each step. No
// call takes memory (physics_cast.c)
#ifndef PHYSICS_CAST_H
#define PHYSICS_CAST_H
#include "physics_hull.h"

typedef struct PhysicsCastCfg PhysicsCastCfg;

// The first impact of a cast: the part of the move in 2.30 from 0 to 1, and the place in 16.16. Then comes the unit out
// of the surface that the cast hit in 2.30. The place of a moved hull is where the two surfaces meet, the middle of a
// side that they share
typedef struct
{
    embed_i64 fraction;
    embed_i32 x;
    embed_i32 y;
    embed_i64 normal_x;
    embed_i64 normal_y;
} PhysicsHit;

// The ray from `from_x`, `from_y` by `delta_x`, `delta_y` against the placed hull `hull`, into `hit_out`. The answer is
// 1, or 0 for no impact. A ray that starts inside hits at 0, with a unit of 0. A cast hits at a gap of 1/64 of a pixel,
// and a cast that moves along a surface or away from it hits none. Each place of the cast on its way must be less than
// 32768 pixels from the hull on each axis
unsigned int physics_cast_ray(const PhysicsCastCfg *args);
// The placed hull `cast` moved by `delta_x`, `delta_y` against the placed hull `hull`, into `hit_out`: 1, or 0 for
// none. A hull that starts in an overlap hits at 0, with a unit of 0. The gap and the bound are those of
// physics_cast_ray
unsigned int physics_cast_hull(const PhysicsCastCfg *args);
// 1 where the placed hulls `cast` and `hull` overlap or touch, else 0
unsigned int physics_cast_overlapped(const PhysicsCastCfg *args);

struct PhysicsCastCfg
{
    const PhysicsHull *hull;
    const PhysicsHull *cast;
    embed_i32 from_x;
    embed_i32 from_y;
    embed_i32 delta_x;
    embed_i32 delta_y;
    PhysicsHit *hit_out;
};

typedef struct
{
    unsigned int (*ray)(const PhysicsCastCfg *args);
    unsigned int (*hull)(const PhysicsCastCfg *args);
    unsigned int (*overlapped)(const PhysicsCastCfg *args);
} PhysicsCastNs;
EMBED_TABLE_LAYOUT(PhysicsCastNs, ray, hull, overlapped);
EMBED_TABLE_STORAGE PhysicsCastNs physics_cast EMBED_UNUSED = {
    .ray = physics_cast_ray,
    .hull = physics_cast_hull,
    .overlapped = physics_cast_overlapped,
};

#endif
