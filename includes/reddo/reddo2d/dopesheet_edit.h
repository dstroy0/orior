// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit.h: an edit of the keys of an animation, in its skeleton and in its text. The edit holds the lines that
// change and the records of the keys near them, before and after. No other line of the text goes into it, and no read
// of another key comes (dopesheet_edit.c, dopesheet_edit_put.c)
//
// A drag makes each edit from the skeleton as it was at the press. The edit before it goes back first, and thus a key
// that the drag passes keeps its curve and its place
#ifndef REDDO2D_DOPESHEET_EDIT_H
#define REDDO2D_DOPESHEET_EDIT_H
#include "../../platform/platform_pool.h"
#include "dopesheet.h"
#include "embed_dispatch_layout.h"

typedef struct Reddo2dDopesheetEditCfg Reddo2dDopesheetEditCfg;

// A run of lines that changes. `line` is its first line from 1 in the text before the edit. `out` lines go out there
// and `in` lines come in. Then come the place and the bytes of the lines that go out, in the text of the edit. Those of
// the lines that come in follow. Each line there has its line end
typedef struct
{
    unsigned int line;
    unsigned int out;
    unsigned int in;
    unsigned int from;
    unsigned int bytes;
    unsigned int to;
    unsigned int put;
} Reddo2dDopesheetRun;

// A run of the table of keys that changes. `out` records from `place` go out there and `in` records come in. `from` is
// the place in the keys of the edit of the records that go out, and those that come in follow
typedef struct
{
    unsigned int place;
    unsigned int out;
    unsigned int in;
    unsigned int from;
} Reddo2dDopesheetSegment;

// a `time` whose curve changes: its kept time, and its curve and its bezier before the edit and after it
typedef struct
{
    long long tick;
    unsigned int curve[2];
    float bezier[2][4];
} Reddo2dDopesheetTurn;

// An edit: its runs, its segments, the records of the segments, its turns, and its text. Then come the numbers and the
// strings of the new keys, which go after those of the skeleton. Then come the animation, the place of its first key
// before the edit, and 1 once a make gave the edit. Each table is on the movable tier, since an edit of a drag outlasts
// the call that makes it.
//
// Last come the line and the kept time of the last `time` that a make found, 0 for none. The next make of the same drag
// starts its walk of the text there
typedef struct
{
    PlatformArray runs;
    PlatformArray segments;
    PlatformArray keys;
    PlatformArray turns;
    PlatformText text;
    PlatformArray numbers;
    PlatformText strings;
    unsigned int animation;
    unsigned int first_key;
    int made;
    unsigned int near_line;
    long long near_tick;
} Reddo2dDopesheetEdit;

// the edit begun with no change, on cells of `owner`, before its first use
void reddo2d_dopesheet_edit_begun(const Reddo2dDopesheetEditCfg *args);
// the cells of the edit given back
void reddo2d_dopesheet_edit_ended(const Reddo2dDopesheetEditCfg *args);
// The edit `edit` made from `skeleton_read`, which stands for the text that `lines` reads with `context`. The keys at
// the `places_count` places of `places_read`, in their order, are keys of the animation `animation`. `write` moves
// them, scales them or deletes them, as the write of dopesheet.h does with `shift`, `pivot`, `factor` and `shape`.
//
// Each of the `fresh_count` keys at `fresh_read` goes in as a new key at its time plus `shift`. They lie in the order
// of their lines at `fresh_text`, one statement for each, and no key at `places_read` moves then. A new key with the
// line of a statement goes among the keys of its new time as that statement would. With REDDO2D_NONE it goes after
// them. With `own` 1, for a paste, a new key keeps its curve where the `time` that it goes under has another one. An
// event key then takes the place of a key of its event at its time.
//
// With `replaces` 1 the keys at `places_read` go out, whatever the write, and the new keys come for them. A new key
// with the line of a key that goes stays at that line where its time stays.
//
// With `follows` 1 the handles of a bezier follow a new value of a key, as in Spine 4.3, and the curve keeps its shape.
// The handles of a step scale with its rise. The two handles of the key stay in one line, and they go level where the
// key passes the value of a key beside it.
//
// A key that comes onto another key of its timeline takes its place, as in Spine. The line of the statement of each
// named key after the edit goes into `lines_out`, then that of each new key. A key that the edit deletes has
// REDDO2D_NONE.
//
// The answer is 1. It is 0 where a cell or a read fails, and for a text with two times that a write keeps as one
int reddo2d_dopesheet_edit_made(const Reddo2dDopesheetEditCfg *args);
// The keys at `places_read` read from the text that `lines` reads, for a make that puts them in as new keys. They go
// into `fresh_out` as elements of Reddo2dDopesheetEntry, in the order of the text, and their lines after the bytes of
// `text_out`. Each keeps the line of its statement, and stands selected.
//
// With `timelines` 1 each other key of the timelines of those keys comes too, and does not stand selected. `places_out`
// takes the place of each key in the table of keys, where it is not EMBED_NULL. 1, or 0 where a cell or a read fails
int reddo2d_dopesheet_edit_taken(const Reddo2dDopesheetEditCfg *args);
// The edit `edit_read` put into `skeleton`. With `back` 1 the edit goes out of the skeleton again. The answer is 1. It
// is 0 where a cell fails or a table of the skeleton has no room, and the skeleton is then as it was
int reddo2d_dopesheet_edit_applied(const Reddo2dDopesheetEditCfg *args);
// The change of a text with the edit `edit_before` in it to that text with `edit_read` in its place. Its runs go into
// `net`, with their lines in the text as it is now. A run whose lines stay the same does not go into it. 1, or 0 where
// a cell fails
int reddo2d_dopesheet_edit_netted(const Reddo2dDopesheetEditCfg *args);
// The line `line` of the text before the edit `edit_read`, found in the text with the edit in it. Where the edit took
// the line out, it goes onto `out` with no line end, and the answer is 0. Else the answer is its line now. An edit
// before its make leaves each line where it is
unsigned int reddo2d_dopesheet_edit_before(const Reddo2dDopesheetEditCfg *args);

