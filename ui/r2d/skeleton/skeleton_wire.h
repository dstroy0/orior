// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_wire.h: the edges of the meshes that the viewport draws. The caller holds the record of them, and the calls
// hold no state (skeleton_wire.c)
#ifndef R2D_SKELETON_WIRE_H
#define R2D_SKELETON_WIRE_H
#include "../../../includes/reddo/reddo2d/skeleton.h"

// The most meshes whose edges the viewport draws, and the room of the places of their triangles and manual edges. The
// selected mesh comes first, and a mesh past the room draws no edges
#define R2D_SKELETON_WIRES 64u
#define R2D_SKELETON_WIRE_PLACES 65536u

typedef struct R2dSkeletonWireCfg R2dSkeletonWireCfg;

// The edges of a mesh outside of Edit Mesh. First come the place of its attachment, 1 where Wireframe is on, and 1
// where another mesh has the same vertices. The counts of its vertices and of the vertices of its hull follow. Then
// come its manual edges and its triangles, as the places of their vertices, each with its count
typedef struct
{
    unsigned int attachment;
    unsigned int wireframe;
    unsigned int shared;
    unsigned int vertices;
    unsigned int hull;
    const unsigned int *edge;
    unsigned int edges;
    const unsigned int *triangle;
    unsigned int triangles;
} R2dSkeletonWire;

// the wires and their count, and then the places of their triangles and edges with the count of those
typedef struct
{
    R2dSkeletonWire wires[R2D_SKELETON_WIRES];
    unsigned int count;
    unsigned int place[R2D_SKELETON_WIRE_PLACES];
    unsigned int places;
} R2dSkeletonWires;

// The edges of the attachment `attachment` of `skeleton_read` put after those of `wires_out`, where it is a mesh and
// the room holds them. A linked mesh has the edges of its parent
void r2d_skeleton_wire_kept(const R2dSkeletonWireCfg *args);
// 1 where the mesh `attachment` of `wires_read` shares its vertices with a linked mesh, else 0
unsigned int r2d_skeleton_wire_shared(const R2dSkeletonWireCfg *args);

struct R2dSkeletonWireCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int attachment;
    const R2dSkeletonWires *wires_read;
    R2dSkeletonWires *wires_out;
};

typedef struct
{
    void (*kept)(const R2dSkeletonWireCfg *args);
    unsigned int (*shared)(const R2dSkeletonWireCfg *args);
} R2dSkeletonWireNs;
EMBED_TABLE_LAYOUT(R2dSkeletonWireNs, kept, shared);
EMBED_TABLE_STORAGE R2dSkeletonWireNs r2d_skeleton_wire EMBED_UNUSED = {
    .kept = r2d_skeleton_wire_kept,
    .shared = r2d_skeleton_wire_shared,
};

#endif
