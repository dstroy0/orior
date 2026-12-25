// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take.h: the take of the keys of an animation, which each edit of keys starts from. Each call changes the
// take that its caller gives and holds no state (skeleton_take.c)
#ifndef R2D_SKELETON_TAKE_H
#define R2D_SKELETON_TAKE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_change.h"

// the keys of a take at most, and the bytes of its body with its new keys at most
#define R2D_SKELETON_TAKE_KEYS 8192u
#define R2D_SKELETON_TAKE_BYTES (1u << 16u)

typedef struct R2dSkeletonTakeCfg R2dSkeletonTakeCfg;

// A curve of a key as a take has it at a press. It holds the place of the key in the take, and the place of the curve
// in the key. Then come the first byte, the bytes and the values of the key there
typedef struct
{
    unsigned int entry;
    unsigned int value;
    unsigned int from;
    unsigned int bytes;
    float values[REDDO2D_CURVES];
} R2dSkeletonTakeValue;

// A take: the keys of the body of an animation and their count, and the body. Then the bytes of the body and the bytes
// of each new key after them, and their length. Then the fps of the skeleton, the least time of a selected key, and the
// lines of the body in the text now. An fps of 0 says that nothing filled the take.
//
// `carried` is 1 for each key that Shift carries with the selected keys. Last, 1 where Offset changed the keys
typedef struct
{
    Reddo2dDopesheetEntry entries[R2D_SKELETON_TAKE_KEYS];
    unsigned int count;
    Reddo2dDopesheetBody body;
    char text[R2D_SKELETON_TAKE_BYTES];
    unsigned int length;
    double fps;
    double least;
    unsigned int lines;
    unsigned char carried[R2D_SKELETON_TAKE_KEYS];
    int wrapped;
} R2dSkeletonTake;

// the keys of a take at the press of a drag, their count, and the length of the bytes of the take
typedef struct
{
    Reddo2dDopesheetEntry entries[R2D_SKELETON_TAKE_KEYS];
    unsigned int count;
    unsigned int length;
} R2dSkeletonTakeKept;

// The clipboard of the keys: its keys and their count, the lines of their statements and their bytes, and the time of
// the first key. The lines of each key are at the place `from` of its record
typedef struct
{
    Reddo2dDopesheetEntry keys[R2D_SKELETON_TAKE_KEYS];
    unsigned int count;
    char text[R2D_SKELETON_TAKE_BYTES];
    unsigned int length;
    double first;
} R2dSkeletonTakeClip;

// The body of a take as a write makes it: its temporary cell, which the caller gives back, its bytes and its lines
typedef struct
{
    char *cell;
    size_t bytes;
    unsigned int lines;
} R2dSkeletonTakeBody;

