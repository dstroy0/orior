// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// undo_steps.h: the steps of undo and redo of a text (undo_steps.c). An edit is a span of the text, the text that it
// put in and the text that it took out. A step has one edit or more, and one undo takes the step back whole. The caller
// makes each write into its text, and these calls know the edits alone.
//
// The record of a step starts with an UndoStep, and the caller can put its own members after it. The caller holds the
// UndoSteps, and one thread at a time calls with it
#ifndef UNDO_STEPS_H
#define UNDO_STEPS_H
#include "document.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct UndoStepsCfg UndoStepsCfg;
typedef struct UndoWriteCfg UndoWriteCfg;
typedef struct UndoMovedCfg UndoMovedCfg;

// the most steps, past which the oldest goes, and the most edits that one step takes by time
#define UNDO_STEPS_MOST 4096u
#define UNDO_STEP_EDITS 256u
// the most 8-byte words of the record of a step, with the members of the caller
#define UNDO_RECORD_WORDS 32u

// The types of an edit that these calls read. An edit of UNDO_ALONE joins no step. UNDO_DRAG is the first write of a
// drag and begins a step. UNDO_DRAGGED is each later write and joins that step, with no bound of time or of count.
//
// Each other type is the caller's. An edit of one joins the last step where that step has the same type and its last
// edit came inside `join_ms`
#define UNDO_ALONE 0u
#define UNDO_DRAG 6u
#define UNDO_DRAGGED 7u

// The answers of a call. UNDO_NONE is an undo or a redo with no step to go to. For UNDO_NO_STEP and UNDO_NO_EDIT the
// pool does not meet the cell of the steps or of the edit. For UNDO_REFUSED the caller's write refused
#define UNDO_DONE 0u
#define UNDO_NONE 1u
#define UNDO_NO_STEP 2u
#define UNDO_NO_EDIT 3u
#define UNDO_REFUSED 4u

// A step: its first and last edits, how many, the type of edit that it has and the time of its last write
typedef struct
{
    const CarcerMovableEntry *first;
    const CarcerMovableEntry *last;
    unsigned int edits;
    unsigned int type;
    unsigned long long at_ms;
} UndoStep;

// The steps, in a movable cell of their own. Then their count, the count that the cell has room for, and the count of
// the done steps. The steps past those are the undone steps. Then the last edit at the last save, EMBED_NULL for the
// text as it opened, and whether that point went. The same two follow for a save that goes on.
//
// Then the bytes of a record and the owner of the cells. Last come two calls for the caller's members of a
// record, EMBED_NULL for none. One gives them back as their step goes, and one moves their places (undo_steps_moved)
typedef struct
{
    const CarcerMovableEntry *step;
    unsigned int steps;
    unsigned int steps_capacity;
    unsigned int done;
    const CarcerMovableEntry *save_point;
    int save_point_lost;
    const CarcerMovableEntry *saving_point;
    int saving_point_lost;
    unsigned int record;
    const CellOwner *owner;
    void (*released)(const void *record);
    void (*moved)(const UndoMovedCfg *args);
} UndoSteps;

// one write of an undo or a redo: `length` bytes of `text`, with a zero after them, over the span from `from` to `to`
struct UndoWriteCfg
{
    Position from;
    Position to;
    const char *text;
    unsigned long long length;
    void *context;
};

// A step whose lines moved. Each place of the caller's in `record` moves by `lines` where its line is `before` or more,
// for a place before the step. For a place after the step that line is `after`
struct UndoMovedCfg
{
    void *record;
    unsigned long long before;
    unsigned long long after;
    unsigned long long lines;
};

// the steps made empty, with records of `size` bytes, no more than UNDO_RECORD_WORDS words
void undo_steps_begin(const UndoStepsCfg *args);
// every step given back, and the cell of the steps
void undo_steps_end(const UndoStepsCfg *args);
// the steps from `at` on given back
void undo_steps_cut(const UndoStepsCfg *args);
// the record of the step `at` read into `record`, or written from `record_read`
void undo_step_read(const UndoStepsCfg *args);
void undo_step_write(const UndoStepsCfg *args);
// An edit of the text, added after the done steps, with the undone steps gone. The span from `from` to `to` went
// out with `taken`, and `put` came in, up to `end`. The edit joins the last step where `joins` is 1 or its type joins
// it, and `joined_out` tells which. The record of the step goes into `record`, with the caller's members zero in a new
// step. An answer of UNDO_*
//
// Where `under` is 1, the edit is a step of its own, and the undone steps stay after it
unsigned int undo_edit_added(const UndoStepsCfg *args);
// The undone steps moved past a change of the text before them. The change took the lines from `from` to before `to`
// and put others there, and each line after them moved by `lines`. A move up is a `lines` that wraps. 1, or 0 where an
// edit reaches the lines of the change. The steps move only where `moves` is 1. The place of the change after the last
// step goes into `from_out` and `to_out`
int undo_steps_moved(const UndoStepsCfg *args);
// The last step done undone, its edits given to `write` from the last to the first. For redo, the first step undone,
// from the first to the last. `write` gives 1, or 0 to refuse, and then the step stays where it was. The record of the
// step goes into `record`. An answer of UNDO_*
unsigned int undo_step_undone(const UndoStepsCfg *args);
unsigned int undo_step_redone(const UndoStepsCfg *args);
// the last edit done, EMBED_NULL where none is, which names the state of the text
const CarcerMovableEntry *undo_steps_point(const UndoSteps *steps);
// the text saved as it is, and whether it changed since
void undo_steps_saved(const UndoStepsCfg *args);
int undo_steps_changed(const UndoSteps *steps);

struct UndoStepsCfg
{
    UndoSteps *steps;
    unsigned int size;
    const CellOwner *owner;
    void (*released)(const void *record);
    void (*moved)(const UndoMovedCfg *args);
    unsigned int at;
    void *record;
    const void *record_read;
    Position from;
    Position to;
    Position end;
    const char *put;
    unsigned long long put_length;
    const char *taken;
    unsigned long long taken_length;
    unsigned int type;
    int joins;
    int under;
    int moves;
    unsigned long long lines;
    unsigned long long *from_out;
    unsigned long long *to_out;
    unsigned long long now_ms;
    unsigned long long join_ms;
    int *joined_out;
    int (*write)(const UndoWriteCfg *args);
    void *context;
};

typedef struct
{
    void (*begin)(const UndoStepsCfg *args);
    void (*end)(const UndoStepsCfg *args);
    void (*cut)(const UndoStepsCfg *args);
    void (*read)(const UndoStepsCfg *args);
    void (*write)(const UndoStepsCfg *args);
    unsigned int (*added)(const UndoStepsCfg *args);
    int (*moved)(const UndoStepsCfg *args);
    unsigned int (*undone)(const UndoStepsCfg *args);
    unsigned int (*redone)(const UndoStepsCfg *args);
    void (*saved)(const UndoStepsCfg *args);
} UndoStepsNs;
EMBED_TABLE_LAYOUT(UndoStepsNs, begin, end, cut, read, write, added, moved, undone, redone, saved);
EMBED_TABLE_STORAGE UndoStepsNs undo_steps EMBED_UNUSED = {
    .begin = undo_steps_begin,
    .end = undo_steps_end,
    .cut = undo_steps_cut,
    .read = undo_step_read,
    .write = undo_step_write,
    .added = undo_edit_added,
    .moved = undo_steps_moved,
    .undone = undo_step_undone,
    .redone = undo_step_redone,
    .saved = undo_steps_saved,
};

#endif
