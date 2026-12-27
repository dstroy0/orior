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
// EMBED_NULL where each one keeps its bone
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
// REDDO2D_NONE for the end of the list. Both are REDDO2D_NONE for Reset. `folder` is then the path of the folder that
// Reset takes, with its last slash, and EMBED_NULL for each constraint
typedef struct
{
    R2dSkeletonRun run;
    unsigned int moved;
    unsigned int before;
    const char *folder;
} R2dSkeletonChangeOrder;

// An edit of the `count` sorted nodes at `nodes` of the kinds that take it. The node of the lead row of the selection
// is `lead`
typedef struct
{
    R2dSkeletonRun run;
    const unsigned int *nodes;
    unsigned int count;
    unsigned int lead;
} R2dSkeletonChangeNodes;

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
    // the audio file of a new event, EMBED_NULL for none
    const char *word;
} R2dSkeletonChangeBlock;

// Region attachments for `count` images: the run, the names of the images, and the place of them. That is a `slot`, or
// a bone where `slot` is REDDO2D_NONE. A region at `attachment` gives its transform. With `pose_read`, an image of a
// bone takes the place `x`, `y` in the world
typedef struct
{
    R2dSkeletonRun run;
    const char *const *words;
    unsigned int count;
    unsigned int slot;
    unsigned int bone;
    unsigned int attachment;
    const Reddo2dPose *pose_read;
    float x;
    float y;
} R2dSkeletonChangeImages;

// A change of the statement `key_word` of the head, `images` or `audio`, which takes the name `word`. `moves` is then
// the count of the lines that the text gains: 1, 0 or -1
typedef struct
{
    R2dSkeletonRun run;
    const char *key_word;
    const char *word;
    int moves;
} R2dSkeletonChangeHead;

// a turn of Tint Black: its run, the `slot`, and 1 to turn it on
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slot;
    unsigned int tint;
} R2dSkeletonChangeTint;

// A change of the statement of a `slot` in setup mode: the run of the text that it changes, and the `slot`. Then comes
// the attachment to show, REDDO2D_NONE for none. Where `key_word` is not EMBED_NULL, that key takes the value `word` in
// place of the attachment, and EMBED_NULL takes the key out. `line` is the line of another statement that takes the
// key, 0 for that of the `slot`
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slot;
    unsigned int attachment;
    const char *key_word;
    const char *word;
    unsigned int line;
} R2dSkeletonChangeWord;

// A step of the picked bones in the order that they draw in: its run, the lead bone, and 1 for a step down. Then come
// the bits of the bones, which take their new places
typedef struct
{
    R2dSkeletonRun run;
    unsigned int bone;
    unsigned int down;
    unsigned long long picks[REDDO2D_BONES / 64u];
} R2dSkeletonChangeSteps;

