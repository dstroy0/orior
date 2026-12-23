// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_event.c: New Event of Spine. The new event takes the name `event`, or `event` and the first number from 2 that
// no other thing has. Its statement has no keys, and thus each value takes its default.
//
// The statement goes after the last event. A skeleton with no event takes it before its first animation, and one with
// no animation at the end
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// the stem of the name of a new event
#define EVENT_STEM "event"

int reddo2d_edit_event_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    char name[REDDO2D_CHAIN_BYTES];
    if (!edit_name_free(skeleton, EVENT_STEM, 1u, name))
    {
        return 0;
    }
    mmgr_line_put(args->out, "event ");
    mmgr_line_put(args->out, name);
    mmgr_line_ch(args->out, '\n');
    // the read gives the events and the animations in the order of their lines
    const unsigned int animation = (skeleton->count.animations != 0u) ? skeleton->animations[0].line : 0u;
    *args->lines_out =
        (skeleton->count.events != 0u) ? (skeleton->events[skeleton->count.events - 1u].line + 1u) : animation;
    return mmgr_line_ok(args->out) ? 1 : 0;
}
