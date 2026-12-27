// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_order.c: Bone Order Up and Bone Order Down of Spine. The bones draw in the order of their statements, and a
// later bone draws over an earlier one. A step puts a bone past the next one, or before the one before it.
//
// A bone comes after its parent in the text. Thus a step up takes the bones under the bone with it, where they would
// come before it. A step down stops at the parent. The statements take their new order on the same lines, and each
// other line of the text stays
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// 1 where the bone `bone` is `over` or is under it
static int bone_order_under(const Reddo2dSkeleton *skeleton, unsigned int bone, unsigned int over)
{
    unsigned int at = bone;
    while ((at != REDDO2D_NONE) && (at != over))
    {
        at = skeleton->bones[at].parent;
    }
    return at == over;
}

// 1 where `picks` has the bit of the bone `bone`
static int bone_order_picked(const unsigned long long *picks, unsigned int bone)
{
    return ((picks[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL;
}

// The bone at the place `from` of `order` put at the place `to` below it. Each bone between the two goes one place up
static void bone_order_put(unsigned int *order, unsigned int from, unsigned int to)
{
    const unsigned int moved = order[from];
    for (unsigned int place = from; place > to; place -= 1u)
    {
        order[place] = order[place - 1u];
    }
    order[to] = moved;
}

// One step of the bone `bone` in `order`, up for `keep` 0 of `args`. A picked bone passes no other picked bone
static void bone_order_stepped(const Reddo2dEditCfg *args, unsigned int *order, unsigned int bone)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int count = skeleton->count.bones;
    unsigned int place = 0u;
    while (order[place] != bone)
    {
        place += 1u;
    }
    if (args->keep != 0u)
    {
        const int goes = (place != 0u) && (order[place - 1u] != skeleton->bones[bone].parent) &&
                         !bone_order_picked(args->vertex_picks, order[place - 1u]);
        if (goes)
        {
            bone_order_put(order, place, place - 1u);
        }
        return;
    }
    unsigned int next = place + 1u;
    while ((next < count) && bone_order_under(skeleton, order[next], bone))
    {
        next += 1u;
    }
    if ((next < count) && !bone_order_picked(args->vertex_picks, order[next]))
    {
        // the next bone goes before this one and the bones under it
        bone_order_put(order, next, place);
    }
}

// The lines `first` to `last` of the text onto `out`, with the statements of the bones in the order `order`. Each bone
// that moves is on one of these lines
static void bone_order_written(const Reddo2dEditCfg *args, const unsigned int *order, unsigned int first,
                               unsigned int last)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    StatementLine statements[REDDO2D_BONES] = {{EMBED_NULL, 0u, 0u, 0u}};
    // the first walk finds the statement of each bone, and the second one writes the lines
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        unsigned int at = 0u;
        unsigned int next = 0u;
        for (unsigned int number = 1u; (at < args->length) && (number <= last); number += 1u)
        {
            const StatementLine line = statement_line(args->text, args->length, at);
            // the read gives the bones in the order of their lines
            const int own = (next < skeleton->count.bones) && (skeleton->bones[next].line == number);
            if (own && (pass == 0u))
            {
                statements[next] = line;
            }
            else if (own && (number >= first))
            {
                const StatementLine moved = statements[order[next]];
                (void)mmgr_line_put_n(args->out, moved.text, moved.length);
                mmgr_line_ch(args->out, '\n');
            }
            else if ((pass != 0u) && (number >= first))
            {
                (void)mmgr_line_put_n(args->out, args->text + at, line.next - at);
            }
            next += own ? 1u : 0u;
            at = line.next;
        }
    }
}

int reddo2d_edit_bones_stepped(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int count = skeleton->count.bones;
    unsigned int order[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = at;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the bone nearest to the end that the step goes to steps first, and thus the next one can take its place
        const unsigned int bone = (args->keep != 0u) ? at : (count - 1u - at);
        if (bone_order_picked(args->vertex_picks, bone))
        {
            bone_order_stepped(args, order, bone);
        }
    }
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->picks_out, .val = 0,
               .bytes = (REDDO2D_BONES / 64u) * EMBED_SIZEOF(unsigned long long));
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const unsigned int line = skeleton->bones[place].line;
        const int moves = order[place] != place;
        first = (moves && (line < first)) ? line : first;
        last = (moves && (line > last)) ? line : last;
        args->picks_out[place / 64u] |= (unsigned long long)bone_order_picked(args->vertex_picks, order[place])
                                        << (place % 64u);
        *args->lines_out = (order[place] == args->bone) ? line : *args->lines_out;
    }
    if (first == REDDO2D_NONE)
    {
        return 0;
    }
    bone_order_written(args, order, first, last);
    args->places_out[0] = first;
    args->places_out[1] = last + 1u;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}
