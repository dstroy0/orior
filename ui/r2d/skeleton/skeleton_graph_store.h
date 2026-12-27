// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_graph_store.h: the curves that Store of the Graph keeps, and the search of a kept curve. The calls hold no
// state (skeleton_graph_store.c)
#ifndef R2D_SKELETON_GRAPH_STORE_H
#define R2D_SKELETON_GRAPH_STORE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"
#include "skeleton_curves.h"

// The curves of a store: the row of each curve, sorted by the name of its record, its timeline and its curve, with
// their count. Then the keys and the points of a trace of each curve
typedef struct
{
    R2dSkeletonGraphRow rows[R2D_SKELETON_GRAPH_ROWS];
    unsigned int count;
    R2dSkeletonGraphKey keys[R2D_SKELETON_GRAPH_KEYS];
    R2dSkeletonGraphPoint points[R2D_SKELETON_GRAPH_POINTS];
} R2dSkeletonGraphCurves;

typedef struct R2dSkeletonGraphStoreCfg R2dSkeletonGraphStoreCfg;

// The first `rows_count` rows of `curves` made its sorted curves. A row that is no curve goes. The sort takes its room
// from `owner`, and with no room the curves are none
void r2d_skeleton_graph_store_sorted(const R2dSkeletonGraphStoreCfg *args);
// Each of the `rows_count` rows at `rows` given the points of the same curve of `curves_read`, EMBED_NULL for no store.
// A row with no kept curve has 0 points
void r2d_skeleton_graph_store_matched(const R2dSkeletonGraphStoreCfg *args);
// The value of the kept curve of `row` at the frame `frame`, on the line between the two points of `curves_read` around
// it. It is `value` where the store has no point of the curve, or where `curves_read` is EMBED_NULL
float r2d_skeleton_graph_store_value(const R2dSkeletonGraphStoreCfg *args);

struct R2dSkeletonGraphStoreCfg
{
    R2dSkeletonGraphCurves *curves;
    const R2dSkeletonGraphCurves *curves_read;
    R2dSkeletonGraphRow *rows;
    unsigned int rows_count;
    const R2dSkeletonGraphRow *row;
    float frame;
    float value;
    const CellOwner *owner;
};

typedef struct
{
    void (*sorted)(const R2dSkeletonGraphStoreCfg *args);
    void (*matched)(const R2dSkeletonGraphStoreCfg *args);
    float (*value)(const R2dSkeletonGraphStoreCfg *args);
} R2dSkeletonGraphStoreNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGraphStoreNs, sorted, matched, value);
EMBED_TABLE_STORAGE R2dSkeletonGraphStoreNs r2d_skeleton_graph_store EMBED_UNUSED = {
    .sorted = r2d_skeleton_graph_store_sorted,
    .matched = r2d_skeleton_graph_store_matched,
    .value = r2d_skeleton_graph_store_value,
};

#endif
