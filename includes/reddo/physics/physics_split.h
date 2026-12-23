// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_split.h: an outline with its holes as convex hulls, for a collider that is not convex. The call takes no
// cell, and its tables are on the stack, near 18 KB (physics_split.c)
#ifndef PHYSICS_SPLIT_H
#define PHYSICS_SPLIT_H
#include "physics_hull.h"

typedef struct PhysicsSplitCfg PhysicsSplitCfg;

// the points of one outline at most, with the points of its holes, and the holes at most
#define PHYSICS_SPLIT_POINTS 256u
#define PHYSICS_SPLIT_HOLES 32u

// The answers of the split. The first gives each hull. Then come a path below 3 points, edges that cross, and more
// points, holes or hulls than the room
#define PHYSICS_SPLIT_DONE 0u
#define PHYSICS_SPLIT_FEW 1u
#define PHYSICS_SPLIT_CROSSED 2u
#define PHYSICS_SPLIT_FULL 3u

// The outline of `count` points at `x`, `y` in 16.16 as convex hulls with the radius `radius` into `hulls_out`, which
// holds `room`, and their count into `hulls_count_out`. `path_end` holds the end of each of the `paths` paths: the
// first is the outline, and each other one is a hole. Each path can go either way round. With `delaunay`, each diagonal
// gives the greater least angle of the two that it can have.
//
// The call reads each place in 1/16 of a pixel. There, a point on the straight line between its neighbors goes, and so
// does a point at the place of the point before it. PHYSICS_SPLIT_FEW is the answer where a path then has fewer than 3
// points, and where a path ends past the points. Two paths, or two parts of one, can touch at a point. Edges that cross
// or lie on each other give PHYSICS_SPLIT_CROSSED, and so does a hole outside the outline or inside another hole. Each
// answer but PHYSICS_SPLIT_DONE gives a count of 0.
//
// Each hull is convex in 16.16, and its points are 1/16 of a pixel or more apart on an axis. Thus a side of a hull can
// lie near 1/16 of a pixel off the outline
unsigned int physics_split_hulls(const PhysicsSplitCfg *args);

struct PhysicsSplitCfg
{
    const embed_i32 *x;
    const embed_i32 *y;
    unsigned int count;
    const unsigned int *path_end;
    unsigned int paths;
    embed_i32 radius;
    unsigned int delaunay;
    PhysicsHull *hulls_out;
    unsigned int room;
    unsigned int *hulls_count_out;
};

typedef struct
{
    unsigned int (*hulls)(const PhysicsSplitCfg *args);
} PhysicsSplitNs;
EMBED_TABLE_LAYOUT(PhysicsSplitNs, hulls);
EMBED_TABLE_STORAGE PhysicsSplitNs physics_split EMBED_UNUSED = {
    .hulls = physics_split_hulls,
};

#endif
