// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_steps.h: the steps that undo and redo go back and forth through. An edit is bytes to this file: its head, which
// says where it goes, then what it put in and what it took out. The text editor keeps text in them, and r2d keeps the
// values of its records.
//
// An undo writes back what each edit of a step took out, from the last edit to the first. A redo writes what each edit
// put in, from the first to the last. The caller makes each write. An edit after an undo drops the steps undone.
//
// The calls take no lock and run no thread. The caller runs them inside a job of its own store (edit_steps.c)
#ifndef EDIT_STEPS_H
#define EDIT_STEPS_H
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct EditStepsCfg EditStepsCfg;

// The max steps, and the max edits that a step of one type joins
#define EDIT_STEPS_MOST 4096u
#define EDIT_STEPS_EDITS 256u
// The types of an edit that this file knows. An edit of EDIT_STEPS_ALONE is a step of its own. The first write of a
// drag begins a step, and each later write of the drag joins it with no bound. Each other type is a type of the caller
#define EDIT_STEPS_ALONE 0u
#define EDIT_STEPS_DRAG 6u
#define EDIT_STEPS_DRAGGED 7u
// the words of the state of the caller that a step keeps, as its cursor and its anchor are
#define EDIT_STEPS_STATE 4u
// the answers of `added`: no room for a step, the edit in its step, and no room for the edit
#define EDIT_STEPS_NO_STEP 0u
#define EDIT_STEPS_ADDED 1u
#define EDIT_STEPS_NO_EDIT 2u

// The steps of one text or one file. They grow and last longer than a call. Thus the table of the steps and the text of
// the bytes of their edits are on the movable tier. The table goes round at EDIT_STEPS_MOST steps, and `front` is the
// place of the oldest. `base` is the count of the bytes that went from the front of the text.
//
// `steps` is the count of the steps, and `done` the count that undo can take back. Each edit has a number from 1, and
// `numbers` is the last one given. A save point is the number of the last edit at the save, 0 for the file as it
// opened. A mark says that the steps no longer hold that edit. Then the same of a save that goes on.
//
// The text writes through a stage of its own. Thus the record stays at one place, and a record of zeros has no steps
typedef struct
{
    int begun;
    PlatformArray list;
    PlatformText bytes;
    unsigned long long base;
    unsigned long long numbers;
    unsigned int front;
    unsigned int steps;
    unsigned int done;
    unsigned long long save_point;
    int save_point_lost;
    unsigned long long saving_point;
    int saving_point_lost;
} EditSteps;

// A step: where the bytes of its edits begin, from the first byte of all edits, and how many they are. Then the
// numbers of its first and its last edit, their count, their type, and the time of its last write. Then the state of
// the caller before the step and after it. Last comes the place of more state of the caller among the bytes, and its
// size, 0 for none. Its two counts say how much of it is from before the step and from after it
typedef struct
{
    unsigned long long from;
    unsigned long long size;
    unsigned long long first;
    unsigned long long last;
    unsigned int edits;
    unsigned int type;
    unsigned long long at_ms;
    unsigned long long before[EDIT_STEPS_STATE];
    unsigned long long after[EDIT_STEPS_STATE];
    unsigned long long more_at;
    unsigned long long more_size;
    unsigned int more_before;
    unsigned int more_after;
} EditStep;

// A write that an undo or a redo asks of the caller: the head of the edit, and the bytes to write there. `redone` is 1
// for a redo, where the bytes are what the edit put in. Else they are what it took out, which goes over what it put in
typedef struct
{
    const void *head;
    const char *bytes;
    unsigned long long size;
    int redone;
    void *context;
} EditStepsWriteCfg;

