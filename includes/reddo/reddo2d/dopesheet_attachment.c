// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_attachment.c: an attachment key of a `slot` put among the keys of a take. Spine keys the attachment that a
// `slot` shows in animate mode thus. A key with no name in its brackets shows none
#include "dopesheet_internal.h"

// whether the key `key` is an attachment key of the `slot` of the put
static int dopesheet_attachment_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const unsigned int target = (REDDO2D_SKELETON_SLOT << 24u) | args->slot;
    return (key->target == target) && (key->timeline == REDDO2D_TIMELINE_ATTACHMENT);
}

// the statement of the attachment key of the put
static int dopesheet_attachment_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    statement_name_put(out, skeleton->slots[args->slot].name);
    mmgr_line_put(out, ".attachment(");
    if (args->attachment != REDDO2D_NONE)
    {
        statement_name_put(out, skeleton->attachments[args->attachment].name);
    }
    mmgr_line_put(out, ")\n");
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

// The group of the attachment timeline of the put. It is the place of the first key of that timeline in the animation.
// A timeline with no key yet gets a group past those of the deform keys (dopesheet_deform.c)
static unsigned int dopesheet_attachment_group(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    unsigned int group = REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + REDDO2D_SLOTS + args->slot;
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        group = dopesheet_attachment_hit(args, &skeleton->keys[place]) ? place : group;
    }
    return group;
}

int reddo2d_dopesheet_attached(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int shows = args->attachment != REDDO2D_NONE;
    if ((args->slot >= skeleton->count.slots) || (shows && (args->attachment >= skeleton->count.attachments)) ||
        (skeleton->fps <= 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_attachment_hit, dopesheet_attachment_put, REDDO2D_TIMELINE_ATTACHMENT);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    entry->group = dopesheet_attachment_group(args);
    // an attachment changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}
