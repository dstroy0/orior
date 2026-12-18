// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet.h: the Dopesheet of an animation as Spine shows it, made from a skeleton that the read gives (skeleton.h).
//
// The first row is the overview of the animation, with each of its keys. A row follows for each bone, `slot`,
// constraint and event with keys, in the order of their tables. The row of a record shows each key of its timelines.
// An expanded record has a row of each of its timelines after it, with the keys of that timeline.
//
// A key stands at its frame: its time at the fps of the skeleton, rounded. It keeps the place of its record in the
// table of keys, its curve to the next key of its timeline, and its line
#ifndef REDDO2D_DOPESHEET_H
#define REDDO2D_DOPESHEET_H
#include "skeleton.h"

// the kinds of a row of the Dopesheet: the overview, a record, and a timeline of a record
#define REDDO2D_DOPESHEET_OVERVIEW 0u
#define REDDO2D_DOPESHEET_RECORD 1u
#define REDDO2D_DOPESHEET_TIMELINE 2u

typedef struct Reddo2dDopesheetCfg Reddo2dDopesheetCfg;

// A key of a row: its frame, the place of its record in the table of keys, its curve, and the line of its statement
typedef struct
{
    unsigned int frame;
    unsigned int key;
    unsigned int curve;
    unsigned int line;
} Reddo2dDopesheetKey;

// A row: its kind, and the place of its record in the form of the table of names, REDDO2D_NONE for the overview. Then
// its timeline, REDDO2D_NONE but for a row of a timeline. Then the place of its first key and the count of its keys.
// Last come its line, and 1 for an expanded record or else 0. The line is that of the record, of the animation for the
// overview, and of the first key for a timeline
typedef struct
{
    unsigned int kind;
    unsigned int target;
    unsigned int timeline;
    unsigned int first;
    unsigned int keys;
    unsigned int line;
    unsigned int expanded;
} Reddo2dDopesheetRow;

// The rows of the Dopesheet of the animation `animation` of `skeleton_read` into `rows_out`, at most `rows_room`, and
// their keys into `keys_out`, at most `keys_room`. Each record whose place is in the `expansions` places at
// `expanded`, in their order, expands. The counts go to `rows_count_out` and `keys_count_out`. The sort takes a cell
// from `owner`, and gives it back.
//
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or REDDO2D_TABLE_FULL where the rows or the keys pass their room. A
// full table holds the rows and the keys that fit
unsigned int reddo2d_dopesheet_made(const Reddo2dDopesheetCfg *args);
// The name that the row `row` shows. It is the name of the animation, or the last link of a bone or a `slot`. Else it
// is the name of the record, or the verb of a timeline
const char *reddo2d_dopesheet_name(const Reddo2dDopesheetCfg *args);
// the whole name of the record of the row `row`, empty for the overview
const char *reddo2d_dopesheet_record(const Reddo2dDopesheetCfg *args);

struct Reddo2dDopesheetCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    const unsigned int *expanded;
    unsigned int expansions;
    Reddo2dDopesheetRow *rows_out;
    unsigned int rows_room;
    Reddo2dDopesheetKey *keys_out;
    unsigned int keys_room;
    unsigned int *rows_count_out;
    unsigned int *keys_count_out;
    const CellOwner *owner;
    const Reddo2dDopesheetRow *row;
};

typedef struct
{
    unsigned int (*made)(const Reddo2dDopesheetCfg *args);
    const char *(*name)(const Reddo2dDopesheetCfg *args);
    const char *(*record)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetNs, made, name, record);
EMBED_TABLE_STORAGE Reddo2dDopesheetNs reddo2d_dopesheet EMBED_UNUSED = {
    .made = reddo2d_dopesheet_made,
    .name = reddo2d_dopesheet_name,
    .record = reddo2d_dopesheet_record,
};

#endif
