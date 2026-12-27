// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights.h: the Weights view of Spine as an edit of the vertices of a mesh, a path, a `boundingbox` or a clip. A
// table holds a weight for each vertex and each bone that the attachment is bound to. A tool changes the table, and the
// put then gives the vertices of the edit (edit_weights.c). Auto finds the weights from the shape
// (edit_weights_auto.c).
//
// The weights of a vertex add to 1. A bone gets more weight at the cost of the other bones of the vertex, in the shares
// that they have. A locked bone keeps its weights
#ifndef REDDO2D_EDIT_WEIGHTS_H
#define REDDO2D_EDIT_WEIGHTS_H

#include "edit_mesh.h"

typedef struct Reddo2dWeightsCfg Reddo2dWeightsCfg;

// the most sides of the shape that Auto and Smooth walk: three for each triangle of a mesh, or one for each vertex
#define REDDO2D_WEIGHT_SIDES (3u * REDDO2D_MESH_TRIANGLES)

// the brushes of the Weights tool of Spine
#define REDDO2D_BRUSH_ADD 0u
#define REDDO2D_BRUSH_REMOVE 1u
#define REDDO2D_BRUSH_REPLACE 2u

// The two choices of Weld of Spine. The first gives each vertex the weights of the other attachment at its place. The
// second gives them only to the vertices that lie on a vertex of the other attachment
#define REDDO2D_WELD_ALL 0u
#define REDDO2D_WELD_OVERLAPPING 1u

// The weights of an attachment. First come the count of its bones and their places in the skeleton, in the order of
// the bones list. A bit for each locked bone and the count of the vertices follow. Then come the weight of each vertex
// on each bone, and its place on the axes of each bone, x and y. The world place of each vertex follows. Last is the
// matrix of each bone at its bind, as a line of `bind` has it (skeleton.h)
typedef struct
{
    unsigned int bones;
    unsigned int bone[REDDO2D_BOUND_BONES];
    unsigned long long locked;
    unsigned int vertices;
    float weight[REDDO2D_EDIT_VERTICES][REDDO2D_BOUND_BONES];
    float place[REDDO2D_EDIT_VERTICES][REDDO2D_BOUND_BONES][2];
    float world[2u * REDDO2D_EDIT_VERTICES];
    float bind[REDDO2D_BOUND_BONES][REDDO2D_BIND_NUMBERS];
} Reddo2dEditWeights;

// The settings of a brush of Spine. They are its kind, its strength from 0 to 1, and its size as a radius in the world.
// Its feather is the share of the size, from 0 to 1, where the strength goes down to 0
typedef struct
{
    unsigned int kind;
    float strength;
    float size;
    float feather;
} Reddo2dWeightBrush;

// The weights of the vertices `vertices_read` in the setup pose `pose_read` into `weights`. The list has the bones of
// the lines of `bind`, then each other bone of a weight, which takes its matrix from the pose. A bone that a vertex has
// no weight on takes the place of the vertex at the bind. 1, or 0 where the bones pass REDDO2D_BOUND_BONES
int reddo2d_weights_taken(const Reddo2dWeightsCfg *args);
// The `count` bones at `bones` bound to the attachment after those of its list. A bone that the list has stays. The
// first bones take the weights of Auto, and a later bone starts at 0. 1, or 0 where the bones pass their bound or a
// bone has no inverse
int reddo2d_weights_bound(const Reddo2dWeightsCfg *args);
// The bones of the bits `bone_picks` taken out of the list. Their weights go to the other bones of each vertex
void reddo2d_weights_removed(const Reddo2dWeightsCfg *args);
// Direct of Spine: the bones of the bits `bone_picks` take the weight `value` from 0 to 1 on the vertices of the bits
// `vertex_picks`. Several bones share the room that the locked bones leave. With `shares_read`, this call and the next
// two change each other vertex by its share
void reddo2d_weights_set(const Reddo2dWeightsCfg *args);
// a drag of Direct: `value` added to the weights of the same bones on the same vertices
void reddo2d_weights_moved(const Reddo2dWeightsCfg *args);
// The brush `brush_read` at the place `x`, `y` in the world for the bones of the bits `bone_picks`. It works on the
// vertices of the bits `vertex_picks`, or on each vertex where there is no bit. `weights_read` has the weights at the
// press of the stroke
void reddo2d_weights_brushed(const Reddo2dWeightsCfg *args);
// Smooth of Spine: the weights of each vertex as the mean of its own and those of its neighbors. The neighbors are at
// the other ends of the hull edges and of the manual edges
void reddo2d_weights_smoothed(const Reddo2dWeightsCfg *args);
// Prune of Spine: each vertex keeps the `count` greatest weights that are not below `value`, one at least. The rest
// goes to them by their shares. The answer is the count of the weights that go. With `counts_alone` 1, no weight
// changes
unsigned int reddo2d_weights_pruned(const Reddo2dWeightsCfg *args);
// Swap of Spine: the two bones of the bits `bone_picks` change their weights. 1, or 0 where the bits are not two
int reddo2d_weights_swapped(const Reddo2dWeightsCfg *args);
// Weld of Spine: the weights take those of `weights_read` for the bones that both have, by the choice `options`.
// `mesh_read` holds the triangles of that attachment, EMBED_NULL where it is no mesh. The answer is the count of the
// vertices that change, 0 where the two have fewer than two bones in common
unsigned int reddo2d_weights_welded(const Reddo2dWeightsCfg *args);
// A paste of copied weights. The vertices of the bits `vertex_picks` take the weights that those of the bits
// `picks_read` have in `weights_read`, in the order of the vertices. The two attachments can be the same. A copied bone
// that the list does not have goes at its end. A locked bone keeps its weights.
//
// 1, or 0 with no change where the counts of the vertices differ, where they are 0, or where a bone does not go
int reddo2d_weights_pasted(const Reddo2dWeightsCfg *args);
// Update of Spine: each vertex takes its place on the axes of each bone as the pose `pose_read` has them. No vertex
// moves in that pose
void reddo2d_weights_updated(const Reddo2dWeightsCfg *args);
// The bone `from` of the list moved to the place `to`. Where the bits `bone_picks` have that bone, each bone of the
// bits goes there with it, in the order of the list
void reddo2d_weights_ordered(const Reddo2dWeightsCfg *args);
// The vertices of `vertices_read` with the weights `weights_read` into `vertices_out`. A vertex takes its
// REDDO2D_VERTEX_BONES greatest weights. With no bone in the list, the vertices have no weights and stay at their world
// places. For a mesh, `mesh_out` takes `mesh_read` with those vertices in place of `vertices_out`. Its triangles go in
// the order of the bones list. 1, or 0 where the bone of the `slot` has no inverse and the list has no bone
int reddo2d_weights_put(const Reddo2dWeightsCfg *args);
// Auto of Spine for the bones of the bits `bone_picks` on the vertices of the bits `vertex_picks`. No bit means each
// bone, or each vertex. There, each other bone with no lock goes to 0. 1, or 0 where the pool of `owner` has no cell
// (edit_weights_auto.c)
int reddo2d_weights_automatic(const Reddo2dWeightsCfg *args);

