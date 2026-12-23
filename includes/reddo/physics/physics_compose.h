// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_compose.h: shapes joined into one, for a composite collider. Each shape is a list of edges, and an operation
// joins it to the shapes before it. The answer is the outlines of the joined shape and its holes. The caller gives the
// working cell, and no call takes memory (physics_compose.c)
#ifndef PHYSICS_COMPOSE_H
#define PHYSICS_COMPOSE_H
#include "physics.h"

typedef struct PhysicsComposeCfg PhysicsComposeCfg;

// The operations of a shape on the shapes before it. A place stays with merge where it is in one of the two, and with
// intersect where it is in both. With difference, it is in the shapes before and not in the shape. With flip, it is in
// one of the two and not in both
#define PHYSICS_COMPOSE_MERGE 0u
#define PHYSICS_COMPOSE_INTERSECT 1u
#define PHYSICS_COMPOSE_DIFFERENCE 2u
#define PHYSICS_COMPOSE_FLIP 3u

// the edges of all shapes of one composite, and the edges that a round shape takes for its circle
#define PHYSICS_COMPOSE_EDGES 256u
#define PHYSICS_COMPOSE_ROUND 32u

// an edge of a shape in 16.16, with the place of its shape among the shapes
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int shape;
} PhysicsComposeEdge;

// the bytes of the working cell for `edges_count` edges
unsigned long long physics_compose_bytes(const PhysicsComposeCfg *args);
// The `edges_count` edges at `edges`, sorted by their shape, combined by the operation of each shape in `operation`, in
// their order. The first operation joins its shape to nothing. The edges of a shape give closed paths, each in either
// order. A place is inside a shape where a line from it to the outside crosses an odd count of its edges. Thus a path
// inside another path of its shape is a hole. No two places of the edges are 32768 pixels apart or more on an axis.
//
// The paths go into `x_out` and `y_out`, `room` points at most. The end of each path goes into `path_end_out`,
// `paths_room` at most, and the counts into `count_out` and `paths_out`. An outline goes clockwise on the screen, and a
// hole goes the other way. Two parts that touch at a point are two outlines. A hole that touches its outline at a point
// is a part of that outline. A point on the straight line between its neighbors goes.
//
// Each vertex of a shape within `offset_distance` of a vertex of a shape before it takes the place of the nearest one,
// before the operations. After them, each point nearer than `vertex_distance` to the point before it goes, and so does
// a path of fewer than 3 points. `cell` holds the bytes of the call above, aligned to 8. The answer is 1, or 0 where
// the paths pass their room or the edges pass PHYSICS_COMPOSE_EDGES. The counts are then 0
unsigned int physics_compose_outlined(const PhysicsComposeCfg *args);

struct PhysicsComposeCfg
{
    const PhysicsComposeEdge *edges;
    unsigned int edges_count;
    const unsigned int *operation;
    unsigned int shapes;
    embed_i32 vertex_distance;
    embed_i32 offset_distance;
    void *cell;
    embed_i32 *x_out;
    embed_i32 *y_out;
    unsigned int room;
    unsigned int *path_end_out;
    unsigned int paths_room;
    unsigned int *count_out;
    unsigned int *paths_out;
};

typedef struct
{
    unsigned long long (*bytes)(const PhysicsComposeCfg *args);
    unsigned int (*outlined)(const PhysicsComposeCfg *args);
} PhysicsComposeNs;
EMBED_TABLE_LAYOUT(PhysicsComposeNs, bytes, outlined);
EMBED_TABLE_STORAGE PhysicsComposeNs physics_compose EMBED_UNUSED = {
    .bytes = physics_compose_bytes,
    .outlined = physics_compose_outlined,
};

#endif
