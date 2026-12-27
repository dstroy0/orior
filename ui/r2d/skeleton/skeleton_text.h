// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text.h: the skeleton of the text of a view. The first use of a text reads it, and each later use takes that
// skeleton until the text changes. Only the thread of the window calls here. A use can need the records of the state
// machine, and it then gets the parameter of its call with the skeleton (skeleton_text.c)
#ifndef R2D_SKELETON_TEXT_H
#define R2D_SKELETON_TEXT_H
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "../r2d_text.h"
#include "skeleton_run.h"

typedef struct SkeletonTextCfg SkeletonTextCfg;

// a use of a skeleton with the parameter `call` of the call that it makes, and its own context
typedef struct
{
    void (*use)(const void *call, const Reddo2dSkeleton *skeleton, void *context);
    const void *call;
    void *context;
} SkeletonTextUse;

// a copy of a skeleton with its cell, EMBED_NULL for none, and the bytes of the cell
typedef struct
{
    Reddo2dSkeleton skeleton;
    void *cell;
    embed_word bytes;
} SkeletonTextCopy;

// `use` called with the skeleton of the text of the view `key` and with `context`. The run `run` takes the text and the
// owner first, EMBED_NULL for a use with no run. A text that does not read makes no call. The skeleton and its text are
// the use's own until it returns.
//
// With `lined` at 1, the run has no text, and an edit asks its `lines` for the lines that it needs. Else the text of a
// run has each line. With `setup` at 1 it has the lines before the first animation alone, for a change
// that neither reads nor writes a line of an animation. A use with no run takes no text where r2d keeps the skeleton
void skeleton_text_used(const SkeletonTextCfg *args);
// the same for the `length` bytes at `text`, which the document gave as the text of the view `key`
void skeleton_text_read(const SkeletonTextCfg *args);
// the use of a SkeletonTextUse at `context`, for a read that gives a skeleton and a context alone
void skeleton_text_use(const Reddo2dSkeleton *skeleton, void *context);
// The skeleton that r2d keeps, for a change of its records in place. EMBED_NULL where it does not stand for the text of
// the view `key` as it is now, or where a use of it goes on. The caller changes the text in the same way, and says so
// next
Reddo2dSkeleton *skeleton_text_kept(const char *key);
// Room in the tables of that skeleton for `more` new keys, with their numbers and the bytes of their strings. Where the
// tables have no such room, the text reads again into larger ones. 1, or 0 where the text does not read or the pool has
// no room
int skeleton_text_roomed(const char *key, const Reddo2dSkeletonCounts *more);
// The skeleton that r2d keeps stands for the text of the view `key` as it is now, and no read of that text comes
void skeleton_text_followed(const char *key);
// The replace `input` given to its text (r2d_text.h). The skeleton that r2d keeps takes the change of the lines of the
// replace alone, where it stood for the text before. Else the next use reads the text. A replace that ends inside a
// line ends at the end of that line, before its line end. 1, or 0 where the text refuses it
int skeleton_text_replaced(const R2dTextCfg *input);
// The step of undo or of redo that `name` names in the text `key` (r2d_text_stepped). The skeleton that r2d keeps takes
// the lines of the step, and no read of the text comes after a short step
int skeleton_text_stepped(const R2dTextCfg *args);
// The pieces of the run `run` written into the view `key` as one step of undo, and put into the skeleton that r2d keeps
// as one edit. 1, or 0 where the view refuses a piece. The next use reads the text where the skeleton does not take
// them
int skeleton_text_pieces_put(const char *key, const R2dSkeletonRun *run);
// `use` called with `context` and a copy of the skeleton of the view `key` that has the pieces of the run `run`. The
// text and the skeleton that r2d keeps stay as they are. 1, or 0 with no call where the copy does not take the pieces
int skeleton_text_pieces_used(const SkeletonTextCfg *args);
// the lines of the text of the view whose key is the context of `args`: 1, or 0 where they do not read
int skeleton_text_lines(const Reddo2dSkeletonLinesCfg *args);
// the skeleton that r2d keeps stands for no text, and the next use reads its text
void skeleton_text_lost(void);
// A copy of the skeleton that r2d keeps for the text of the view `key` as it is now, for a worker. Its cell also has
// the head of the skeleton with no pointer, and thus the `bytes` bytes of the cell name the state of the skeleton. 1,
// or 0 where r2d keeps none or the pool has no room, and `copy` then has no cell
int skeleton_text_copied(const char *key, SkeletonTextCopy *copy);
// the same for the skeleton `skeleton`, which a use has
int skeleton_text_copy_made(const Reddo2dSkeleton *skeleton, SkeletonTextCopy *copy);
// the cell of `copy` given back, where it has one
void skeleton_text_copy_ended(SkeletonTextCopy *copy);

struct SkeletonTextCfg
{
    const char *key;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    void *context;
    R2dSkeletonRun *run;
    int setup;
    int lined;
    const char *text;
    unsigned long long length;
};

#endif
