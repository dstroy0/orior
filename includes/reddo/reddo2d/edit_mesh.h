// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh.h: the edits of a mesh of Spine. Mesh turns a region into a mesh and back (edit_mesh.c). The tools of the
// edit mode of a mesh are Modify, Create and Delete. Each works on the vertices at their places on the image
// (edit_mesh_vertex.c).
//
// A tool reads one mesh and gives another. The write then puts the new mesh in the text, and carries the deform keys
// of the old mesh to the new vertices (edit_mesh_write.c)
#ifndef REDDO2D_EDIT_MESH_H
#define REDDO2D_EDIT_MESH_H

#include "edit.h"
#include "mesh.h"

// The most manual edges of a mesh. The edges of triangles on the vertices are less than three for each vertex
#define REDDO2D_EDIT_MESH_EDGES (3u * REDDO2D_EDIT_VERTICES)
_Static_assert(REDDO2D_MESH_VERTICES == REDDO2D_EDIT_VERTICES, "edit_mesh.h: a mesh has the vertices of an edit");

// Deformed of the edit mode of a mesh, for `options`. With it, a vertex that moves on the image also moves on its bones
#define REDDO2D_MESH_DEFORMED 1u
// The option of edge_picked for the edge loop selection of Spine, for `options`
#define REDDO2D_MESH_LOOP 2u
// The option of resized, for `options`. With it, the contents of the image keep their size on the mesh
#define REDDO2D_MESH_CONTENTS 4u

// The settings of Trace of Spine. Detail gives the count of the vertices, from 0 to 100. Concavity gives the priority
// of a concave area, from 0 to 100. Refinement gives the count of the tries for the least area, from 0 to 100. A pixel
// with an alpha below `alpha` does not count.
//
// `padding` is the space around the image in pixels. Each `seed` gives another hull, as Refresh does
struct Reddo2dEditTrace
{
    unsigned int detail;
    unsigned int concavity;
    unsigned int refinement;
    unsigned int alpha;
    unsigned int padding;
    unsigned int seed;
};

// Where a vertex of a mesh comes from: three vertices of the mesh before the edit, and the share of each. A vertex that
// the edit keeps has itself with a share of 1
typedef struct
{
    unsigned int source[3];
    float share[3];
} Reddo2dEditMeshShare;

// A mesh in an edit. First come its vertices with their numbers and weights, and the width and the height of its image.
// Then come the count of the vertices of its hull, its UVs, and its manual edges as pairs of vertices. An edge of the
// hull is no manual edge. Then come its triangles, and the share of each vertex.
//
// `renewed` is 1 where the vertices are new and the deform keys go
struct Reddo2dEditMesh
{
    Reddo2dEditVertices set;
    float width;
    float height;
    unsigned int hull;
    float uv[2u * REDDO2D_EDIT_VERTICES];
    unsigned int edges;
    unsigned int edge[2u * REDDO2D_EDIT_MESH_EDGES];
    unsigned int triangles;
    unsigned int triangle[3u * REDDO2D_MESH_TRIANGLES];
    Reddo2dEditMeshShare share[REDDO2D_EDIT_VERTICES];
    unsigned int renewed;
};

