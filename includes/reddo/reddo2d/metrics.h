// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// metrics.h: the numbers of the Metrics view of Spine, which tell how a skeleton can perform in a game. They come from
// a pose in the world, the outlines of that pose, and an animation (metrics.c). The parts of a clip are in
// metrics_clip.c
#ifndef REDDO2D_METRICS_H
#define REDDO2D_METRICS_H
#include "bake.h"
#include "embed_dispatch_layout.h"
#include "pose.h"
#include "skeleton.h"

// The metrics of the skeleton: its bones, the times that the pose works out the matrix of a bone, its constraints and
// its slots
#define REDDO2D_METRICS_BONES 0u
#define REDDO2D_METRICS_BONE_TRANSFORMS 1u
#define REDDO2D_METRICS_CONSTRAINTS 2u
#define REDDO2D_METRICS_SLOTS 3u
// The metrics of the attachments. TOTAL counts the attachments of each skin, and the others count those on show. A
// vertex takes one transform for each of its bones. The area is in the units of the world, and each image counts whole
#define REDDO2D_METRICS_TOTAL 4u
#define REDDO2D_METRICS_VISIBLE 5u
#define REDDO2D_METRICS_VERTICES 6u
#define REDDO2D_METRICS_VERTEX_TRANSFORMS 7u
#define REDDO2D_METRICS_TRIANGLES 8u
#define REDDO2D_METRICS_AREA 9u
// the convex polygons of the clips on show, and the triangles that a clip cuts
#define REDDO2D_METRICS_CLIPPING_POLYGONS 10u
#define REDDO2D_METRICS_CLIPPED_TRIANGLES 11u
// The metrics of the animation. A timeline is one property of one record. A bezier curve is one value between two keys
#define REDDO2D_METRICS_TIMELINES 12u
#define REDDO2D_METRICS_KEYS 13u
#define REDDO2D_METRICS_BEZIERS 14u
#define REDDO2D_METRICS_DEFORM_VERTICES 15u
#define REDDO2D_METRICS_COUNT 16u

// the vertices of a clip at most that the parts of a clip take
#define REDDO2D_METRICS_CLIP_VERTICES 768u

typedef struct Reddo2dMetricsCfg Reddo2dMetricsCfg;

// The metrics of `pose_read`, a pose of `skeleton_read` in the world, into the REDDO2D_METRICS_COUNT numbers at
// `counts_out`. `outlines_read` has the `outlines` outlines of the pose, and `places_read` their vertices, as
// reddo2d_bake_outlined gives them at the scale 1. The animation is `animation`, REDDO2D_NONE for none.
//
// `slots_read` has a bit for each `slot`, EMBED_NULL for none. The metrics from VISIBLE to AREA of these slots alone go
// into `picked_out`, which has the same room. The sort of the keys takes a cell from `owner` and gives it back. The
// answer is 1, or 0 where the pool gives no cell and the metrics of the animation stay 0
int reddo2d_metrics_counted(const Reddo2dMetricsCfg *args);

struct Reddo2dMetricsCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dPose *pose_read;
    const Reddo2dBakeOutline *outlines_read;
    unsigned int outlines;
    const float *places_read;
    unsigned int animation;
    const unsigned long long *slots_read;
    const CellOwner *owner;
    unsigned int *counts_out;
    unsigned int *picked_out;
};

typedef struct
{
    int (*counted)(const Reddo2dMetricsCfg *args);
} Reddo2dMetricsNs;
EMBED_TABLE_LAYOUT(Reddo2dMetricsNs, counted);
EMBED_TABLE_STORAGE Reddo2dMetricsNs reddo2d_metrics EMBED_UNUSED = {
    .counted = reddo2d_metrics_counted,
};

// A clip in convex parts. It holds its vertices, x and y of each, and their count. Then come the half edges of its
// parts. Each has the vertex where it starts and the next one of its part. `beside` is the edge that goes the other way
// there, REDDO2D_NONE for an edge of the clip. `parts` is the count of the parts, and `first` has a half edge of each
#define REDDO2D_METRICS_CLIP_EDGES (3u * REDDO2D_METRICS_CLIP_VERTICES)
typedef struct
{
    float places[2u * REDDO2D_METRICS_CLIP_VERTICES];
    unsigned int vertices;
    unsigned int from[REDDO2D_METRICS_CLIP_EDGES];
    unsigned int next[REDDO2D_METRICS_CLIP_EDGES];
    unsigned int beside[REDDO2D_METRICS_CLIP_EDGES];
    unsigned int edges;
    unsigned int first[REDDO2D_METRICS_CLIP_VERTICES];
    unsigned int parts;
} Reddo2dMetricsClip;

// The polygon of `vertices` vertices at `places` parted into convex polygons in `clip` (metrics_clip.c). A convex
// polygon gives one part. A polygon with fewer than three vertices or too many gives none
void metrics_clip_parted(Reddo2dMetricsClip *clip, const float *places, unsigned int vertices);
// 1 where the triangle with its corners at `corners`, x and y of each, is not whole inside one part of `clip`
int metrics_clip_cuts(const Reddo2dMetricsClip *clip, const float *corners);

#endif
