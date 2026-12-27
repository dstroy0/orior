// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sequence.h: the sequence of an attachment in the properties: what they show, and the change that a press or
// a typed number gives. The calls hold no state (skeleton_sequence.c)
#ifndef R2D_SKELETON_SEQUENCE_H
#define R2D_SKELETON_SEQUENCE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/reddo2d.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_constraint_rule.h"
#include "skeleton_key_put.h"
#include "skeleton_run.h"

// The rows: the check, and the range beside it. In animate mode the modes that go on come next, those that go in
// reverse, FPS, and Frame beside it. In setup mode Frame comes after the range
#define R2D_SKELETON_SEQUENCE_CHECK 0u
#define R2D_SKELETON_SEQUENCE_RANGE 1u
#define R2D_SKELETON_SEQUENCE_MODES 2u
#define R2D_SKELETON_SEQUENCE_REVERSES 3u
#define R2D_SKELETON_SEQUENCE_FPS 4u
#define R2D_SKELETON_SEQUENCE_FRAME 5u
#define R2D_SKELETON_SEQUENCE_ROWS 6u

// The read of the selected attachment: whether it can take a sequence, its line and its path, and its sequence. Then
// comes the attachment that its keys name, REDDO2D_NONE where it takes none. A linked mesh with Timelines takes the
// keys of its parent. Last come the values of a key at the frame on show, whether that frame has a key, and the FPS of
// the skeleton
typedef struct
{
    unsigned int row_line;
    int found;
    char path[REDDO2D_CHAIN_BYTES];
    Reddo2dSequence sequence;
    unsigned int keyer;
    double amounts[R2D_SKELETON_SEQUENCE_VALUES];
    int keyed;
    double fps;
} R2dSkeletonSequenceRead;

// A new sequence for the attachment at the line `line`: the run of the text that it changes, and the sequence. `path`
// is its new path, EMBED_NULL where it keeps its path. `finds` is 1 where the art in `folder` gives the sequence
typedef struct
{
    R2dSkeletonRun run;
    unsigned int line;
    Reddo2dSequence sequence;
    const char *path;
    int finds;
    const char *folder;
    char found[REDDO2D_CHAIN_BYTES];
} R2dSkeletonSequenceWrite;

typedef struct R2dSkeletonSequenceCfg R2dSkeletonSequenceCfg;

// the count of the images of `attachment`, 0 for an attachment with no sequence
unsigned int r2d_skeleton_sequence_images(const R2dSkeletonSequenceCfg *args);
// The attachment of `skeleton` at the line of the read into `read_out`, with the values of its key in the animation
// `animation` at the place `place`. That place is `frames` frames. An attachment whose bit is on in `changed_read` has
// the values of `changes_read`
void r2d_skeleton_sequence_read(const R2dSkeletonSequenceCfg *args);
// The rows that the properties of `read` show into `rows_out`, in setup mode or where `animates` is 1. The answer is
// their count
unsigned int r2d_skeleton_sequence_rows(const R2dSkeletonSequenceCfg *args);
// the text of the row `row` of `read` into the R2D_SKELETON_FIELD_BYTES bytes at `text_out`
void r2d_skeleton_sequence_text(const R2dSkeletonSequenceCfg *args);
// the FPS of the key of `read`. A key with no seconds takes the FPS of the skeleton
double r2d_skeleton_sequence_fps(const R2dSkeletonSequenceCfg *args);
// the number of the row `row` of `read` on show, FPS or Frame
double r2d_skeleton_sequence_number(const R2dSkeletonSequenceCfg *args);
// the number `number` inside the bounds of the row `row` of `read`. A frame is a whole one
double r2d_skeleton_sequence_ended(const R2dSkeletonSequenceCfg *args);
// The range at the `length` bytes of `text`, two numbers with a `-` between them, as the sequence of `read` into
// `sequence_out`. One number alone is a range of one image. A first number with a 0 before it gives the least digits. 1
// where the range is another one
int r2d_skeleton_sequence_ranged(const R2dSkeletonSequenceCfg *args);
// The path of the attachment of `read` with the number of its setup frame, into the REDDO2D_CHAIN_BYTES bytes at
// `text_out`. 1, or 0 where it has no room
int r2d_skeleton_sequence_path(const R2dSkeletonSequenceCfg *args);
// The values of the key of `read` into `amounts_out`, with `number` for the value `row`. A mode that plays takes the
// seconds of the FPS on show
void r2d_skeleton_sequence_amounts(const R2dSkeletonSequenceCfg *args);
// the run of a R2dSkeletonSequenceWrite on `skeleton`, for skeleton_run.h
void r2d_skeleton_sequence_made(const Reddo2dSkeleton *skeleton, void *context);

