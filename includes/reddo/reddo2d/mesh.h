// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh.h: the triangles of a mesh from its vertices, as the editor of Spine makes them. The vertices of the hull come
// first, in their order round the mesh, and the inner vertices follow. The triangles fill the hull and take each
// vertex.
//
// The edges between the vertices are those of Delaunay: no vertex lies inside the circle round a triangle. A manual
// edge stays an edge of the triangles, and no other edge crosses it (mesh.c)
#ifndef REDDO2D_MESH_H
#define REDDO2D_MESH_H

#include "skeleton.h"

// the vertices of a mesh that the editor takes, and the triangles that they give at most
#define REDDO2D_MESH_VERTICES REDDO2D_PATH_VERTICES
#define REDDO2D_MESH_TRIANGLES (2u * REDDO2D_MESH_VERTICES)

typedef struct Reddo2dMeshCfg Reddo2dMeshCfg;

// The triangles of the `vertices` places at `places`, x and y of each, into `triangles_out`, three vertices for each.
// The first `hull` vertices are the hull, and either turn of it is good. The manual edges are the `edges` pairs of
// vertices at `edge_pairs`.
//
// The answer is the count of the triangles, `hull - 2` and two for each inner vertex, or 0 for a refusal. A refusal is
// a hull of less than three vertices, a hull that crosses itself, or an inner vertex outside the hull. Two vertices at
// one place and a count past REDDO2D_MESH_VERTICES are refusals too.
//
// A manual edge that leaves the hull or crosses a manual edge before it does not go
unsigned int reddo2d_mesh_triangulated(const Reddo2dMeshCfg *args);

struct Reddo2dMeshCfg
{
    const float *places;
    unsigned int vertices;
    unsigned int hull;
    const unsigned int *edge_pairs;
    unsigned int edges;
    unsigned int *triangles_out;
};

typedef struct
{
    unsigned int (*triangulated)(const Reddo2dMeshCfg *args);
} Reddo2dMeshNs;
EMBED_TABLE_LAYOUT(Reddo2dMeshNs, triangulated);
EMBED_TABLE_STORAGE Reddo2dMeshNs reddo2d_mesh EMBED_UNUSED = {
    .triangulated = reddo2d_mesh_triangulated,
};

#endif
