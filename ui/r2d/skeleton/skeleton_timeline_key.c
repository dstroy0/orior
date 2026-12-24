// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_timeline_key.c: the keys of one timeline of an animation, sorted by their record and their frame
#include "skeleton_timeline_key.h"

#include "skeleton_sorted.h"

// the record of the key `key` over its frame, in one word
static unsigned long long key_word(const R2dSkeletonTimelineKey *key)
{
    return ((unsigned long long)key->target << 32u) | key->frame;
}

// the order of two keys, by their record, then their frame, then their place in the text
static int key_order(const void *left, const void *right)
{
    const R2dSkeletonTimelineKey *const one = (const R2dSkeletonTimelineKey *)left;
    const R2dSkeletonTimelineKey *const other = (const R2dSkeletonTimelineKey *)right;
    const unsigned long long mine = key_word(one);
    const unsigned long long theirs = key_word(other);
    const int words = (int)(mine > theirs) - (int)(mine < theirs);
    return (words != 0) ? words : ((int)(one->place > other->place) - (int)(one->place < other->place));
}

unsigned int r2d_skeleton_timeline_key_sorted(const R2dSkeletonTimelineKeyCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = args->keys, .count = args->count,
                      .bytes = sizeof(R2dSkeletonTimelineKey), .order = key_order, .owner = args->owner);
}

// The count of the sorted keys of `args` before the record `target` and the frame `frame`. The keys at that frame count
// too with `through` at 1
static unsigned int keys_before(const R2dSkeletonTimelineKeyCfg *args, int through)
{
    const unsigned long long asked = ((unsigned long long)args->target << 32u) | args->frame;
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const unsigned long long own = key_word(&args->keys_read[middle]);
        const int before = (own < asked) || (through && (own == asked));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

const R2dSkeletonTimelineKey *r2d_skeleton_timeline_key_last(const R2dSkeletonTimelineKeyCfg *args)
{
    const unsigned int before = keys_before(args, 1);
    const R2dSkeletonTimelineKey *const key = (before != 0u) ? &args->keys_read[before - 1u] : NULL;
    return ((key != NULL) && (key->target == args->target)) ? key : NULL;
}

int r2d_skeleton_timeline_key_held(const R2dSkeletonTimelineKeyCfg *args)
{
    const unsigned int first = keys_before(args, 0);
    // the first key is at or after the frame, and so the difference is 0 or more
    return (first < args->count) && (args->keys_read[first].target == args->target) &&
           ((args->keys_read[first].frame - args->frame) < args->parts);
}
