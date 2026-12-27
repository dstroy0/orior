// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_number.h: the numbers of the tools on an attachment with vertices, for the number fields of the
// toolbar. The calls hold no state (skeleton_vertex_number.c)
#ifndef R2D_SKELETON_VERTEX_NUMBER_H
#define R2D_SKELETON_VERTEX_NUMBER_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/edit.h"

typedef struct R2dSkeletonVertexNumberCfg R2dSkeletonVertexNumberCfg;

// The paste of `count` places onto the vertices `vertex` of the selection, x and y for each. With `world` at 1 they
// are places in the world, else on the bone of the `slot`
typedef struct
{
    const unsigned int *vertex;
    unsigned int count;
    const float *places;
    int world;
} R2dSkeletonVertexPaste;

// The vertices of the attachment that the `slot` `slot` shows in the pose `pose_read`, into `vertices_out`. 1, or 0 for
// no attachment, a region, or an attachment with no vertex
int r2d_skeleton_vertex_number_taken(const R2dSkeletonVertexNumberCfg *args);
// The numbers of the attachment whose vertices `vertices_read` has in the pose `pose_read`, into `drag_out`. Its place
// is the centroid of the vertices with a bit in `picks_read`. With EMBED_NULL or no bit, it is that of the hull of a
// mesh, or of all the vertices of another attachment. A whole mesh has the turn and the scale of its statement with
// `setup` at 1. 1, or 0 where the bone of its `slot` has no scale
int r2d_skeleton_vertex_number_read(const R2dSkeletonVertexNumberCfg *args);
// The drag of the tool `tool` that takes the numbers `from_read` to `to_read` under the bone `parent_read`, from the
// origin of the tool. The press goes into `press_out`, and the last place into `place_out`. 1, or 0 for a scale of 0
int r2d_skeleton_vertex_number_moved(const R2dSkeletonVertexNumberCfg *args);
// The world place of each vertex of `vertices_read` after the paste `paste_read`, into the 2 * REDDO2D_EDIT_VERTICES
// numbers at `place_out`. A vertex that the paste does not have stays
void r2d_skeleton_vertex_number_pasted(const R2dSkeletonVertexNumberCfg *args);

struct R2dSkeletonVertexNumberCfg
{
    const Reddo2dPose *pose_read;
    unsigned int slot;
    Reddo2dEditVertices *vertices_out;
    const Reddo2dEditVertices *vertices_read;
    const unsigned long long *picks_read;
    int setup;
    Reddo2dEditDrag *drag_out;
    unsigned int tool;
    const Reddo2dEditMatrix *parent_read;
    const Reddo2dPoseValues *from_read;
    const Reddo2dPoseValues *to_read;
    float *press_out;
    float *place_out;
    const R2dSkeletonVertexPaste *paste_read;
};

typedef struct
{
    int (*taken)(const R2dSkeletonVertexNumberCfg *args);
    int (*read)(const R2dSkeletonVertexNumberCfg *args);
    int (*moved)(const R2dSkeletonVertexNumberCfg *args);
    void (*pasted)(const R2dSkeletonVertexNumberCfg *args);
} R2dSkeletonVertexNumberNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVertexNumberNs, taken, read, moved, pasted);
EMBED_TABLE_STORAGE R2dSkeletonVertexNumberNs r2d_skeleton_vertex_number EMBED_UNUSED = {
    .taken = r2d_skeleton_vertex_number_taken,
    .read = r2d_skeleton_vertex_number_read,
    .moved = r2d_skeleton_vertex_number_moved,
    .pasted = r2d_skeleton_vertex_number_pasted,
};

#endif
