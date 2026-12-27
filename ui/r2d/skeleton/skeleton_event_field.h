// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_event_field.h: the properties of an event. The calls read its values at a frame, and take the number or the
// text of a field. They hold no state (skeleton_event_field.c)
#ifndef R2D_SKELETON_EVENT_FIELD_H
#define R2D_SKELETON_EVENT_FIELD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_key_put.h"

typedef struct R2dSkeletonEventFieldCfg R2dSkeletonEventFieldCfg;

// The fields of the properties of an event, as Spine orders them, and their count
#define R2D_SKELETON_EVENT_INTEGER 0u
#define R2D_SKELETON_EVENT_FLOAT 1u
#define R2D_SKELETON_EVENT_STRING 2u
#define R2D_SKELETON_EVENT_AUDIO 3u
#define R2D_SKELETON_EVENT_VOLUME 4u
#define R2D_SKELETON_EVENT_BALANCE 5u
#define R2D_SKELETON_EVENT_FIELDS 6u
// the bytes of a value of a field in a statement at most: a long text, its two quotes and its end
#define R2D_SKELETON_EVENT_WORD (R2D_SKELETON_FIELD_LONG + 2u)

// The read of an event: the event, its values at the frame on show, its audio path and its line. `found` is 1 after a
// read that found it
typedef struct
{
    unsigned int event;
    int found;
    R2dSkeletonEventValues values;
    char audio[R2D_SKELETON_FIELD_LONG];
    unsigned int line;
} R2dSkeletonEventRead;

// The event of `read_out` in `skeleton_read`. A key of the event in the animation `animation` at the place `place`, in
// parts of a frame, gives its own values. REDDO2D_NONE for no animation gives those of the setup pose
void r2d_skeleton_event_field_read(const R2dSkeletonEventFieldCfg *args);
// the number of the field `field` in the values of an event, REDDO2D_EVENT_VALUES for a field with a text
unsigned int r2d_skeleton_event_field_amount(const R2dSkeletonEventFieldCfg *args);
// The number `number` of the field `field`, or the end of the range of the field where the number is past it
double r2d_skeleton_event_field_kept(const R2dSkeletonEventFieldCfg *args);
// The number that the `length` bytes at `text` give the field `field`, from the number `number` that it has, into
// `number_out`. 1, or 0 where the text gives no other number
int r2d_skeleton_event_field_typed(const R2dSkeletonEventFieldCfg *args);
// the number `number` of the field `field` after `steps` of its steps. A step of an integer is a whole one
double r2d_skeleton_event_field_stepped(const R2dSkeletonEventFieldCfg *args);
// The value of the field `field` for the statement of the event into the R2D_SKELETON_EVENT_WORD bytes at `word_out`.
// It is the number `number`, or the `length` bytes at `text`. The answer is EMBED_NULL for a value that has no key
// there: a number at its default, and an empty text
const char *r2d_skeleton_event_field_word(const R2dSkeletonEventFieldCfg *args);
// the key of the field `field` in the statement of an event
const char *r2d_skeleton_event_field_key(const R2dSkeletonEventFieldCfg *args);

struct R2dSkeletonEventFieldCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    unsigned int place;
    R2dSkeletonEventRead *read_out;
    unsigned int field;
    double number;
    const char *text;
    unsigned long long length;
    float steps;
    double *number_out;
    char *word_out;
};

typedef struct
{
    void (*read)(const R2dSkeletonEventFieldCfg *args);
    unsigned int (*amount)(const R2dSkeletonEventFieldCfg *args);
    double (*kept)(const R2dSkeletonEventFieldCfg *args);
    int (*typed)(const R2dSkeletonEventFieldCfg *args);
    double (*stepped)(const R2dSkeletonEventFieldCfg *args);
    const char *(*word)(const R2dSkeletonEventFieldCfg *args);
    const char *(*key)(const R2dSkeletonEventFieldCfg *args);
} R2dSkeletonEventFieldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonEventFieldNs, read, amount, kept, typed, stepped, word, key);
EMBED_TABLE_STORAGE R2dSkeletonEventFieldNs r2d_skeleton_event_field EMBED_UNUSED = {
    .read = r2d_skeleton_event_field_read,
    .amount = r2d_skeleton_event_field_amount,
    .kept = r2d_skeleton_event_field_kept,
    .typed = r2d_skeleton_event_field_typed,
    .stepped = r2d_skeleton_event_field_stepped,
    .word = r2d_skeleton_event_field_word,
    .key = r2d_skeleton_event_field_key,
};

#endif
