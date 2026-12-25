// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_drawn_row.h: the rows under Draw Order in the tree. The `slot` in front stands first, and a folder has the
// slots under it. Each call reads the rows that its caller gives and holds no state (skeleton_drawn_row.c)
#ifndef R2D_SKELETON_DRAWN_ROW_H
#define R2D_SKELETON_DRAWN_ROW_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonDrawnRowCfg R2dSkeletonDrawnRowCfg;

// The slots of a row under Draw Order: the place of the first one from the front, and their count
typedef struct
{
    unsigned int from;
    unsigned int count;
} R2dSkeletonDrawnRun;

// Each call reads the `count` rows `rows_read` of the tree, with the row of Draw Order at `first`
//
// the row after the last row of Draw Order
unsigned int r2d_skeleton_drawn_row_end(const R2dSkeletonDrawnRowCfg *args);
// the count of the slots under Draw Order before the row `row`
unsigned int r2d_skeleton_drawn_row_before(const R2dSkeletonDrawnRowCfg *args);
// the row of the `slot` at the place `place` from the front, or the count of the rows for none
unsigned int r2d_skeleton_drawn_row_at(const R2dSkeletonDrawnRowCfg *args);
// the slots of the row `row`: itself for a `slot`, and each one of a folder
R2dSkeletonDrawnRun r2d_skeleton_drawn_row_run(const R2dSkeletonDrawnRowCfg *args);
// The rows `rows` of `slots` slots with no folder put into the order `order_read`, the `slot` at each place from the
// back. `places` has the `slot` of each row, and it goes with the rows
void r2d_skeleton_drawn_row_ordered(const R2dSkeletonDrawnRowCfg *args);

struct R2dSkeletonDrawnRowCfg
{
    const R2dSkeletonTreeRow *rows_read;
    unsigned int count;
    unsigned int first;
    unsigned int row;
    unsigned int place;
    R2dSkeletonTreeRow *rows;
    unsigned int *places;
    unsigned int slots;
    const unsigned int *order_read;
};

typedef struct
{
    unsigned int (*end)(const R2dSkeletonDrawnRowCfg *args);
    unsigned int (*before)(const R2dSkeletonDrawnRowCfg *args);
    unsigned int (*at)(const R2dSkeletonDrawnRowCfg *args);
    R2dSkeletonDrawnRun (*run)(const R2dSkeletonDrawnRowCfg *args);
    void (*ordered)(const R2dSkeletonDrawnRowCfg *args);
} R2dSkeletonDrawnRowNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDrawnRowNs, end, before, at, run, ordered);
EMBED_TABLE_STORAGE R2dSkeletonDrawnRowNs r2d_skeleton_drawn_row EMBED_UNUSED = {
    .end = r2d_skeleton_drawn_row_end,
    .before = r2d_skeleton_drawn_row_before,
    .at = r2d_skeleton_drawn_row_at,
    .run = r2d_skeleton_drawn_row_run,
    .ordered = r2d_skeleton_drawn_row_ordered,
};

#endif
