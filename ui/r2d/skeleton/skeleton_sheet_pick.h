// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_pick.h: the selection of the keys of the Dopesheet, as Spine does it. A selection is the lines of the
// statements of its keys. The calls hold no state (skeleton_sheet_pick.c)
#ifndef R2D_SKELETON_SHEET_PICK_H
#define R2D_SKELETON_SHEET_PICK_H
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/box_select.h"
#include "skeleton_sheet_row.h"

typedef struct R2dSkeletonSheetPickCfg R2dSkeletonSheetPickCfg;

// the row of the `count` rows at `rows_read` that has the key `at`, REDDO2D_NONE for none
unsigned int r2d_skeleton_sheet_pick_row(const R2dSkeletonSheetPickCfg *args);
// The lines of the keys of the row of the key `at` at its frame into `lines_out`, sorted, with their count as the
// answer. A press on a key of the overview or of a record takes the keys under it
unsigned int r2d_skeleton_sheet_pick_under(const R2dSkeletonSheetPickCfg *args);
// The `under` sorted lines at `under_read` chosen in the selection `lines_out` of `picked` lines. `held` is 1 where the
// selection has the pressed key. With `adds` at 1, the lines leave a selection that has the key, and join one that does
// not. Without `adds`, a key outside the selection makes them the whole selection. The answer is the new count
unsigned int r2d_skeleton_sheet_pick_chosen(const R2dSkeletonSheetPickCfg *args);
// The lines of each key of the row `at` into `lines_out`, with their count as the answer. For no row, and for a row
// with each key in the selection, they are the lines of each of the `key_count` keys
unsigned int r2d_skeleton_sheet_pick_all(const R2dSkeletonSheetPickCfg *args);
// The lines of each key inside the box `box` of frames and rows into `lines_out`, with the `under` sorted lines at
// `under_read` that the box began with. The first and the last frame of the keys inside go into `ends_out`, the first
// past the last for no key. The answer is the count of the lines
unsigned int r2d_skeleton_sheet_pick_swept(const R2dSkeletonSheetPickCfg *args);

struct R2dSkeletonSheetPickCfg
{
    const R2dSkeletonSheetRow *rows_read;
    unsigned int count;
    const R2dSkeletonSheetKey *keys_read;
    unsigned int key_count;
    unsigned int at;
    const unsigned int *under_read;
    unsigned int under;
    unsigned int picked;
    int adds;
    int held;
    Reddo2dSelectBox box;
    unsigned int *lines_out;
    float *ends_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*row)(const R2dSkeletonSheetPickCfg *args);
    unsigned int (*under)(const R2dSkeletonSheetPickCfg *args);
    unsigned int (*chosen)(const R2dSkeletonSheetPickCfg *args);
    unsigned int (*all)(const R2dSkeletonSheetPickCfg *args);
    unsigned int (*swept)(const R2dSkeletonSheetPickCfg *args);
} R2dSkeletonSheetPickNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSheetPickNs, row, under, chosen, all, swept);
EMBED_TABLE_STORAGE R2dSkeletonSheetPickNs r2d_skeleton_sheet_pick EMBED_UNUSED = {
    .row = r2d_skeleton_sheet_pick_row,
    .under = r2d_skeleton_sheet_pick_under,
    .chosen = r2d_skeleton_sheet_pick_chosen,
    .all = r2d_skeleton_sheet_pick_all,
    .swept = r2d_skeleton_sheet_pick_swept,
};

#endif
