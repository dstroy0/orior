// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_held.h: the keys that a press of the Dopesheet holds, and the edits of a drag of them. An edit changes the
// skeleton that r2d keeps and writes the lines that change into the text. No read and no write of another key comes.
// Only the thread of the window calls here (skeleton_held.c)
#ifndef R2D_SKELETON_HELD_H
#define R2D_SKELETON_HELD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonHeldCfg R2dSkeletonHeldCfg;

// A new hold on the keys of the animation `animation` in the text of the view `key`. It takes each key with a line of
// the `lines_count` sorted lines at `lines_read`. The fps of the skeleton goes into `fps_out`, and the least time of a
// key of the hold into `least_out`. With `copies` 1 the hold also takes the lines of the keys, and an edit can then
// copy them. With `timelines` 1 the hold takes each other key of the timelines of those keys too, with its lines.
//
// The answer is the count of the keys, 0 where the text does not read
unsigned int r2d_skeleton_held_taken(const R2dSkeletonHeldCfg *args);
// A new hold on each key of the animation `animation` for which `kept` gives 1. It gets `context` first, and then the
// skeleton and the key. The hold takes the lines of the keys, and with `timelines` 1 those of each other key of their
// timelines. The outputs are those of `taken`. The answer is 1, and a hold with no key is one too. It is 0 where the
// text does not read or has no such animation
int r2d_skeleton_held_picked(const R2dSkeletonHeldCfg *args);
// A new hold on new keys of the animation `animation` in the text of the view `key`, and on no key of the text. `fill`
// gets `context` with the skeleton and the place of the animation. It puts each key into `keys` as a
// Reddo2dDopesheetEntry, and its lines after the bytes of `text`. The answer of `fill` is their count.
//
// The fps goes into `fps_out`. The answer is the count of `fill`, 0 where the text does not read. The first edit puts
// the keys in
unsigned int r2d_skeleton_held_given(const R2dSkeletonHeldCfg *args);
// The keys of the animation `animation` with a line of the `lines_count` sorted lines at `lines_read`, read with their
// lines into `keys_out` and `text_out`, as `fill` puts keys there. The least time of them goes into `least_out`. The
// hold does not change. The answer is their count. It is 0 where no key is there, and the two then stay as they were
unsigned int r2d_skeleton_held_read(const R2dSkeletonHeldCfg *args);
// The keys of the hold as they stood at the press, then changed by `write` of dopesheet.h. The change takes `shift`,
// `pivot`, `factor` and `shape`. A copy puts a new key `shift` seconds after each key, and each key stays. A hold on
// new keys puts them in at their times plus `shift`. The text of the view takes the lines that change. The first edit
// of a press begins a step of undo, and each later one joins it.
//
// The new line of each key of the hold goes into `lines_out`, in no order, and their count into `lines_count_out`. A
// key that the edit deletes gives none, and a copy gives the lines of the new keys. The cursor of the view stays on its
// line. The answer is 1. It is 0 where the edit does not take the text, or where the text changed since the last edit,
// and nothing changes then
int r2d_skeleton_held_edited(const R2dSkeletonHeldCfg *args);
// The keys of the hold with their lines, for a change of them by the caller. They go into `entries_out` in the order of
// the text, at most `entries_room`, and their lines into the `text_room` bytes at `lines_text_out`. The bytes of the
// lines go into `length_out`. A key with a line of the caller stands selected. The answer is their count, REDDO2D_NONE
// where they have no room
unsigned int r2d_skeleton_held_keys(const R2dSkeletonHeldCfg *args);
// The `entries_count` keys at `entries` put in place of the keys of the hold, as the caller changed them, with their
// lines at `lines_text`. A key keeps the line of its statement as `keys` gave it, and a new key has 0 or REDDO2D_NONE.
// A key of the hold whose line no key has goes out. Two keys can take the place of one. `write` then changes the
// selected keys, as `edited` does it. A key that did not change stays out of the edit.
//
// The new line of each selected key goes into its `line`, REDDO2D_NONE for a key that goes. With `joins` 1 the first
// edit joins the step of undo before it. The answer is that of `edited`
int r2d_skeleton_held_replaced(const R2dSkeletonHeldCfg *args);
// The `lines_count` lines of statements at `lines_out` as they stood at the press, each given its line after the first
// edit of the hold. A line of a key of the hold leaves the list. The answer is the count that stays, 0 after another
// edit than the first
unsigned int r2d_skeleton_held_followed(const R2dSkeletonHeldCfg *args);
// the hold let go, with the text as the last edit left it
void r2d_skeleton_held_released(void);

struct R2dSkeletonHeldCfg
{
    const char *key;
    const char *animation;
    const unsigned int *lines_read;
    unsigned int lines_count;
    double *fps_out;
    double *least_out;
    int copies;
    int timelines;
    double *duration_out;
    Reddo2dDopesheetEntry *entries_out;
    unsigned int entries_room;
    char *lines_text_out;
    unsigned int text_room;
    unsigned int *length_out;
    Reddo2dDopesheetEntry *entries;
    unsigned int entries_count;
    const char *lines_text;
    int joins;
    unsigned int (*fill)(const void *context, const Reddo2dSkeleton *skeleton, unsigned int animation,
                         PlatformArray *keys, PlatformText *text);
    int (*kept)(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
    const void *context;
    PlatformArray *keys_out;
    PlatformText *text_out;
    unsigned int write;
    double shift;
    double pivot;
    double factor;
    unsigned int shape;
    unsigned int *lines_out;
    unsigned int *lines_count_out;
};

typedef struct
{
    unsigned int (*taken)(const R2dSkeletonHeldCfg *args);
    int (*picked)(const R2dSkeletonHeldCfg *args);
    unsigned int (*given)(const R2dSkeletonHeldCfg *args);
    unsigned int (*read)(const R2dSkeletonHeldCfg *args);
    int (*edited)(const R2dSkeletonHeldCfg *args);
    unsigned int (*keys)(const R2dSkeletonHeldCfg *args);
    int (*replaced)(const R2dSkeletonHeldCfg *args);
    unsigned int (*followed)(const R2dSkeletonHeldCfg *args);
    void (*released)(void);
} R2dSkeletonHeldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHeldNs, taken, picked, given, read, edited, keys, replaced, followed, released);
EMBED_TABLE_STORAGE R2dSkeletonHeldNs r2d_skeleton_held EMBED_UNUSED = {
    .taken = r2d_skeleton_held_taken,
    .picked = r2d_skeleton_held_picked,
    .given = r2d_skeleton_held_given,
    .read = r2d_skeleton_held_read,
    .edited = r2d_skeleton_held_edited,
    .keys = r2d_skeleton_held_keys,
    .replaced = r2d_skeleton_held_replaced,
    .followed = r2d_skeleton_held_followed,
    .released = r2d_skeleton_held_released,
};

#endif
