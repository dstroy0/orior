// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curves.h: the rows, the keys and the points of the curves of the Graph, made from an animation of the
// skeleton. Each call reads what its caller gives and holds no state. The editor adds the dots, the selection and the
// store of the curves (skeleton_curves.c)
#ifndef R2D_SKELETON_CURVES_H
#define R2D_SKELETON_CURVES_H
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/graph.h"
#include "skeleton_filter.h"

typedef struct R2dSkeletonCurvesCfg R2dSkeletonCurvesCfg;

// the rows, the keys and the points of the Graph at most
#define R2D_SKELETON_GRAPH_ROWS 256u
#define R2D_SKELETON_GRAPH_KEYS 4096u
#define R2D_SKELETON_GRAPH_POINTS 32768u

// A row of the Graph: its kind, one of REDDO2D_DOPESHEET_*, where a row of a timeline is one curve. Then 1 where its
// dot is on, else 0. Then the line of the statement of its record, or of the first key of its curve, from 1.
//
// A curve then holds its timeline, its place among the curves of its key, and the count of those curves. The place of
// its first point and the count of its points follow. Then come the place of its first key and the count of its keys.
// Then come the name that it shows, and the whole name of its record, empty for the overview. The same curve in the
// store of the Graph comes next: the place of its first point, and the count of its points, 0 for none. Then come the
// values of the curve at rest, in the units of its keys: the default of Spine, then the setup pose (skeleton.h).
//
// Last come its item, a place of the table of names, and the place of the attachment that it keys. Each is
// REDDO2D_NONE where the row has none. The line of the statement of the item follows (dopesheet_row.h). Then comes the
// type of its keys (skeleton_key_type.h). The place among the curves on show of its property ends the record.
// The row whose place is 0 shows the name of the property (skeleton_graph_row.h).
//
// A property with no curve, such as Attach, has one row with no key and no point. The row of an event and the row of
// the draw order are rows of a record with their timeline
typedef struct
{
    unsigned int kind;
    unsigned int shown;
    unsigned int line;
    unsigned int timeline;
    unsigned int value;
    unsigned int curves;
    unsigned int first_point;
    unsigned int points;
    unsigned int first_key;
    unsigned int keys;
    char name[REDDO2D_CHAIN_BYTES];
    char record[REDDO2D_CHAIN_BYTES];
    unsigned int stored_first;
    unsigned int stored_points;
    float rest[2];
    unsigned int target;
    unsigned int attachment;
    unsigned int item;
    unsigned int type;
    unsigned int part;
} R2dSkeletonGraphRow;

// a point of a curve of the Graph: its frame and its value
typedef struct
{
    float frame;
    float value;
} R2dSkeletonGraphPoint;

// A key of a curve of the Graph: its frame, its value, and the line of its statement from 1. Then 1 where the selection
// holds it, and 1 where it has the handles of a bezier. Then come the frame and the value of the handle out of the
// key, then those of the handle into the next key. Then comes the curve of the key, REDDO2D_CURVE_*. Last come the
// states of its handles, automatic and separate
typedef struct
{
    float frame;
    float value;
    unsigned int line;
    unsigned int selected;
    unsigned int handled;
    float handles[4];
    unsigned int curve;
    unsigned int automatic;
    unsigned int separate;
} R2dSkeletonGraphKey;

// the counts of the rows, the keys and the points that a call made, and the count of the rows of a record among them
typedef struct
{
    unsigned int rows;
    unsigned int keys;
    unsigned int points;
    unsigned int records;
} R2dSkeletonCurvesCount;

// The overview, each bone of `places`, and each curve under it that `filter` shows, from the animation
// `animation` of `skeleton_read`. The events and the draw order with keys come last. The rows go into the tables
// `rows_out`, `keys_out` and `points_out`, at the frames of the skeleton. A full table keeps what fits. The counts are
// 0 where the pool of `owner` gives no cell
R2dSkeletonCurvesCount r2d_skeleton_curves_made(const R2dSkeletonCurvesCfg *args);
// the same for each bone of the skeleton, in place of `places`
R2dSkeletonCurvesCount r2d_skeleton_curves_traced(const R2dSkeletonCurvesCfg *args);

struct R2dSkeletonCurvesCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    // The bones that show their curves, each a REDDO2D_SKELETON_PLACE, sorted, and their count. Then the place of
    // each bone in the order of the rows, EMBED_NULL for the order of the bones (dopesheet.h)
    const unsigned int *places;
    unsigned int places_count;
    const unsigned int *ranks_read;
    R2dSkeletonFilter filter;
    // 1 where the Dopesheet keeps the key `key`, EMBED_NULL to keep each key. `kept_context` goes to it first
    // (dopesheet.h)
    int (*key_kept)(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
    const void *kept_context;
    // the most rows and keys of the Dopesheet that the curves come from
    unsigned int sheet_rows;
    unsigned int sheet_keys;
    // R2D_SKELETON_GRAPH_ROWS rows, R2D_SKELETON_GRAPH_KEYS keys and R2D_SKELETON_GRAPH_POINTS points
    R2dSkeletonGraphRow *rows_out;
    R2dSkeletonGraphKey *keys_out;
    R2dSkeletonGraphPoint *points_out;
    const CellOwner *owner;
};

typedef struct
{
    R2dSkeletonCurvesCount (*made)(const R2dSkeletonCurvesCfg *args);
    R2dSkeletonCurvesCount (*traced)(const R2dSkeletonCurvesCfg *args);
} R2dSkeletonCurvesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonCurvesNs, made, traced);
EMBED_TABLE_STORAGE R2dSkeletonCurvesNs r2d_skeleton_curves EMBED_UNUSED = {
    .made = r2d_skeleton_curves_made,
    .traced = r2d_skeleton_curves_traced,
};

#endif