// the change of a R2dSkeletonChangeAttachment
void r2d_skeleton_change_attachment(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeBones
void r2d_skeleton_change_bones(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeOrder
void r2d_skeleton_change_order(const Reddo2dSkeleton *skeleton, void *context);
// Clean Up of a R2dSkeletonChangeNodes: each key that changes no pose goes (dopesheet_clean.c)
void r2d_skeleton_change_cleaned(const Reddo2dSkeleton *skeleton, void *context);
// `Layered` of a R2dSkeletonChangeNodes: each animation takes the state that the lead one goes to
void r2d_skeleton_change_layered(const Reddo2dSkeleton *skeleton, void *context);
// `Export` of a R2dSkeletonChangeNodes: each skin, attachment and animation takes the state that the lead one goes to
void r2d_skeleton_change_exported(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeRate
void r2d_skeleton_change_rate(const Reddo2dSkeleton *skeleton, void *context);
// The change of a R2dSkeletonChangeBlock. A place past the last line is the end of the text. A text with no line break
// at its end takes one before the block
void r2d_skeleton_change_block(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeImages
void r2d_skeleton_change_images(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeHead
void r2d_skeleton_change_head(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeTint: the statement of the `slot` and its color keys in each animation
void r2d_skeleton_change_tint(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeWord
void r2d_skeleton_change_word(const Reddo2dSkeleton *skeleton, void *context);

// One key in the statement of each picked bone or each picked `slot`. First come the run, and the count of the bones or
// of the slots at the last read. Then come the word of the key, the bits of the picked ones, and the word of each
// value, EMBED_NULL for the default. Last comes the line that the cursor takes, 0 for the first line that changes
typedef struct
{
    R2dSkeletonRun run;
    unsigned int count;
    const char *key_word;
    unsigned long long picks[REDDO2D_BONES / 64u];
    const char *words[REDDO2D_BONES];
    unsigned int line;
} R2dSkeletonChangeKeys;
_Static_assert(REDDO2D_SLOTS <= REDDO2D_BONES, "skeleton_change.h: the picks and the words have room for each slot");

// A new draw order of the setup pose. First come its run and the count of the slots at the last read. Then come the
// order, and the line that the cursor takes
typedef struct
{
    R2dSkeletonRun run;
    unsigned int slots;
    const unsigned int *order;
    unsigned int line;
} R2dSkeletonChangeDrawn;

// the bytes of a statement of a bone that a drag writes at most
#define R2D_SKELETON_LINE_BYTES 1024u

// New values in the statement of a bone or of a region. First come the values, the bits of those that change, and the
// line of the statement from 0. Then come the new line with its length, and the UTF-16 units of the line that it
// replaces. Last comes 1 where the line changes
typedef struct
{
    const Reddo2dPoseValues *values;
    unsigned int changed;
    unsigned long long line;
    char put[R2D_SKELETON_LINE_BYTES];
    unsigned long long length;
    unsigned long long units;
    int differs;
} R2dSkeletonChangeLine;

// the change of a R2dSkeletonChangeKeys on the bones. A text with another count of bones takes no change
void r2d_skeleton_change_boned(const Reddo2dSkeleton *skeleton, void *context);
// the change of a R2dSkeletonChangeKeys on the slots. A text with another count of slots takes no change
void r2d_skeleton_change_slotted(const Reddo2dSkeleton *skeleton, void *context);
// The change of a R2dSkeletonChangeDrawn: the `slot` statements and the keys of the draw order
void r2d_skeleton_change_drawn(const Reddo2dSkeleton *skeleton, void *context);
// The new line of a R2dSkeletonChangeLine, the context of `args`, from the text of `args`. The caller puts it into the
// view after the walk of the text
void r2d_skeleton_change_stated(const EachTextLengthCfg *args);
// the change of a R2dSkeletonChangeSteps
void r2d_skeleton_change_stepped(const Reddo2dSkeleton *skeleton, void *context);

typedef struct
{
    void (*attachment)(const Reddo2dSkeleton *skeleton, void *context);
    void (*bones)(const Reddo2dSkeleton *skeleton, void *context);
    void (*order)(const Reddo2dSkeleton *skeleton, void *context);
    void (*cleaned)(const Reddo2dSkeleton *skeleton, void *context);
    void (*layered)(const Reddo2dSkeleton *skeleton, void *context);
    void (*exported)(const Reddo2dSkeleton *skeleton, void *context);
    void (*rate)(const Reddo2dSkeleton *skeleton, void *context);
    void (*block)(const Reddo2dSkeleton *skeleton, void *context);
    void (*tint)(const Reddo2dSkeleton *skeleton, void *context);
    void (*word)(const Reddo2dSkeleton *skeleton, void *context);
    void (*boned)(const Reddo2dSkeleton *skeleton, void *context);
    void (*slotted)(const Reddo2dSkeleton *skeleton, void *context);
    void (*drawn)(const Reddo2dSkeleton *skeleton, void *context);
    void (*stated)(const EachTextLengthCfg *args);
    void (*head)(const Reddo2dSkeleton *skeleton, void *context);
    void (*images)(const Reddo2dSkeleton *skeleton, void *context);
    void (*stepped)(const Reddo2dSkeleton *skeleton, void *context);
} R2dSkeletonChangeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonChangeNs, attachment, bones, order, cleaned, layered, exported, rate, block, tint, word,
                   boned, slotted, drawn, stated, head, images, stepped);
EMBED_TABLE_STORAGE R2dSkeletonChangeNs r2d_skeleton_change EMBED_UNUSED = {
    .attachment = r2d_skeleton_change_attachment,
    .bones = r2d_skeleton_change_bones,
    .order = r2d_skeleton_change_order,
    .cleaned = r2d_skeleton_change_cleaned,
    .layered = r2d_skeleton_change_layered,
    .exported = r2d_skeleton_change_exported,
    .rate = r2d_skeleton_change_rate,
    .block = r2d_skeleton_change_block,
    .tint = r2d_skeleton_change_tint,
    .word = r2d_skeleton_change_word,
    .boned = r2d_skeleton_change_boned,
    .slotted = r2d_skeleton_change_slotted,
    .drawn = r2d_skeleton_change_drawn,
    .stated = r2d_skeleton_change_stated,
    .head = r2d_skeleton_change_head,
    .images = r2d_skeleton_change_images,
    .stepped = r2d_skeleton_change_stepped,
};

#endif