struct Reddo2dDopesheetEditCfg
{
    Reddo2dDopesheetEdit *edit;
    const Reddo2dDopesheetEdit *edit_read;
    const Reddo2dDopesheetEdit *edit_before;
    Reddo2dDopesheetEdit *net;
    const CellOwner *owner;
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dSkeleton *skeleton;
    unsigned int animation;
    const unsigned int *places_read;
    unsigned int places_count;
    unsigned int *lines_out;
    const Reddo2dDopesheetEntry *fresh_read;
    unsigned int fresh_count;
    const char *fresh_text;
    unsigned int fresh_length;
    int own;
    int replaces;
    int timelines;
    PlatformArray *fresh_out;
    PlatformArray *places_out;
    PlatformText *text_out;
    unsigned int write;
    double shift;
    double pivot;
    double factor;
    unsigned int shape;
    int follows;
    int (*lines)(const Reddo2dSkeletonLinesCfg *args);
    const void *context;
    int back;
    unsigned int line;
    VerbaLinea *out;
};

typedef struct
{
    void (*begun)(const Reddo2dDopesheetEditCfg *args);
    void (*ended)(const Reddo2dDopesheetEditCfg *args);
    int (*made)(const Reddo2dDopesheetEditCfg *args);
    int (*taken)(const Reddo2dDopesheetEditCfg *args);
    int (*applied)(const Reddo2dDopesheetEditCfg *args);
    int (*netted)(const Reddo2dDopesheetEditCfg *args);
    unsigned int (*before)(const Reddo2dDopesheetEditCfg *args);
} Reddo2dDopesheetEditNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetEditNs, begun, ended, made, taken, applied, netted, before);
EMBED_TABLE_STORAGE Reddo2dDopesheetEditNs reddo2d_dopesheet_edit EMBED_UNUSED = {
    .begun = reddo2d_dopesheet_edit_begun,
    .ended = reddo2d_dopesheet_edit_ended,
    .made = reddo2d_dopesheet_edit_made,
    .taken = reddo2d_dopesheet_edit_taken,
    .applied = reddo2d_dopesheet_edit_applied,
    .netted = reddo2d_dopesheet_edit_netted,
    .before = reddo2d_dopesheet_edit_before,
};

// What the edit adds to the lines before a line. `at` is the first line after a run, and `lines` is the sum of each run
// up to it. It wraps below 0 as unsigned, and a sum with a line wraps back. The sources of the edit alone use this and
// the calls below (dopesheet_edit_put.c)
typedef struct
{
    unsigned int at;
    unsigned int lines;
} DopesheetShift;

// the last of the `count` shifts that is at or before the line `line`, and no shift where none is
DopesheetShift dopesheet_shift_found(const DopesheetShift *shifts, unsigned int count, unsigned int line);
// each line of a record of `skeleton` but those of the keys moved by the `count` shifts at `shifts`
void dopesheet_lines_shifted(Reddo2dSkeleton *skeleton, const DopesheetShift *shifts, unsigned int count);
// the turn of the kept time `tick` among the `count` turns, in the order of their times. EMBED_NULL where none is
const Reddo2dDopesheetTurn *dopesheet_turn_found(const Reddo2dDopesheetTurn *turns, unsigned int count, long long tick);
// a temporary cell of `owner` with a copy of each element of `array`, EMBED_NULL where the pool has no room
void *dopesheet_array_copied(const PlatformArray *array, const CellOwner *owner);

#endif
