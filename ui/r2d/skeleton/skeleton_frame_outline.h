// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_frame_outline.h: the finds in the outlines of a frame, for a press, a box and a name tag in the viewport.
// The calls hold no state (skeleton_frame_outline.c)
#ifndef R2D_SKELETON_FRAME_OUTLINE_H
#define R2D_SKELETON_FRAME_OUTLINE_H
#include "../../../includes/reddo/reddo2d/bake.h"
#include "../../../includes/reddo/reddo2d/box_select.h"

typedef struct R2dSkeletonFrameOutlineCfg R2dSkeletonFrameOutlineCfg;

// 1 where the type `type` of an attachment draws an image: a region, a mesh and a linked mesh
int r2d_skeleton_frame_outline_imaged(const R2dSkeletonFrameOutlineCfg *args);
// The middle of the box of the outline `outline_read`, x and y into `middle_out`
void r2d_skeleton_frame_outline_middle(const R2dSkeletonFrameOutlineCfg *args);
// The `slot` of the region or the mesh in front at the place `x`, `y`, REDDO2D_NONE for none. `order_read` has the
// `slot` at each place of the draw order
unsigned int r2d_skeleton_frame_outline_front(const R2dSkeletonFrameOutlineCfg *args);
// A bit into `slots_out` for the `slot` of each outline that the drag `drag_read` touches or covers, x and y of its
// first place and of its last. `images` and `others` at 1 let the images and the other attachments in
void r2d_skeleton_frame_outline_boxed(const R2dSkeletonFrameOutlineCfg *args);
// The vertex nearest to the place `x`, `y` inside `grip`, with its `slot` into `slot_out` and its place into
// `vertex_out`. Both stay where no vertex is there. The outline of the `slot` `slot` counts, and with `others` at 1
// each other one but a mesh. A region has no vertex
void r2d_skeleton_frame_outline_vertex(const R2dSkeletonFrameOutlineCfg *args);

// A find goes over the `count` outlines at `outlines_read`, with their places at `places_read`. An attachment with a
// bit in `foreign_read` is of a skin that a press does not take
struct R2dSkeletonFrameOutlineCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dBakeOutline *outlines_read;
    unsigned int count;
    const float *places_read;
    const unsigned long long *foreign_read;
    const unsigned int *order_read;
    const Reddo2dBakeOutline *outline_read;
    unsigned int type;
    float x;
    float y;
    const float *drag_read;
    int images;
    int others;
    float *middle_out;
    unsigned long long *slots_out;
    unsigned int slot;
    float grip;
    unsigned int *slot_out;
    unsigned int *vertex_out;
};

typedef struct
{
    int (*imaged)(const R2dSkeletonFrameOutlineCfg *args);
    void (*middle)(const R2dSkeletonFrameOutlineCfg *args);
    unsigned int (*front)(const R2dSkeletonFrameOutlineCfg *args);
    void (*boxed)(const R2dSkeletonFrameOutlineCfg *args);
    void (*vertex)(const R2dSkeletonFrameOutlineCfg *args);
} R2dSkeletonFrameOutlineNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFrameOutlineNs, imaged, middle, front, boxed, vertex);
EMBED_TABLE_STORAGE R2dSkeletonFrameOutlineNs r2d_skeleton_frame_outline EMBED_UNUSED = {
    .imaged = r2d_skeleton_frame_outline_imaged,
    .middle = r2d_skeleton_frame_outline_middle,
    .front = r2d_skeleton_frame_outline_front,
    .boxed = r2d_skeleton_frame_outline_boxed,
    .vertex = r2d_skeleton_frame_outline_vertex,
};

#endif
