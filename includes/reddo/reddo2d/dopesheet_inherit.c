// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_inherit.c: an `inherit` key of a bone put among the keys of a take. Spine keys the transform inheritance of
// a bone in animate mode thus. The bone inherits as the key has it, from that key to the next one
#include "dopesheet_internal.h"
#include "skeleton_internal.h"

// the codes of `inherit`
#define INHERIT_CODES 5u

// whether the key `key` is an `inherit` key of the bone of the put
static int dopesheet_inherit_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const unsigned int target = (REDDO2D_SKELETON_BONE << 24u) | args->bone;
    return (key->target == target) && (key->timeline == REDDO2D_TIMELINE_INHERIT);
}

// the statement of the `inherit` key of the put
static int dopesheet_inherit_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    statement_name_put(out, args->skeleton_read->bones[args->bone].name);
    mmgr_line_put(out, ".inherit(");
    mmgr_line_put(out, skeleton_words()[SKELETON_WORDS_INHERIT].words[args->inherit]);
    mmgr_line_put(out, ")\n");
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

// The group of the `inherit` timeline of the put. It is the place of the first key of that timeline in the animation.
// A timeline with no key yet gets a group past those of the attachment keys (dopesheet_attachment.c)
static unsigned int dopesheet_inherit_group(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    unsigned int group = REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + (2u * REDDO2D_SLOTS) + args->bone;
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        group = dopesheet_inherit_hit(args, &skeleton->keys[place]) ? place : group;
    }
    return group;
}

int reddo2d_dopesheet_inherited(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->bone >= skeleton->count.bones) || (args->inherit >= INHERIT_CODES) || (skeleton->fps <= 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_inherit_hit, dopesheet_inherit_put, REDDO2D_TIMELINE_INHERIT);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    entry->group = dopesheet_inherit_group(args);
    // an inherit changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}
