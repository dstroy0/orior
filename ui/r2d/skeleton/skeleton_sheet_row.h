// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_row.h: the rows and the keys of the Dopesheet as the view shows them. The calls hold no state
// (skeleton_sheet_row.c)
#ifndef R2D_SKELETON_SHEET_ROW_H
#define R2D_SKELETON_SHEET_ROW_H
#include "skeleton_sheet_key.h"

typedef struct R2dSkeletonSheetRowCfg R2dSkeletonSheetRowCfg;

// A row of the Dopesheet: its kind, one of REDDO2D_DOPESHEET_*. Then come 1 for a row that can expand or else 0, 1 for
// an expanded row or else 0, and the line of its statement from 1.
//
// Then the place of its first key in the keys of the Dopesheet, and the count of its keys. Then come its item, a place
// of the table of names, and its timeline, each REDDO2D_NONE where the row has none. Next is the line of the statement
// of its item, 0 for the draw order. The type of its keys follows (skeleton_key_type.h). Last come the name that it
// shows, and the whole name of its item, empty for the overview
typedef struct
{
    unsigned int kind;
    unsigned int expands;
    unsigned int expanded;
    unsigned int line;
    unsigned int first;
    unsigned int keys;
    unsigned int target;
    unsigned int timeline;
    unsigned int item;
    unsigned int type;
    char name[REDDO2D_CHAIN_BYTES];
    char record[REDDO2D_CHAIN_BYTES];
} R2dSkeletonSheetRow;

// The `count` rows at `rows_read` of the animation `animation` of `skeleton_read` into `rows_out`, with the names that
// each one shows
void r2d_skeleton_sheet_row_made(const R2dSkeletonSheetRowCfg *args);
// The `count` keys at `keys_read` of `skeleton_read` into `keys_out`. The `lines` sorted lines at `lines_read` are
// those of the selected keys
void r2d_skeleton_sheet_row_keyed(const R2dSkeletonSheetRowCfg *args);
// The lines between the keys at `keys_out` of each of the `count` rows at `rows_read`, whose keys are at `keys_read`. A
// line shows only between keys of a timeline whose values change (dopesheet.h)
void r2d_skeleton_sheet_row_joined(const R2dSkeletonSheetRowCfg *args);

struct R2dSkeletonSheetRowCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    const Reddo2dDopesheetRow *rows_read;
    const Reddo2dDopesheetKey *keys_read;
    unsigned int count;
    const unsigned int *lines_read;
    unsigned int lines;
    R2dSkeletonSheetRow *rows_out;
    R2dSkeletonSheetKey *keys_out;
};

typedef struct
{
    void (*made)(const R2dSkeletonSheetRowCfg *args);
    void (*keyed)(const R2dSkeletonSheetRowCfg *args);
    void (*joined)(const R2dSkeletonSheetRowCfg *args);
} R2dSkeletonSheetRowNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSheetRowNs, made, keyed, joined);
EMBED_TABLE_STORAGE R2dSkeletonSheetRowNs r2d_skeleton_sheet_row EMBED_UNUSED = {
    .made = r2d_skeleton_sheet_row_made,
    .keyed = r2d_skeleton_sheet_row_keyed,
    .joined = r2d_skeleton_sheet_row_joined,
};

#endif