// Mesh of Spine for the region `attachment` of `skeleton_read`, whose image is `image_width` by `image_height` where
// the region gives no size. The region becomes a mesh with a vertex in each corner. The `length` bytes at `text` are
// the text of the read. The change goes onto `out` as one run of the text, with its lines into `places_out` as
// skin_duplicated gives them (edit.h).
//
// The line of the attachment in the new text goes into `lines_out`. 1, or 0 for an attachment that is no region of an
// image, an image with no size, or a full `out` (edit_mesh.c)
int reddo2d_edit_mesh_made(const Reddo2dEditCfg *args);
// The mesh `attachment` of `skeleton_read` back to a region, with the transform nearest to its vertices. Its deform
// keys go. `pose_read` holds the world of the setup pose, which places the vertices with weights. The rest is as for
// mesh_made. 0 also where a linked mesh has the mesh as its parent, or its UVs lie on one line (edit_mesh.c)
int reddo2d_edit_mesh_unmade(const Reddo2dEditCfg *args);
// The mesh `attachment` of the skeleton of `pose_read` into `mesh_out`, with the size of its image as mesh_made takes
// it. The pose holds the world of the setup pose. A mesh with no `hull` takes each vertex as its hull. 1, or 0 where
// the attachment is no mesh, passes the bounds, or its image has no size (edit_mesh_vertex.c)
int reddo2d_edit_mesh_taken(const Reddo2dEditCfg *args);
// The vertex of `mesh_read` nearest the place `x`, `y` on its image, REDDO2D_NONE where none is inside `grip`
unsigned int reddo2d_edit_mesh_vertex_found(const Reddo2dEditCfg *args);
// The manual edge of `mesh_read` nearest the place `x`, `y` on its image, REDDO2D_NONE where none is inside `grip`
unsigned int reddo2d_edit_mesh_edge_found(const Reddo2dEditCfg *args);
// The two vertices of the edge of `mesh_read` nearest the place `x`, `y` on its image, as bits put in `picks_out`. The
// edge is one of the hull or a manual edge. With REDDO2D_MESH_LOOP in `options`, each next edge in a line with it adds
// its vertices too. 1, or 0 where no edge is inside `grip` (edit_mesh_loop.c)
int reddo2d_edit_mesh_edge_picked(const Reddo2dEditCfg *args);
// Modify of Spine: the vertices of `mesh_read` that the bits of `vertex_picks` name, moved by `x`, `y` on the image
// into `mesh_out`. A vertex stops at the side of the image. The vertices keep their places on their bones, and with
// REDDO2D_MESH_DEFORMED in `options` they take the places of the mesh there. 1, or 0 where the vertices give no
// triangles
int reddo2d_edit_mesh_moved(const Reddo2dEditCfg *args);
// Create of Spine: a new vertex of `mesh_read` at the place `x`, `y` on the image into `mesh_out`, with its place into
// `lines_out`. A place inside `grip` of an edge goes onto the edge. A place outside the hull goes into the nearest edge
// of the hull. The mesh keeps its shape, and the vertex takes the weights of the triangle that it lies in. 1, or 0
// where the vertices are at their bound or give no triangles
int reddo2d_edit_mesh_vertex_made(const Reddo2dEditCfg *args);
// Create of Spine: a manual edge from `vertex` to `vertex_to` of `mesh_read` into `mesh_out`. 1, or 0 where the edge is
// there, or it leaves the hull or crosses a manual edge
int reddo2d_edit_mesh_edge_made(const Reddo2dEditCfg *args);
// Delete of Spine: the vertices of `mesh_read` that the bits of `vertex_picks` name go, with their edges, into
// `mesh_out`. An inner vertex that the smaller hull leaves outside or on its side goes into the hull. 1, or 0 where
// the hull has less than three vertices then, or the vertices give no triangles
int reddo2d_edit_mesh_vertices_deleted(const Reddo2dEditCfg *args);
// Delete of Spine: the manual edge `edge` of `mesh_read` goes, into `mesh_out`. 1, or 0 for an edge past the edges
int reddo2d_edit_mesh_edge_deleted(const Reddo2dEditCfg *args);
// The two Resets of Spine into `mesh_out`, with no weights. The Reset of the edit mode leaves a vertex in each corner.
// The Reset of the properties keeps the vertices of `mesh_read`, at the places that their UVs give them. 1, or 0 where
// the UVs lie on one line (edit_mesh.c)
int reddo2d_edit_mesh_cornered(const Reddo2dEditCfg *args);
int reddo2d_edit_mesh_reset(const Reddo2dEditCfg *args);
// The image resize of Spine: `mesh_read` into `mesh_out` with an image of `image_width` by `image_height`. With
// REDDO2D_MESH_CONTENTS in `options`, the UVs of a larger side go nearer to the middle of the image. The vertices, the
// weights and the deform keys stay. 1, or 0 for an image with no size (edit_mesh.c)
int reddo2d_edit_mesh_resized(const Reddo2dEditCfg *args);
// New of Spine: the `count` places at `places_read`, x and y of each on the image of `mesh_read`, as the hull of a mesh
// with no weights into `mesh_out`. 1, or 0 where the places are no hull or are past the bound (edit_mesh_generate.c)
int reddo2d_edit_mesh_drawn(const Reddo2dEditCfg *args);
// Generate of Spine: more vertices for `mesh_read` into `mesh_out`, with no weights. The four corners alone, or a grid,
// give a denser grid. Each other mesh keeps its vertices, and new ones go into its largest triangles. 1, or 0 where the
// vertices pass the bound (edit_mesh_generate.c)
int reddo2d_edit_mesh_generated(const Reddo2dEditCfg *args);
// Trace of Spine: a hull around the pixels of `image_read` with the settings `trace_read`, in place of the vertices of
// `mesh_read`, with no weights into `mesh_out`. The hull cuts off no pixel at the threshold or above it. Its cells come
// from `owner` on the temporary tier. 1, or 0 where the image has no such pixel or the pool has no cell
// (edit_mesh_trace.c)
int reddo2d_edit_mesh_traced(const Reddo2dEditCfg *args);
// The mesh `mesh_read` in place of the mesh `mesh_from_read` of `skeleton_read`, the mesh of the text. The change goes
// onto `out` as mesh_made gives it. The deform keys take the new vertices, or go where `renewed` is 1. 1, or 0
// where `out` is full (edit_mesh_write.c)
int reddo2d_edit_mesh_written(const Reddo2dEditCfg *args);
// The statement of a mesh, the `length` bytes at `text`, onto `out` with the rotation, `scaleX` and `scaleY` at
// `transform_read`. A default value stays out, and so 0, 1 and 1 give the Freeze of Spine. 1, or 0 where the text is no
// statement of an attachment or `out` is full (edit_mesh_write.c)
int reddo2d_edit_mesh_transformed(const Reddo2dEditCfg *args);

