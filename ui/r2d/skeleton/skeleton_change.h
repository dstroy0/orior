// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_change.h: the changes of the setup of a skeleton. Each call is a use of a skeleton (skeleton_run.h). It
// takes one of the records here as its context, and it makes the run of that record. A record whose run has the line 0
// changes nothing. The calls hold no state (skeleton_change.c)
#ifndef R2D_SKELETON_CHANGE_H
#define R2D_SKELETON_CHANGE_H
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

// A new attachment: its run, its type, and the `slot` or the bone that it goes to. A new linked mesh has the line of
// its mesh in place of them
typedef struct
{
    R2dSkeletonRun run;
    unsigned int type;
    unsigned int slot;
    unsigned int bone;
    unsigned int line;
} R2dSkeletonChangeAttachment;

// A change of some bones: the line from 1 of the statement that keeps the cursor, and the count of the bones. Then come
// the place of each bone in the table, its values at the press and its new values. The bits of the values that change
// follow. Then come the changes of attachments with their count. Last comes the bone that each `slot` has at the press,
// NULL where each one keeps its bone
typedef struct
{
    unsigned int line;
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dPoseValues from[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int changed[REDDO2D_BONES];
    unsigned int items;
    Reddo2dEditItem item[REDDO2D_SLOTS];
    const unsigned int *rode;
} R2dSkeletonBonesSet;

// the statements of the bones of `set`, as one run
typedef struct
{
    R2dSkeletonRun run;
    const R2dSkeletonBonesSet *set;
} R2dSkeletonChangeBones;

// A new order of the constraints: its run, the constraint that moves, and the one that it goes before. The last one is
// REDDO2D_NONE for the end of the list. Both are REDDO2D_NONE for Reset
typedef struct
{
    R2dSkeletonRun run;
    unsigned int moved;
    unsigned int before;
} R2dSkeletonChangeOrder;

// An edit of the `count` sorted nodes at `nodes` that are animations. The first one of the selection is at the place
// `lead` of the table
typedef struct
{
    R2dSkeletonRun run;
    const unsigned int *nodes;
    unsigned int count;
    unsigned int lead;
} R2dSkeletonChangeAnimations;

// the text at the Timeline FPS `fps`
typedef struct
{
    R2dSkeletonRun run;
    double fps;
} R2dSkeletonChangeRate;

// A new block of statements: its run, the `slot` of a placeholder, and the call of the edits that writes the block
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slot;
    int (*block_made)(const Reddo2dEditCfg *);
} R2dSkeletonChangeBlock;

// a turn of Tint Black: its run, the `slot`, and 1 to turn it on
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slot;
    unsigned int tint;
} R2dSkeletonChangeTint;

// A change of the statement of a `slot` in setup mode: the run of the text that it changes, and the `slot`. Then comes
// the attachment to show, REDDO2D_NONE for none. Where `key_word` is not NULL, that key takes the value `word` in place
// of the attachment, and NULL takes the key out. `line` is the line of another statement that takes the key, 0 for that
// of the `slot`
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slot;
    unsigned int attachment;
    const char *key_word;
    const char *word;
    unsigned int line;
} R2dSkeletonChangeWord;

// the change of a R2dSkeletonChangeAttachment
void r2d_skeleton_change_attachment(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeBones
void r2d_skeleton_change_bones(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeOrder
void r2d_skeleton_change_order(const Reddo2dSkeleton *skeleton, void *context);
// Clean Up of a R2dSkeletonChangeAnimations: each key that changes no pose goes (dopesheet_clean.c)
void r2d_skeleton_change_cleaned(const Reddo2dSkeleton *skeleton, void *context);
// `Layered` of a R2dSkeletonChangeAnimations: each animation takes the state that the lead one goes to
void r2d_skeleton_change_layered(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeRate
void r2d_skeleton_change_rate(const Reddo2dSkeleton *skeleton, void *context);
// The change of a R2dSkeletonChangeBlock. A place past the last line is the end of the text. A text with no line break
// at its end takes one before the block
void r2d_skeleton_change_block(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeTint: the statement of the `slot` and its color keys in each animation
void r2d_skeleton_change_tint(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeWord
void r2d_skeleton_change_word(const Reddo2dSkeleton *skeleton, void *context);

typedef struct
{
    void (*attachment)(const Reddo2dSkeleton *skeleton, void *context);
    void (*bones)(const Reddo2dSkeleton *skeleton, void *context);
    void (*order)(const Reddo2dSkeleton *skeleton, void *context);
    void (*cleaned)(const Reddo2dSkeleton *skeleton, void *context);
    void (*layered)(const Reddo2dSkeleton *skeleton, void *context);
    void (*rate)(const Reddo2dSkeleton *skeleton, void *context);
    void (*block)(const Reddo2dSkeleton *skeleton, void *context);
    void (*tint)(const Reddo2dSkeleton *skeleton, void *context);
    void (*word)(const Reddo2dSkeleton *skeleton, void *context);
} R2dSkeletonChangeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonChangeNs, attachment, bones, order, cleaned, layered, rate, block, tint, word);
EMBED_TABLE_STORAGE R2dSkeletonChangeNs r2d_skeleton_change EMBED_UNUSED = {
    .attachment = r2d_skeleton_change_attachment,
    .bones = r2d_skeleton_change_bones,
    .order = r2d_skeleton_change_order,
    .cleaned = r2d_skeleton_change_cleaned,
    .layered = r2d_skeleton_change_layered,
    .rate = r2d_skeleton_change_rate,
    .block = r2d_skeleton_change_block,
    .tint = r2d_skeleton_change_tint,
    .word = r2d_skeleton_change_word,
};

#endif
