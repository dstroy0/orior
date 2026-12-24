// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_internal.h: what the files of the mesh edit share. That is the transform of a region, the places of the
// vertices in the world, and the run of the text (edit_mesh.c, edit_mesh_vertex.c, edit_mesh_build.c,
// edit_mesh_write.c)
#ifndef REDDO2D_EDIT_MESH_INTERNAL_H
#define REDDO2D_EDIT_MESH_INTERNAL_H
#include "edit_internal.h"
#include "edit_mesh.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the values of the transform of a region: x, y, rotation, scaleX and scaleY, and their keys (edit_mesh.c)
#define EDIT_MESH_VALUES 5u
extern const char *const g_edit_mesh_transform[EDIT_MESH_VALUES];
// the least size of a matrix and of a side of an image that the mesh edit divides by
#define EDIT_MESH_SMALL 0.000000001

// A vertex of the list of a new mesh. First comes its vertex in the old mesh, REDDO2D_NONE for a new one. Then come
// whether it takes the shares of the triangle at its place, and its place on the image. Last comes 1 where a delete
// opened the edge of the hull after it
typedef struct
{
    unsigned int old;
    unsigned int shares;
    float x;
    float y;
    unsigned int opened;
} EditMeshEntry;

// The three vertices of a triangle that a place on the image lies in, and the share of each in the place
typedef struct
{
    unsigned int source[3];
    float share[3];
} EditMeshShare;

// the list of the vertices of a new mesh, the hull first
typedef struct
{
    unsigned int count;
    unsigned int hull;
    EditMeshEntry entry[REDDO2D_EDIT_VERTICES];
} EditMeshList;

// The width and the height of the image of the attachment into `size`. The keys that it gives come first, then the size
// of the image in the arguments. 1, or 0 where a side has no size (edit_mesh.c)
int edit_mesh_image_size(const Reddo2dEditCfg *args, const Reddo2dAttachment *attachment, double *size);
// The move `world`, x and y, in the world as a move on the bone `bone` into `place`, through the inverse of its matrix.
// A bone whose matrix has no inverse gives 0 (edit_mesh.c)
void edit_mesh_turned_back(const Reddo2dPoseBone *bone, const double *world, float *place);
// The statement at the byte `at` onto `out` as a mesh whose image has the width and the height `size`, without `hull`.
// The statement of a region also leaves out the keys of its transform and `wireframe` (edit_mesh_write.c)
void edit_mesh_statement_put(const Reddo2dEditCfg *args, unsigned int at, const double *size);
// the byte of the line `number` of the text, from 1 (edit_mesh_write.c)
unsigned int edit_mesh_line_at(const Reddo2dEditCfg *args, unsigned int number);
// The lines of `triangles` of `mesh` onto `out`, each after a line end (edit_mesh_write.c)
void edit_mesh_triangles_put(VerbaLinea *out, const Reddo2dEditMesh *mesh);
// The change of the text for the mesh `mesh_read`, or for the region of the transform `value` where it is not NULL. 1,
// or 0 where `out` is full (edit_mesh_write.c)
int edit_mesh_run_put(const Reddo2dEditCfg *args, const double *value);

// The vertices of `mesh`, which has its UVs, put with no weights where their UVs lie on the image of `mesh_read`. The
// image keeps its place on the bone. 1, or 0 where the UVs of `mesh_read` lie on one line (edit_mesh.c)
int edit_mesh_renewed(const Reddo2dEditCfg *args, Reddo2dEditMesh *mesh);

// The place nearest the place of `args` on the edge of `mesh` from `one` to `other` into `on`. The answer is the square
// of the way to it (edit_mesh_vertex.c)
float edit_mesh_edge_near(const Reddo2dEditMesh *mesh, unsigned int one, unsigned int other, const Reddo2dEditCfg *args,
                          float *on);
// The corners of the outline of the pixels of `image_read` into `places`, x and y of each. The image is at the right of
// the outline. A place counts in cells of `side_out` pixels, one pixel where the corners fit. The answer is the count,
// `room` at most, or 0 for an image with no pixel at the threshold (edit_mesh_outline.c)
unsigned int edit_mesh_outlined(const Reddo2dEditCfg *args, unsigned int *places, unsigned int room,
                                unsigned int *side_out);
// The next five are in edit_mesh_build.c
//
// the place of the vertex `vertex` of `mesh` on its image, x and y, into `place`
void edit_mesh_place(const Reddo2dEditMesh *mesh, unsigned int vertex, float *place);
// The triangles of `mesh` made from its places on the image, its hull and its edges. 1, or 0 where it gives none
int edit_mesh_triangled(Reddo2dEditMesh *mesh);
// The triangles of `mesh` in the order of the bones that it is bound to. Each goes with the bone of the greatest sum of
// weights on its vertices. Those of the first bone come last, on top of the others. A mesh with no weights keeps its
// order
void edit_mesh_ordered(Reddo2dEditMesh *mesh);
// the triangles of `mesh`, which has its weights, made and then put in order. 1, or 0 where it gives none
int edit_mesh_triangled_ordered(Reddo2dEditMesh *mesh);
// The manual edge from `one` to `other` put after the edges of `mesh`. An edge of the hull, an edge that is there and
// an edge past the bound stay out
void edit_mesh_edge_put(Reddo2dEditMesh *mesh, unsigned int one, unsigned int other);
// The shares of the place `x`, `y` on the image in a triangle of `mesh`, into `share`. Of all the triangles, the
// least share in this one is the greatest. The answer is that least share, and it is below 0 for a place outside the
// hull
double edit_mesh_shares(const Reddo2dEditMesh *mesh, float x, float y, EditMeshShare *share);
// The mesh of the vertices of `list` into `mesh_out`, with the manual edges of `mesh_read` whose vertices stay. The
// edge `skipped` stays out. 1, or 0 where the vertices pass a bound or give no triangles
int edit_mesh_built(const Reddo2dEditCfg *args, const EditMeshList *list, unsigned int skipped);

#endif
