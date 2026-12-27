// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_previous.c: the keys before the keys that a caller names, each on its own timeline. A key goes into the
// answer where the next key of its timeline is one of the named keys. Thus each key goes into it once at most
#include "dopesheet.h"
#include "dopesheet_internal.h"

// 1 where the caller names the key `at`
static int previous_named(const Reddo2dDopesheetCfg *args, unsigned int at)
{
    return args->key_kept(args->kept_context, args->skeleton_read, &args->skeleton_read->keys[at]) != 0;
}

// 1 where the caller names a key of the next time of the draw order after the key `at`. The draw order has one
// timeline, and a key for each `slot` that moves at a time
static int previous_order_named(const Reddo2dDopesheetCfg *args, unsigned int at, unsigned int ended)
{
    const Reddo2dKey *const keys = args->skeleton_read->keys;
    unsigned int next = at + 1u;
    while ((next < ended) && (keys[next].timeline == keys[at].timeline) && (keys[next].time == keys[at].time))
    {
        next += 1u;
    }
    int named = 0;
    for (unsigned int key = next;
         (key < ended) && (keys[key].timeline == keys[at].timeline) && (keys[key].time == keys[next].time); key += 1u)
    {
        named = named || previous_named(args, key);
    }
    return named;
}

// The place of the next key of the timeline of the key `at`, or `ended` for none. The keys of all the events go by
// time, and thus keys of other events can stand between two keys of one event
static unsigned int previous_next(const Reddo2dKey *keys, unsigned int at, unsigned int ended)
{
    unsigned int next = at + 1u;
    while ((keys[at].timeline == REDDO2D_TIMELINE_EVENT) && (next < ended) &&
           (keys[next].timeline == keys[at].timeline) && (keys[next].target != keys[at].target))
    {
        next += 1u;
    }
    return ((next < ended) && dopesheet_same_timeline(&keys[at], &keys[next])) ? next : ended;
}

unsigned int reddo2d_dopesheet_previous(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dAnimation *const animation = &args->skeleton_read->animations[args->animation];
    const Reddo2dKey *const keys = args->skeleton_read->keys;
    const unsigned int ended = animation->first_key + animation->keys;
    unsigned int count = 0u;
    for (unsigned int at = animation->first_key; (at < ended) && (count < args->keys_room); at += 1u)
    {
        int before = 0;
        if (keys[at].timeline == REDDO2D_TIMELINE_DRAWORDER)
        {
            before = (args->unchanged == 0u) && previous_order_named(args, at, ended);
        }
        else
        {
            const unsigned int next = previous_next(keys, at, ended);
            before = (next < ended) && previous_named(args, next) &&
                     ((args->unchanged == 0u) || !EMBED_CALL(reddo2d_dopesheet_clean.joined, Reddo2dDopesheetCfg,
                                                             .skeleton_read = args->skeleton_read,
                                                             .from_read = &keys[at], .to_read = &keys[next]));
        }
        // a key that goes into no answer leaves its place to the next key
        args->lines_out[count] = keys[at].line;
        count += (unsigned int)(before != 0);
    }
    return count;
}
