// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_event.c: a key of an event put among the keys of a take, as the key button of an event of Spine puts one.
// The key holds each value of the event, and thus a new default in the setup pose leaves the key as it is. The volume
// and the balance go into the key of an event with an audio path
#include "dopesheet_internal.h"
#include "statement.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the group of the keys of the first event, past that of the draw order (dopesheet_order.c)
#define EVENT_GROUPS                                                                                                   \
    (REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES + 1u)
_Static_assert((EVENT_GROUPS + REDDO2D_EVENTS) <= (REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + 8192u),
               "dopesheet_event.c: the groups of the events stay under the groups of a paste");

// whether the key `key` is a key of the event of the put
static int dopesheet_event_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    return (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, args->event)) &&
           (key->timeline == REDDO2D_TIMELINE_EVENT);
}

// the statement of the key of the event of the put
static int dopesheet_event_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const Reddo2dEvent *const event = &args->skeleton_read->events[args->event];
    const double *const amounts = args->amounts_read;
    mmgr_line_put(out, "event ");
    statement_name_put(out, event->name);
    mmgr_line_put(out, " int ");
    statement_value_put(out, amounts[REDDO2D_EVENT_INT]);
    mmgr_line_put(out, " float ");
    statement_value_put(out, amounts[REDDO2D_EVENT_FLOAT]);
    mmgr_line_put(out, " string \"");
    (void)mmgr_line_put_n(out, args->string_read, args->string_length);
    mmgr_line_ch(out, '"');
    // the second of the two numbers of a text is its length
    if (event->text[(2u * REDDO2D_EVENT_AUDIO) + 1u] != 0u)
    {
        mmgr_line_put(out, " volume ");
        statement_value_put(out, amounts[REDDO2D_EVENT_VOLUME]);
        mmgr_line_put(out, " balance ");
        statement_value_put(out, amounts[REDDO2D_EVENT_BALANCE]);
    }
    mmgr_line_ch(out, '\n');
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_dopesheet_evented(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // a quoted word of the grammar has no escape, and thus it holds no quote and no line break
    if ((args->event >= skeleton->count.events) || (skeleton->fps <= 0.0) ||
        (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->string_read, .cap = args->string_length,
                    .other = "\"\r\n") != args->string_length))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_event_hit, dopesheet_event_put, REDDO2D_TIMELINE_EVENT);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    // the timeline of an event is the place of its first key in the animation, or a group of its own with no key yet
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    entry->group = EVENT_GROUPS + args->event;
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        entry->group = dopesheet_event_hit(args, &skeleton->keys[place]) ? place : entry->group;
    }
    // an event is at its key alone, and so its key has no curve
    entry->curves = 0u;
    return 1;
}