// The take `take` filled with the body of the animation `animation` of `skeleton`, from the `length` bytes at `text`.
// Each key with a line of the `lines_count` sorted lines at `lines_read` stands selected. 1, or 0 where the body has no
// room, and the take is then empty
int r2d_skeleton_take_filled(const R2dSkeletonTakeCfg *args);
// the place in the take `take_read` of the key whose statement is at `line`, REDDO2D_NONE for none
unsigned int r2d_skeleton_take_found(const R2dSkeletonTakeCfg *args);
// Shift of Spine: each key of the take outside the selection, after the first selected key of its timeline, gets its
// mark in `carried`. Other keys lose the mark
void r2d_skeleton_take_marked(const R2dSkeletonTakeCfg *args);
// The keys with the mark in `carried` move with the selected keys where `carries` is 1, and stay where it is 0
void r2d_skeleton_take_carried(const R2dSkeletonTakeCfg *args);
// A twin of each selected key at the end of the take, selected in its place. A move of the twins then copies the keys,
// and each key stays as it is. A twin has no line, and `found` does not find it. The place of the twin of each key goes
// into `lines_out`, and a key with no twin gives its own place. 1, or 0 with no room for each twin
int r2d_skeleton_take_twinned(const R2dSkeletonTakeCfg *args);
// the keys of the take `take_read` copied into `kept`
void r2d_skeleton_take_kept(const R2dSkeletonTakeCfg *args);
// the take `take` given back the keys of `kept_read`
void r2d_skeleton_take_restored(const R2dSkeletonTakeCfg *args);
// The seconds that a drag of `frames` frames moves the selected keys. The drag goes by whole frames unless `free`, and
// the first selected key stays at 0 or later unless `wraps`
double r2d_skeleton_take_shift(const R2dSkeletonTakeCfg *args);
// The factor of a drag of `frames` frames on an edge of a box of keys. The edge is at the frame `moving`, and the other
// edge stays at `pivot`. The drag goes by whole frames unless `free`
double r2d_skeleton_take_factor(const R2dSkeletonTakeCfg *args);
// Offset of Spine: the selected keys moved `shift` seconds inside the loop from `loop_from` to `loop_to`, both 0 for
// the loop of the animation. 1, or 0 where the keys or the text have no room
int r2d_skeleton_take_offset(const R2dSkeletonTakeCfg *args);
// Adjust of Spine: the selected keys of the timeline of the tool `tool` on each bone of `set` take the change of the
// bone. 1 where a key took one
int r2d_skeleton_take_adjusted(const R2dSkeletonTakeCfg *args);
// each selected key with a curve given the curve `curve`, 1 where one took it
int r2d_skeleton_take_curved(const R2dSkeletonTakeCfg *args);
// the handles of each selected key with a curve given the shape `preset`, 1 where one took it
int r2d_skeleton_take_shaped(const R2dSkeletonTakeCfg *args);
// The selected keys of `take_read` copied into the clipboard `clip`. 1, or 0 where none stands selected or the
// clipboard has no room, and the clipboard then stays as it was
int r2d_skeleton_take_copied(const R2dSkeletonTakeCfg *args);
// The keys of the clipboard `clip_read` put into the take `take` from the time `seconds`, and they alone stand
// selected. `nodes_read` has the `nodes_count` sorted nodes of `skeleton` that the paste goes onto. A key of a bone
// goes onto a bone of them, and a key of a `slot` onto a `slot`. A deform key or a sequence key goes onto an
// attachment.
//
// Keys of one record go onto each of the nodes of their kind. Keys of several records go in the order of the skeleton,
// those of the first record onto the first node. Where each of the nodes gave keys, or there is none, each key goes
// onto its own record. The answer is the count of the new keys, 0 where the take has no room
unsigned int r2d_skeleton_take_pasted(const R2dSkeletonTakeCfg *args);
// Separate of Spine for the tool `tool` on each bone of the set `bones_read`. The keys hold X and Y apart where
// `separate` is 1, and together where it is 0. The keys of the `slot` hold its color and its alpha the same way,
// REDDO2D_NONE for no `slot`. 1 where a key changed
int r2d_skeleton_take_separated(const R2dSkeletonTakeCfg *args);
// The take `take` written by `write` into `body_out`: the selected keys `shift` seconds on, or a scale by `factor` from
// the time `pivot`. `shape` is the handle mode of dopesheet.h. 1, or 0 where the pool or the write has no room, and the
// cell has then gone back
int r2d_skeleton_take_written(const R2dSkeletonTakeCfg *args);
// The line in the text of each selected key of `take_read` after a write, into `lines_out` in the order of the take. A
// key that the write deletes gives none, and so does a key that Shift carries. The answer is their count
unsigned int r2d_skeleton_take_lines(const R2dSkeletonTakeCfg *args);

// The curve `value` of the key whose statement is at `line` kept from `take_read` into `value_out`. 1, or 0 where the
// take has no such key
int r2d_skeleton_take_value_kept(const R2dSkeletonTakeCfg *args);
// the key of `value_read` in the take `take` given back its bytes and its values of the press
void r2d_skeleton_take_value_back(const R2dSkeletonTakeCfg *args);
// The curve of `value_read` in the take `take` given the value `number`. 1, or 0 where the new statement has no room
int r2d_skeleton_take_value_put(const R2dSkeletonTakeCfg *args);

