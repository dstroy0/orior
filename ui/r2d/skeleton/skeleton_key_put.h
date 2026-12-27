// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_put.h: the keys of the changes of a pose put into the take of an animation. Each call reads the changes
// that its caller gives and holds no state (skeleton_key_put.c)
#ifndef R2D_SKELETON_KEY_PUT_H
#define R2D_SKELETON_KEY_PUT_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/pose.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_take.h"

// the axis of the bone timeline `timeline_`: 0 for both, 1 for X and 2 for Y
#define R2D_SKELETON_KEY_AXIS(timeline_) (((timeline_) == REDDO2D_TIMELINE_ROTATE) ? 0u : (((timeline_) - 1u) % 3u))
_Static_assert((R2D_SKELETON_KEY_AXIS(REDDO2D_TIMELINE_TRANSLATE) == 0u) &&
                   (R2D_SKELETON_KEY_AXIS(REDDO2D_TIMELINE_TRANSLATE_Y) == 2u) &&
                   (R2D_SKELETON_KEY_AXIS(REDDO2D_TIMELINE_SCALE) == 0u) &&
                   (R2D_SKELETON_KEY_AXIS(REDDO2D_TIMELINE_SHEAR_X) == 1u) &&
                   (R2D_SKELETON_KEY_AXIS(REDDO2D_TIMELINE_SHEAR_Y) == 2u),
               "skeleton_key_put.h: the timelines of X and of Y follow the timeline of both");

// the two parts of the color of a `slot`, and the channels of a color with its alpha and its dark color
#define R2D_SKELETON_SLOT_COLOR 0u
#define R2D_SKELETON_SLOT_ALPHA 1u
#define R2D_SKELETON_SLOT_PARTS 2u
#define R2D_SKELETON_SLOT_CHANNELS 7u
// the values of a key of a sequence
#define R2D_SKELETON_SEQUENCE_VALUES (REDDO2D_SEQUENCE_DELAY + 1u)
// the bytes of the string of an event at most
#define R2D_SKELETON_EVENT_BYTES 256u
// the bytes of the text of a long field, with its end
#define R2D_SKELETON_FIELD_LONG R2D_SKELETON_EVENT_BYTES

// The values of an event: its numbers at REDDO2D_EVENT_INT to REDDO2D_EVENT_BALANCE, and its string with a 0 at its
// end. `whole` is 0 for a string past the room, which no edit takes
typedef struct
{
    double amounts[REDDO2D_EVENT_VALUES];
    char string[R2D_SKELETON_EVENT_BYTES];
    int whole;
} R2dSkeletonEventValues;

// an event with a change: its place, its values, and 1 where the next put of keys keys it
typedef struct
{
    unsigned int event;
    unsigned int keying;
    R2dSkeletonEventValues values;
} R2dSkeletonEventChange;

typedef struct R2dSkeletonKeyPutCfg R2dSkeletonKeyPutCfg;

// Each put gives a key to each change with a bit in `bits_read` or `keying`, at the frame `frame` and the part `part`
// after it. The keys go into the take `take` of the animation `animation` of `skeleton`. A put with a key sets `any` to
// 1. The answer is 1, or 0 where the take has no room.
//
// `skeleton` can have the keys of that frame alone. `whole` then has each key, with its animation `whole_animation`. It
// is EMBED_NULL where `skeleton` has them
//
// the local values of each bone in `pose`, on the timelines whose bits `timelines` holds for the bone
int r2d_skeleton_key_put_bones(const R2dSkeletonKeyPutCfg *args);
// the vertices of each attachment, from the table `deforms` of skeleton_deform.h
int r2d_skeleton_key_put_deforms(const R2dSkeletonKeyPutCfg *args);
// the attachment of each `slot`, from its place in `places_read`
int r2d_skeleton_key_put_attachments(const R2dSkeletonKeyPutCfg *args);
// the code of Inherit of each bone, from its place in `places_read`
int r2d_skeleton_key_put_inherits(const R2dSkeletonKeyPutCfg *args);
// The color of each `slot` in `pose`. `keying` holds the bits of its parts, and `faded` is not 0 where the keys of the
// `slot` hold its color and its alpha apart
int r2d_skeleton_key_put_colors(const R2dSkeletonKeyPutCfg *args);
// the draw order at `places_read`, EMBED_NULL for no change of it. The next one keys the `count` slots at
// `places_read`, the slots of a folder in their order
int r2d_skeleton_key_put_order(const R2dSkeletonKeyPutCfg *args);
int r2d_skeleton_key_put_folder(const R2dSkeletonKeyPutCfg *args);
// each of the `count` changes of events at `events`
int r2d_skeleton_key_put_events(const R2dSkeletonKeyPutCfg *args);
// the values of each constraint at `values_read`, on the timelines whose bits `keying` holds from REDDO2D_TIMELINE_MIX
int r2d_skeleton_key_put_constraints(const R2dSkeletonKeyPutCfg *args);
// the sequence of each attachment, from its values at `sequences`
int r2d_skeleton_key_put_sequences(const R2dSkeletonKeyPutCfg *args);

