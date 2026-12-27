// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_timeline_key.h: the keys of one timeline of an animation, sorted by their record and their frame. A search
// gives the key that a record has at a frame. The calls hold no state (skeleton_timeline_key.c)
#ifndef R2D_SKELETON_TIMELINE_KEY_H
#define R2D_SKELETON_TIMELINE_KEY_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

// a key: the place of its record in the table, its frame, its place in the order of the text, and its value
typedef struct
{
    unsigned int target;
    unsigned int frame;
    unsigned int place;
    unsigned int value;
} R2dSkeletonTimelineKey;

typedef struct R2dSkeletonTimelineKeyCfg R2dSkeletonTimelineKeyCfg;

// The `count` keys at `keys` sorted by their record, then their frame, then their place, with the room of the sort from
// `owner`. The answer is their count, 0 where the pool has no room
unsigned int r2d_skeleton_timeline_key_sorted(const R2dSkeletonTimelineKeyCfg *args);
// The keys of the timeline `timeline` in the animation `animation` of `skeleton_read` into the `count` keys at `keys`,
// sorted. The value of a key of `inherit` is its code, and that of another key is 0. The answer is their count
unsigned int r2d_skeleton_timeline_key_read(const R2dSkeletonTimelineKeyCfg *args);
// the last one of the `count` sorted keys at `keys_read` of the record `target` up to `frame`, or EMBED_NULL
const R2dSkeletonTimelineKey *r2d_skeleton_timeline_key_last(const R2dSkeletonTimelineKeyCfg *args);
// 1 where the record `target` has a key at `frame`, or in the `parts` parts from it
int r2d_skeleton_timeline_key_held(const R2dSkeletonTimelineKeyCfg *args);

struct R2dSkeletonTimelineKeyCfg
{
    R2dSkeletonTimelineKey *keys;
    const R2dSkeletonTimelineKey *keys_read;
    unsigned int count;
    const CellOwner *owner;
    unsigned int target;
    unsigned int frame;
    unsigned int parts;
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    unsigned int timeline;
};

typedef struct
{
    unsigned int (*sorted)(const R2dSkeletonTimelineKeyCfg *args);
    unsigned int (*read)(const R2dSkeletonTimelineKeyCfg *args);
    const R2dSkeletonTimelineKey *(*last)(const R2dSkeletonTimelineKeyCfg *args);
    int (*held)(const R2dSkeletonTimelineKeyCfg *args);
} R2dSkeletonTimelineKeyNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTimelineKeyNs, sorted, read, last, held);
EMBED_TABLE_STORAGE R2dSkeletonTimelineKeyNs r2d_skeleton_timeline_key EMBED_UNUSED = {
    .sorted = r2d_skeleton_timeline_key_sorted,
    .read = r2d_skeleton_timeline_key_read,
    .last = r2d_skeleton_timeline_key_last,
    .held = r2d_skeleton_timeline_key_held,
};

#endif