struct Reddo2dWeightsCfg
{
    const Reddo2dPose *pose_read;
    const Reddo2dEditVertices *vertices_read;
    Reddo2dEditVertices *vertices_out;
    // the triangles, the hull and the manual edges of a mesh, EMBED_NULL for another attachment
    const Reddo2dEditMesh *mesh_read;
    Reddo2dEditMesh *mesh_out;
    Reddo2dEditWeights *weights;
    const Reddo2dEditWeights *weights_read;
    const unsigned int *bones;
    unsigned int count;
    unsigned long long bone_picks;
    // REDDO2D_EDIT_VERTEX_WORDS words, EMBED_NULL for each vertex
    const unsigned long long *vertex_picks;
    // the share of each vertex in the soft selection as vertices_softened gives it (edit.h), EMBED_NULL for none
    const float *shares_read;
    // the vertices that a paste takes from, REDDO2D_EDIT_VERTEX_WORDS words
    const unsigned long long *picks_read;
    const Reddo2dWeightBrush *brush_read;
    float value;
    float x;
    float y;
    unsigned int from;
    unsigned int to;
    unsigned int options;
    unsigned int counts_alone;
    const CellOwner *owner;
};

typedef struct
{
    int (*taken)(const Reddo2dWeightsCfg *args);
    int (*bound)(const Reddo2dWeightsCfg *args);
    void (*removed)(const Reddo2dWeightsCfg *args);
    void (*set)(const Reddo2dWeightsCfg *args);
    void (*moved)(const Reddo2dWeightsCfg *args);
    void (*brushed)(const Reddo2dWeightsCfg *args);
    void (*smoothed)(const Reddo2dWeightsCfg *args);
    unsigned int (*pruned)(const Reddo2dWeightsCfg *args);
    int (*swapped)(const Reddo2dWeightsCfg *args);
    unsigned int (*welded)(const Reddo2dWeightsCfg *args);
    int (*pasted)(const Reddo2dWeightsCfg *args);
    void (*updated)(const Reddo2dWeightsCfg *args);
    void (*ordered)(const Reddo2dWeightsCfg *args);
    int (*put)(const Reddo2dWeightsCfg *args);
    int (*automatic)(const Reddo2dWeightsCfg *args);
} Reddo2dWeightsNs;
EMBED_TABLE_LAYOUT(Reddo2dWeightsNs, taken, bound, removed, set, moved, brushed, smoothed, pruned, swapped, welded,
                   pasted, updated, ordered, put, automatic);
EMBED_TABLE_STORAGE Reddo2dWeightsNs reddo2d_weights EMBED_UNUSED = {
    .taken = reddo2d_weights_taken,
    .bound = reddo2d_weights_bound,
    .removed = reddo2d_weights_removed,
    .set = reddo2d_weights_set,
    .moved = reddo2d_weights_moved,
    .brushed = reddo2d_weights_brushed,
    .smoothed = reddo2d_weights_smoothed,
    .pruned = reddo2d_weights_pruned,
    .swapped = reddo2d_weights_swapped,
    .welded = reddo2d_weights_welded,
    .pasted = reddo2d_weights_pasted,
    .updated = reddo2d_weights_updated,
    .ordered = reddo2d_weights_ordered,
    .put = reddo2d_weights_put,
    .automatic = reddo2d_weights_automatic,
};

#endif