typedef struct
{
    int (*made)(const Reddo2dEditCfg *args);
    int (*unmade)(const Reddo2dEditCfg *args);
    int (*taken)(const Reddo2dEditCfg *args);
    unsigned int (*vertex_found)(const Reddo2dEditCfg *args);
    unsigned int (*edge_found)(const Reddo2dEditCfg *args);
    int (*moved)(const Reddo2dEditCfg *args);
    int (*vertex_made)(const Reddo2dEditCfg *args);
    int (*edge_made)(const Reddo2dEditCfg *args);
    int (*vertices_deleted)(const Reddo2dEditCfg *args);
    int (*edge_deleted)(const Reddo2dEditCfg *args);
    int (*cornered)(const Reddo2dEditCfg *args);
    int (*reset)(const Reddo2dEditCfg *args);
    int (*drawn)(const Reddo2dEditCfg *args);
    int (*generated)(const Reddo2dEditCfg *args);
    int (*written)(const Reddo2dEditCfg *args);
    int (*transformed)(const Reddo2dEditCfg *args);
    int (*edge_picked)(const Reddo2dEditCfg *args);
    int (*traced)(const Reddo2dEditCfg *args);
    int (*resized)(const Reddo2dEditCfg *args);
} Reddo2dEditMeshNs;
EMBED_TABLE_LAYOUT(Reddo2dEditMeshNs, made, unmade, taken, vertex_found, edge_found, moved, vertex_made, edge_made,
                   vertices_deleted, edge_deleted, cornered, reset, drawn, generated, written, transformed, edge_picked,
                   traced, resized);
EMBED_TABLE_STORAGE Reddo2dEditMeshNs reddo2d_edit_mesh EMBED_UNUSED = {
    .made = reddo2d_edit_mesh_made,
    .unmade = reddo2d_edit_mesh_unmade,
    .taken = reddo2d_edit_mesh_taken,
    .vertex_found = reddo2d_edit_mesh_vertex_found,
    .edge_found = reddo2d_edit_mesh_edge_found,
    .moved = reddo2d_edit_mesh_moved,
    .vertex_made = reddo2d_edit_mesh_vertex_made,
    .edge_made = reddo2d_edit_mesh_edge_made,
    .vertices_deleted = reddo2d_edit_mesh_vertices_deleted,
    .edge_deleted = reddo2d_edit_mesh_edge_deleted,
    .cornered = reddo2d_edit_mesh_cornered,
    .reset = reddo2d_edit_mesh_reset,
    .drawn = reddo2d_edit_mesh_drawn,
    .generated = reddo2d_edit_mesh_generated,
    .written = reddo2d_edit_mesh_written,
    .transformed = reddo2d_edit_mesh_transformed,
    .edge_picked = reddo2d_edit_mesh_edge_picked,
    .traced = reddo2d_edit_mesh_traced,
    .resized = reddo2d_edit_mesh_resized,
};

#endif
