// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_contact.h: the contact of two placed hulls, and their least gap. A contact is the unit from the first hull to
// the second, with 1 or 2 points between the two surfaces. The edges of the hulls give the unit. Where two ends are the
// nearest places, the line between them gives it. No call takes memory (physics_contact.c)
#ifndef PHYSICS_CONTACT_H
#define PHYSICS_CONTACT_H
#include "physics_hull.h"

typedef struct PhysicsContactCfg PhysicsContactCfg;

#define PHYSICS_CONTACT_POINTS 2u
// The gap in 16.16 inside which a contact has points before the hulls touch, 2 pixels. A body at speed then slows at
// the surface and not inside it
#define PHYSICS_CONTACT_MARGIN (2 * PHYSICS_ONE)

// A point of a contact: its place from the origin of the hulls in 16.16, halfway between the two surfaces. Then comes
// the gap of the surfaces, below 0 where they overlap. `feature` names the edges and the ends that gave the point. The
// same feature in the next step is the same point
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 separation;
    embed_u32 feature;
} PhysicsContactPoint;

// the unit from the first hull to the second in 2.30, and the points. The unit counts where there is a point
typedef struct
{
    embed_i64 normal_x;
    embed_i64 normal_y;
    unsigned int count;
    PhysicsContactPoint point[PHYSICS_CONTACT_POINTS];
} PhysicsManifold;

// The contact of the placed hulls `one` and `other`, with one origin, into `manifold_out`. The answer is the count of
// its points, 0 where the gap passes `margin`. Two circles at one place have the unit up on the screen. Each two places
// of the hulls must be less than 32768 pixels apart on each axis
unsigned int physics_contact_touched(const PhysicsContactCfg *args);
// The least gap of the two placed hulls in 16.16, 0 where they overlap, and the unit from `one` to `other` into
// `unit_out`. The unit is 0 where the hulls touch or overlap with no regard to their radii. The bound of the places is
// that of physics_contact_touched
embed_i32 physics_contact_apart(const PhysicsContactCfg *args);

struct PhysicsContactCfg
{
    const PhysicsHull *one;
    const PhysicsHull *other;
    embed_i32 margin;
    PhysicsManifold *manifold_out;
    embed_i64 *unit_out;
};

typedef struct
{
    unsigned int (*touched)(const PhysicsContactCfg *args);
    embed_i32 (*apart)(const PhysicsContactCfg *args);
} PhysicsContactNs;
EMBED_TABLE_LAYOUT(PhysicsContactNs, touched, apart);
EMBED_TABLE_STORAGE PhysicsContactNs physics_contact EMBED_UNUSED = {
    .touched = physics_contact_touched,
    .apart = physics_contact_apart,
};

#endif
