// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_skin.c: New Skin of Spine. The new skin takes the name `skin`, or `skin` and the first number from 2 that no
// other thing has. Its block has no keys and no attachments.
//
// The block goes after the last skin, before the next statement of the file. A skeleton with no skin takes the block
// before its first constraint, event or animation. Where no such statement follows, the block goes at the end
#include "edit.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include <stddef.h>

// the stem of the name of a new skin, as Spine names a new skin
#define SKIN_STEM "skin"

// The first line of a statement in `records` past the line `after` and before the line `before`, else `before`. Each
// record is `size` bytes, and its line is at `line_at` bytes from its start
static unsigned int skin_line_next(const void *records, unsigned int count, size_t size, size_t line_at,
                                   unsigned int after, unsigned int before)
{
    const unsigned char *const bytes = (const unsigned char *)records;
    unsigned int next = before;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int line = 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line, .src = bytes + ((size_t)at * size) + line_at,
                   .bytes = sizeof(line));
        next = ((line > after) && (line < next)) ? line : next;
    }
    return next;
}

// The line before which the block of a new skin goes, from 1, and 0 for the end of the text
static unsigned int skin_line_found(const Reddo2dSkeleton *skeleton)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int skins = count->skins;
    const unsigned int after = (skins > 0u) ? skeleton->skins[skins - 1u].line : 0u;
    unsigned int next = 0xffffffffu;
    if (skins > 0u)
    {
        next = skin_line_next(skeleton->bones, count->bones, sizeof(Reddo2dBone), offsetof(Reddo2dBone, line), after,
                              next);
        next = skin_line_next(skeleton->slots, count->slots, sizeof(Reddo2dSlot), offsetof(Reddo2dSlot, line), after,
                              next);
        next = skin_line_next(skeleton->skins, skins, sizeof(Reddo2dSkin), offsetof(Reddo2dSkin, line), after, next);
    }
    next = skin_line_next(skeleton->constraints, count->constraints, sizeof(Reddo2dConstraint),
                          offsetof(Reddo2dConstraint, line), after, next);
    next = skin_line_next(skeleton->events, count->events, sizeof(Reddo2dEvent), offsetof(Reddo2dEvent, line), after,
                          next);
    next = skin_line_next(skeleton->animations, count->animations, sizeof(Reddo2dAnimation),
                          offsetof(Reddo2dAnimation, line), after, next);
    return (next != 0xffffffffu) ? next : 0u;
}

int reddo2d_edit_skin_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    // Each name of the file takes at most one of the names that the walk tries. Thus one past their count is free
    const unsigned int names =
        count->bones + count->slots + count->skins + count->constraints + count->events + count->animations + 1u;
    char name[REDDO2D_CHAIN_BYTES];
    int vacant = 0;
    for (unsigned int number = 1u; !vacant && (number <= names); number += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        (void)mmgr_line_put(&line, SKIN_STEM);
        if (number > 1u)
        {
            mmgr_line_decimal(&line, number, 1u);
        }
        vacant = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name) ==
                 REDDO2D_NONE;
    }
    if (!vacant)
    {
        return 0;
    }
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = sizeof(name)});
    const size_t put = mmgr_line_put(args->out, "skin ") + mmgr_line_put_n(args->out, name, length) +
                       mmgr_line_put(args->out, "\nend\n");
    *args->lines_out = skin_line_found(skeleton);
    // the block is the word, the name, a line break, `end` and a line break
    return put == (length + 10u);
}
