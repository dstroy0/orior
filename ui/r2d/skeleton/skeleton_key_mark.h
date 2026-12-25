// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_mark.h: a mark for each key of an animation, and a name that finds a key again after an edit. The calls
// hold no state (skeleton_key_mark.c)
#ifndef R2D_SKELETON_KEY_MARK_H
#define R2D_SKELETON_KEY_MARK_H
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonKeyMarkCfg R2dSkeletonKeyMarkCfg;

// the mark of a key of the bone `bone_` at the frame `frame_` of the tool `tool_` and the axis `axis_`
#define R2D_SKELETON_BONE_MARK(bone_, frame_, tool_, axis_)                                                            \
    (((unsigned long long)(bone_) << 40u) | ((unsigned long long)(frame_) << 4u) |                                     \
     ((unsigned long long)(axis_) << 2u) | (unsigned long long)(tool_))
// The mark of a deform key of the attachment `attachment_` at the frame `frame_`. The top bit keeps it apart from the
// mark of each key of a bone
#define R2D_SKELETON_DEFORM_MARK(attachment_, frame_)                                                                  \
    ((1ULL << 63u) | ((unsigned long long)(attachment_) << 40u) | ((unsigned long long)(frame_) << 2u))
// The mark of a color key of the `slot` `slot_` at the frame `frame_`, of the timeline `timeline_`. The bit under the
// top one keeps it apart from the other marks
#define R2D_SKELETON_SLOT_MARK(slot_, frame_, timeline_)                                                               \
    ((1ULL << 62u) | ((unsigned long long)(slot_) << 40u) | ((unsigned long long)(frame_) << 5u) |                     \
     (unsigned long long)(timeline_))
_Static_assert((REDDO2D_ATTACHMENTS < (1u << 22u)) && (REDDO2D_BONES < (1u << 22u)) && (REDDO2D_SLOTS < (1u << 22u)) &&
                   (REDDO2D_TIMELINE_RGB2 < (1u << 5u)),
               "skeleton_key_mark.h: the marks of a path, of a bone and of a slot stand apart");

// The name of a key of the active animation. The line of its statement from 1 comes first. Then come its record,
// its timeline and its frame in one number. The name finds the key again after an edit moves its line
typedef struct
{
    unsigned int line;
    unsigned long long name;
} R2dSkeletonKeyName;

// A selected key before an edit: its name, its line, and 1 where a key after the edit has its name
typedef struct
{
    unsigned long long name;
    unsigned int line;
    unsigned int found;
} R2dSkeletonKeySelected;

// The marks of the keys of the animation `animation` of `skeleton_read` into `marks_out`, sorted, with their count as
// the answer. A key of a bone, a deform key and a color key have a mark. A key stands at its place in parts of a frame.
// The name of each key goes into `names_out`, in the order of the lines, and their count into `names_count_out`. Each
// table has `room` places. The sort takes a cell of `owner`, and with no cell the answer is 0
unsigned int r2d_skeleton_key_mark_made(const R2dSkeletonKeyMarkCfg *args);
// The keys of the `names` names at `names_read` whose line is one of the `lines` sorted lines at `lines_read`, into
// `selected_out`, sorted by name. The answer is their count, 0 where the pool has no room for the sort
unsigned int r2d_skeleton_key_mark_selected(const R2dSkeletonKeyMarkCfg *args);
// The lines after an edit of the `count` keys at `selected_out`, into the `room` lines at `lines_out`. The answer is
// their count. The names after the edit are the `names` ones at `names_read`. A key whose name went keeps its line
// where `stays` is 1 and a key stands at that line
unsigned int r2d_skeleton_key_mark_carried(const R2dSkeletonKeyMarkCfg *args);

struct R2dSkeletonKeyMarkCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    unsigned int room;
    unsigned long long *marks_out;
    R2dSkeletonKeyName *names_out;
    unsigned int *names_count_out;
    const R2dSkeletonKeyName *names_read;
    unsigned int names;
    const unsigned int *lines_read;
    unsigned int lines;
    R2dSkeletonKeySelected *selected_out;
    unsigned int count;
    int stays;
    unsigned int *lines_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*made)(const R2dSkeletonKeyMarkCfg *args);
    unsigned int (*selected)(const R2dSkeletonKeyMarkCfg *args);
    unsigned int (*carried)(const R2dSkeletonKeyMarkCfg *args);
} R2dSkeletonKeyMarkNs;
EMBED_TABLE_LAYOUT(R2dSkeletonKeyMarkNs, made, selected, carried);
EMBED_TABLE_STORAGE R2dSkeletonKeyMarkNs r2d_skeleton_key_mark EMBED_UNUSED = {
    .made = r2d_skeleton_key_mark_made,
    .selected = r2d_skeleton_key_mark_selected,
    .carried = r2d_skeleton_key_mark_carried,
};

#endif