struct R2dSkeletonTakeCfg
{
    R2dSkeletonTake *take;
    const R2dSkeletonTake *take_read;
    const Reddo2dSkeleton *skeleton;
    unsigned int animation;
    const char *text;
    unsigned int length;
    const unsigned int *lines_read;
    unsigned int lines_count;
    unsigned int *lines_out;
    const CellOwner *owner;
    unsigned int line;
    int carries;
    R2dSkeletonTakeKept *kept;
    const R2dSkeletonTakeKept *kept_read;
    double frames;
    int free;
    int wraps;
    double moving;
    double pivot;
    double shift;
    double loop_from;
    double loop_to;
    const R2dSkeletonBonesSet *set;
    unsigned int tool;
    unsigned int curve;
    unsigned int preset;
    R2dSkeletonTakeClip *clip;
    const R2dSkeletonTakeClip *clip_read;
    double seconds;
    const unsigned int *nodes_read;
    unsigned int nodes_count;
    const unsigned long long *bones_read;
    unsigned int slot;
    unsigned int separate;
    unsigned int write;
    double factor;
    unsigned int shape;
    R2dSkeletonTakeBody *body_out;
    unsigned int value;
    R2dSkeletonTakeValue *value_out;
    const R2dSkeletonTakeValue *value_read;
    double number;
};

typedef struct
{
    int (*filled)(const R2dSkeletonTakeCfg *args);
    unsigned int (*found)(const R2dSkeletonTakeCfg *args);
    void (*marked)(const R2dSkeletonTakeCfg *args);
    void (*carried)(const R2dSkeletonTakeCfg *args);
    int (*twinned)(const R2dSkeletonTakeCfg *args);
    void (*kept)(const R2dSkeletonTakeCfg *args);
    void (*restored)(const R2dSkeletonTakeCfg *args);
    double (*shift)(const R2dSkeletonTakeCfg *args);
    double (*factor)(const R2dSkeletonTakeCfg *args);
    int (*offset)(const R2dSkeletonTakeCfg *args);
    int (*adjusted)(const R2dSkeletonTakeCfg *args);
    int (*curved)(const R2dSkeletonTakeCfg *args);
    int (*shaped)(const R2dSkeletonTakeCfg *args);
    int (*copied)(const R2dSkeletonTakeCfg *args);
    unsigned int (*pasted)(const R2dSkeletonTakeCfg *args);
    int (*separated)(const R2dSkeletonTakeCfg *args);
    int (*written)(const R2dSkeletonTakeCfg *args);
    unsigned int (*lines)(const R2dSkeletonTakeCfg *args);
    int (*value_kept)(const R2dSkeletonTakeCfg *args);
    void (*value_back)(const R2dSkeletonTakeCfg *args);
    int (*value_put)(const R2dSkeletonTakeCfg *args);
} R2dSkeletonTakeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTakeNs, filled, found, marked, carried, twinned, kept, restored, shift, factor, offset,
                   adjusted, curved, shaped, copied, pasted, separated, written, lines, value_kept, value_back,
                   value_put);
EMBED_TABLE_STORAGE R2dSkeletonTakeNs r2d_skeleton_take EMBED_UNUSED = {
    .filled = r2d_skeleton_take_filled,
    .found = r2d_skeleton_take_found,
    .marked = r2d_skeleton_take_marked,
    .carried = r2d_skeleton_take_carried,
    .twinned = r2d_skeleton_take_twinned,
    .kept = r2d_skeleton_take_kept,
    .restored = r2d_skeleton_take_restored,
    .shift = r2d_skeleton_take_shift,
    .factor = r2d_skeleton_take_factor,
    .offset = r2d_skeleton_take_offset,
    .adjusted = r2d_skeleton_take_adjusted,
    .curved = r2d_skeleton_take_curved,
    .shaped = r2d_skeleton_take_shaped,
    .copied = r2d_skeleton_take_copied,
    .pasted = r2d_skeleton_take_pasted,
    .separated = r2d_skeleton_take_separated,
    .written = r2d_skeleton_take_written,
    .lines = r2d_skeleton_take_lines,
    .value_kept = r2d_skeleton_take_value_kept,
    .value_back = r2d_skeleton_take_value_back,
    .value_put = r2d_skeleton_take_value_put,
};

#endif