// The changes of the attachments in the pose `pose`: each `slot` that shows one of `changed_read` takes the image of
// its amounts in `changes_read`
void r2d_skeleton_sequence_posed(const R2dSkeletonSequenceCfg *args);

// 1 where the row `row` takes no change now. The check and the range belong to setup mode, and the other rows need
// setup mode or an animation with `keys` at 1
int r2d_skeleton_sequence_locked(const R2dSkeletonSequenceCfg *args);
// the mode of the word `word` of the row `row`, one of REDDO2D_SEQUENCE_*, or REDDO2D_NONE for no such word
unsigned int r2d_skeleton_sequence_moded(const R2dSkeletonSequenceCfg *args);
// The `count` rows at `rows_read` with their texts at `texts_read`, as the properties of a constraint show them, into
// `shown_out`. The attachments with a change have their bits in `changed_read`
void r2d_skeleton_sequence_shown(const R2dSkeletonSequenceCfg *args);

struct R2dSkeletonSequenceCfg
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dAttachment *attachment;
    const R2dSkeletonSequenceRead *read;
    unsigned int animation;
    unsigned int place;
    float frames;
    const unsigned long long *changed_read;
    const double (*changes_read)[R2D_SKELETON_SEQUENCE_VALUES];
    int animates;
    unsigned int row;
    double number;
    const char *text;
    unsigned long long length;
    R2dSkeletonSequenceRead *read_out;
    unsigned int *rows_out;
    char *text_out;
    double *amounts_out;
    Reddo2dSequence *sequence_out;
    Reddo2dPose *pose;
    int setup;
    int keys;
    unsigned int word;
    const unsigned int *rows_read;
    const char (*texts_read)[R2D_SKELETON_FIELD_BYTES];
    unsigned int count;
    R2dSkeletonConstraintShown *shown_out;
};

typedef struct
{
    unsigned int (*images)(const R2dSkeletonSequenceCfg *args);
    void (*read)(const R2dSkeletonSequenceCfg *args);
    unsigned int (*rows)(const R2dSkeletonSequenceCfg *args);
    void (*text)(const R2dSkeletonSequenceCfg *args);
    double (*fps)(const R2dSkeletonSequenceCfg *args);
    double (*number)(const R2dSkeletonSequenceCfg *args);
    double (*ended)(const R2dSkeletonSequenceCfg *args);
    int (*ranged)(const R2dSkeletonSequenceCfg *args);
    int (*path)(const R2dSkeletonSequenceCfg *args);
    void (*amounts)(const R2dSkeletonSequenceCfg *args);
    void (*posed)(const R2dSkeletonSequenceCfg *args);
    int (*locked)(const R2dSkeletonSequenceCfg *args);
    unsigned int (*moded)(const R2dSkeletonSequenceCfg *args);
    void (*shown)(const R2dSkeletonSequenceCfg *args);
} R2dSkeletonSequenceNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSequenceNs, images, read, rows, text, fps, number, ended, ranged, path, amounts, posed,
                   locked, moded, shown);
EMBED_TABLE_STORAGE R2dSkeletonSequenceNs r2d_skeleton_sequence EMBED_UNUSED = {
    .images = r2d_skeleton_sequence_images,
    .read = r2d_skeleton_sequence_read,
    .rows = r2d_skeleton_sequence_rows,
    .text = r2d_skeleton_sequence_text,
    .fps = r2d_skeleton_sequence_fps,
    .number = r2d_skeleton_sequence_number,
    .ended = r2d_skeleton_sequence_ended,
    .ranged = r2d_skeleton_sequence_ranged,
    .path = r2d_skeleton_sequence_path,
    .amounts = r2d_skeleton_sequence_amounts,
    .posed = r2d_skeleton_sequence_posed,
    .locked = r2d_skeleton_sequence_locked,
    .moded = r2d_skeleton_sequence_moded,
    .shown = r2d_skeleton_sequence_shown,
};

#endif