// The edit of `head`, `put` and `taken` put in the steps at the time `now_ms`. It joins the last step where `joins` is
// 1, where it goes on with a drag, or where that step has its type and came within `join_ms`. A new step keeps the
// state `state`. The steps undone go first. Whether it joined goes into `joined_out`. The answer is EDIT_STEPS_*
unsigned int edit_steps_added(const EditStepsCfg *args);
// The last step done taken back, or the first step undone done again, each edit through `write`. The step goes into
// `step_out`. The answer is 1, 0 where there is no such step or a write refuses, with `refused_out` 1 for a refusal
int edit_steps_undone(const EditStepsCfg *args);
int edit_steps_redone(const EditStepsCfg *args);
// the last step done into `step_out`: 1, or 0 for no such step
int edit_steps_last(const EditStepsCfg *args);
// the last step done with the values of `step`: 1, or 0 for no such step
int edit_steps_last_put(const EditStepsCfg *args);
// The `put_size` bytes at `put` kept as the more state of the last step done, with the counts `more_before` and
// `more_after`. No bytes take the state away. 1, or 0 for no such step, or where the text has no room
int edit_steps_more_put(const EditStepsCfg *args);
// The `taken_size` bytes from `more_from` on of the more state of `step` into `more_out`. 1, or 0 past its size
int edit_steps_more_read(const EditStepsCfg *args);
// the steps from the step `from` on dropped with their edits
void edit_steps_cut(const EditStepsCfg *args);
// each step dropped and the cells of the steps given back
void edit_steps_released(const EditStepsCfg *args);
// whether an edit came or went since the last save: 1, or 0
int edit_steps_changed(const EditStepsCfg *args);
// The save point put at the last step done, or marked as gone where `lost` is 1
void edit_steps_saved(const EditStepsCfg *args);
// a save that goes on begun at the last step done, and its point made the save point as it ends
void edit_steps_saving(const EditStepsCfg *args);
void edit_steps_saving_ended(const EditStepsCfg *args);

struct EditStepsCfg
{
    EditSteps *steps;
    const EditSteps *steps_read;
    const CellOwner *owner;
    unsigned int type;
    unsigned long long now_ms;
    unsigned long long join_ms;
    int joins;
    const void *head;
    unsigned long long head_size;
    const char *put;
    unsigned long long put_size;
    const char *taken;
    unsigned long long taken_size;
    const unsigned long long *state;
    int *joined_out;
    int (*write)(const EditStepsWriteCfg *args);
    void *context;
    int *refused_out;
    const EditStep *step;
    EditStep *step_out;
    unsigned int from;
    int lost;
    unsigned int more_before;
    unsigned int more_after;
    unsigned long long more_from;
    void *more_out;
};

typedef struct
{
    unsigned int (*added)(const EditStepsCfg *args);
    int (*undone)(const EditStepsCfg *args);
    int (*redone)(const EditStepsCfg *args);
    int (*last)(const EditStepsCfg *args);
    int (*last_put)(const EditStepsCfg *args);
    int (*more_put)(const EditStepsCfg *args);
    int (*more_read)(const EditStepsCfg *args);
    void (*cut)(const EditStepsCfg *args);
    void (*released)(const EditStepsCfg *args);
    int (*changed)(const EditStepsCfg *args);
    void (*saved)(const EditStepsCfg *args);
    void (*saving)(const EditStepsCfg *args);
    void (*saving_ended)(const EditStepsCfg *args);
} EditStepsNs;
EMBED_TABLE_LAYOUT(EditStepsNs, added, undone, redone, last, last_put, more_put, more_read, cut, released, changed,
                   saved, saving, saving_ended);
EMBED_TABLE_STORAGE EditStepsNs edit_steps EMBED_UNUSED = {
    .added = edit_steps_added,
    .undone = edit_steps_undone,
    .redone = edit_steps_redone,
    .last = edit_steps_last,
    .last_put = edit_steps_last_put,
    .more_put = edit_steps_more_put,
    .more_read = edit_steps_more_read,
    .cut = edit_steps_cut,
    .released = edit_steps_released,
    .changed = edit_steps_changed,
    .saved = edit_steps_saved,
    .saving = edit_steps_saving,
    .saving_ended = edit_steps_saving_ended,
};

#endif
