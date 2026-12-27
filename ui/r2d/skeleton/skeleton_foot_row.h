// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_foot_row.h: the rows of the view at the foot of the skeleton editor, the Dopesheet or the Graph. Each call
// reads the rows of the one that its caller gives and holds no state (skeleton_foot_row.c)
#ifndef R2D_SKELETON_FOOT_ROW_H
#define R2D_SKELETON_FOOT_ROW_H
#include "skeleton_curves.h"
#include "skeleton_sheet_row.h"

typedef struct R2dSkeletonFootRowCfg R2dSkeletonFootRowCfg;

// The bones of the rows in their order, and the first row of each. A curve of the Graph with no name has no row. The
// start after the last one is the row after the last bone. `first` is the first row on show
typedef struct
{
    unsigned int count;
    unsigned int nodes[REDDO2D_BONES];
    unsigned int starts[REDDO2D_BONES + 1u];
    unsigned int first;
} R2dSkeletonFootBones;

// Each call reads the `count` rows at `graph_read`, or those at `sheet_read` where `graph_read` is EMBED_NULL
//
// the bones of the rows, where the row `first` is the first one on show
R2dSkeletonFootBones r2d_skeleton_foot_row_bones(const R2dSkeletonFootRowCfg *args);
// A bit into the REDDO2D_BONES bits at `bits_out` for each bone with a row. The answer is the line of the statement of
// the first bone. Rows with no bone give that of the first record, and 0 for no record
unsigned int r2d_skeleton_foot_row_picked(const R2dSkeletonFootRowCfg *args);
// The lines of the keys of the rows into `lines_out`, at most `room`, with their count as the answer. The rows of the
// Graph are the curves with their dots on, and a property with no curve gives its own line. The overview of the
// Dopesheet gives none. `graph_keys` and `sheet_keys` have the keys of the rows
unsigned int r2d_skeleton_foot_row_lines(const R2dSkeletonFootRowCfg *args);

struct R2dSkeletonFootRowCfg
{
    const R2dSkeletonGraphRow *graph_read;
    const R2dSkeletonSheetRow *sheet_read;
    unsigned int count;
    unsigned int first;
    const R2dSkeletonGraphKey *graph_keys;
    const R2dSkeletonSheetKey *sheet_keys;
    unsigned long long *bits_out;
    unsigned int *lines_out;
    unsigned int room;
};

typedef struct
{
    R2dSkeletonFootBones (*bones)(const R2dSkeletonFootRowCfg *args);
    unsigned int (*picked)(const R2dSkeletonFootRowCfg *args);
    unsigned int (*lines)(const R2dSkeletonFootRowCfg *args);
} R2dSkeletonFootRowNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFootRowNs, bones, picked, lines);
EMBED_TABLE_STORAGE R2dSkeletonFootRowNs r2d_skeleton_foot_row EMBED_UNUSED = {
    .bones = r2d_skeleton_foot_row_bones,
    .picked = r2d_skeleton_foot_row_picked,
    .lines = r2d_skeleton_foot_row_lines,
};

#endif
