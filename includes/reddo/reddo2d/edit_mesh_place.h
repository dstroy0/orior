// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_place.h: a place of a mesh in the frame, and its place on the image of the mesh. The triangles of the mesh
// map one to the other. Each call reads what its caller gives and holds no state (edit_mesh_place.c)
#ifndef REDDO2D_EDIT_MESH_PLACE_H
#define REDDO2D_EDIT_MESH_PLACE_H

#include "edit_mesh.h"

typedef struct Reddo2dMeshPlaceCfg Reddo2dMeshPlaceCfg;

// the sides of an image
#define REDDO2D_MESH_PLACE_SIDES 4u

// The place `x`, `y` of the frame on the image of `mesh_read`, into `place_out`. The triangle that holds the place maps
// it, and outside the mesh the nearest one goes on. The answer is the count of units of the image in a unit of the
// frame there, or 0 where no triangle has an area
float reddo2d_mesh_place_imaged(const Reddo2dMeshPlaceCfg *args);
// The place `x`, `y` on the image in the frame into `place_out`. `mesh_read` has a vertex in each corner of the image,
// from the top left round it, and the image has a size
void reddo2d_mesh_place_cornered(const Reddo2dMeshPlaceCfg *args);
// The sides of the image near a vertex of `vertex_picks`, as they lie in the frame, into `lines_out`: the two ends of
// each, x and y. The triangle at the vertex maps the ends. The answer is the count of the sides, at most
// REDDO2D_MESH_PLACE_SIDES
unsigned int reddo2d_mesh_place_bordered(const Reddo2dMeshPlaceCfg *args);
// the place nearest `x`, `y` inside `grip`, among the `count` places at `places_read`, REDDO2D_NONE for none
unsigned int reddo2d_mesh_place_nearest(const Reddo2dMeshPlaceCfg *args);
// The bytes that a text of `length` bytes takes at most with the mesh `mesh_read` in place of one of its meshes. Each
// deform key of `skeleton_read` can take an offset for each vertex
size_t reddo2d_mesh_place_mesh_room(const Reddo2dMeshPlaceCfg *args);
// the same for the vertices `vertices_read` of an attachment that is no mesh
size_t reddo2d_mesh_place_vertices_room(const Reddo2dMeshPlaceCfg *args);

struct Reddo2dMeshPlaceCfg
{
    const Reddo2dEditMesh *mesh_read;
    const Reddo2dEditVertices *vertices_read;
    const Reddo2dSkeleton *skeleton_read;
    unsigned long long length;
    // REDDO2D_EDIT_VERTEX_WORDS words
    const unsigned long long *vertex_picks;
    const float *places_read;
    unsigned int count;
    float x;
    float y;
    float grip;
    float *place_out;
    float *lines_out;
};

typedef struct
{
    float (*imaged)(const Reddo2dMeshPlaceCfg *args);
    void (*cornered)(const Reddo2dMeshPlaceCfg *args);
    unsigned int (*bordered)(const Reddo2dMeshPlaceCfg *args);
    unsigned int (*nearest)(const Reddo2dMeshPlaceCfg *args);
    size_t (*mesh_room)(const Reddo2dMeshPlaceCfg *args);
    size_t (*vertices_room)(const Reddo2dMeshPlaceCfg *args);
} Reddo2dMeshPlaceNs;
EMBED_TABLE_LAYOUT(Reddo2dMeshPlaceNs, imaged, cornered, bordered, nearest, mesh_room, vertices_room);
EMBED_TABLE_STORAGE Reddo2dMeshPlaceNs reddo2d_mesh_place EMBED_UNUSED = {
    .imaged = reddo2d_mesh_place_imaged,
    .cornered = reddo2d_mesh_place_cornered,
    .bordered = reddo2d_mesh_place_bordered,
    .nearest = reddo2d_mesh_place_nearest,
    .mesh_room = reddo2d_mesh_place_mesh_room,
    .vertices_room = reddo2d_mesh_place_vertices_room,
};

#endif