// The bits of the timelines that key the values `changed` of a bone. A tool with its bit in `apart` keys X alone, Y
// alone, or each of them, and another tool keys both as one
unsigned int r2d_skeleton_key_put_timelines(const R2dSkeletonKeyPutCfg *args);
// the bits of the tools whose values are among the values `changed` of a bone
unsigned int r2d_skeleton_key_put_tools(const R2dSkeletonKeyPutCfg *args);
// the bits of the values of a bone that the keys of the timelines `changed` hold
unsigned int r2d_skeleton_key_put_values(const R2dSkeletonKeyPutCfg *args);
// The bits of the timelines of each bone added to `timelines`, from the keys of the animation with a line of the
// `count` sorted lines at `places_read`. A key of a `slot` or of a constraint adds nothing
void r2d_skeleton_key_put_lines(const R2dSkeletonKeyPutCfg *args);
// The timeline of the keys of the part `changed` of the color of the `slot` `at`, with the parts apart where `apart` is
// not 0. The dark color goes with the color. An animation whose keys of the `slot` have no dark color keeps its
// timeline
unsigned int r2d_skeleton_key_put_color_timeline(const R2dSkeletonKeyPutCfg *args);

struct R2dSkeletonKeyPutCfg
{
    R2dSkeletonTake *take;
    const Reddo2dSkeleton *skeleton;
    unsigned int animation;
    const Reddo2dSkeleton *whole;
    unsigned int whole_animation;
    unsigned int frame;
    unsigned int part;
    const Reddo2dPose *pose;
    unsigned int *any;
    unsigned int *timelines;
    const unsigned long long *bits_read;
    const unsigned int *keying;
    const unsigned int *places_read;
    const unsigned int *faded;
    const float *deforms;
    const R2dSkeletonEventChange *events;
    unsigned int count;
    const float (*values_read)[REDDO2D_CONSTRAINT_VALUES];
    const double (*sequences)[R2D_SKELETON_SEQUENCE_VALUES];
    unsigned int changed;
    unsigned int apart;
    unsigned int at;
};

typedef struct
{
    int (*bones)(const R2dSkeletonKeyPutCfg *args);
    int (*deforms)(const R2dSkeletonKeyPutCfg *args);
    int (*attachments)(const R2dSkeletonKeyPutCfg *args);
    int (*inherits)(const R2dSkeletonKeyPutCfg *args);
    int (*colors)(const R2dSkeletonKeyPutCfg *args);
    int (*order)(const R2dSkeletonKeyPutCfg *args);
    int (*folder)(const R2dSkeletonKeyPutCfg *args);
    int (*events)(const R2dSkeletonKeyPutCfg *args);
    int (*constraints)(const R2dSkeletonKeyPutCfg *args);
    int (*sequences)(const R2dSkeletonKeyPutCfg *args);
    unsigned int (*timelines)(const R2dSkeletonKeyPutCfg *args);
    unsigned int (*tools)(const R2dSkeletonKeyPutCfg *args);
    unsigned int (*values)(const R2dSkeletonKeyPutCfg *args);
    void (*lines)(const R2dSkeletonKeyPutCfg *args);
    unsigned int (*color_timeline)(const R2dSkeletonKeyPutCfg *args);
} R2dSkeletonKeyPutNs;
EMBED_TABLE_LAYOUT(R2dSkeletonKeyPutNs, bones, deforms, attachments, inherits, colors, order, folder, events,
                   constraints, sequences, timelines, tools, values, lines, color_timeline);
EMBED_TABLE_STORAGE R2dSkeletonKeyPutNs r2d_skeleton_key_put EMBED_UNUSED = {
    .bones = r2d_skeleton_key_put_bones,
    .deforms = r2d_skeleton_key_put_deforms,
    .attachments = r2d_skeleton_key_put_attachments,
    .inherits = r2d_skeleton_key_put_inherits,
    .colors = r2d_skeleton_key_put_colors,
    .order = r2d_skeleton_key_put_order,
    .folder = r2d_skeleton_key_put_folder,
    .events = r2d_skeleton_key_put_events,
    .constraints = r2d_skeleton_key_put_constraints,
    .sequences = r2d_skeleton_key_put_sequences,
    .timelines = r2d_skeleton_key_put_timelines,
    .tools = r2d_skeleton_key_put_tools,
    .values = r2d_skeleton_key_put_values,
    .lines = r2d_skeleton_key_put_lines,
    .color_timeline = r2d_skeleton_key_put_color_timeline,
};

#endif
