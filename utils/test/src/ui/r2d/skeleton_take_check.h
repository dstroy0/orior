// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take_check.h: a take with each key of an animation, and the body that a write of its keys gives. A text
// fills the take with no view. The checks of the changes of a take compare that body
#ifndef SKELETON_TAKE_CHECK_H
#define SKELETON_TAKE_CHECK_H
#include "../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sorted.h"
#include "../../../../../ui/r2d/skeleton/skeleton_take.h"
#include "../cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

// the bytes of a body of a check at most
#define TAKE_CHECK_BYTES 8192u

// the body of the text that filled the take, and the body of the last write with its length
static Reddo2dDopesheetBody s_take_body;
static char s_take_written[TAKE_CHECK_BYTES];
static unsigned int s_take_length;

// The take `take` filled with each key of the first animation of `skeleton`, from the `length` bytes at `text`. Each
// key with a line of the `count` sorted lines at `lines` stands selected. 1, or 0 where the body does not go in
static int take_filled(R2dSkeletonTake *take, const Reddo2dSkeleton *skeleton, const char *text, unsigned int length,
                       const unsigned int *lines, unsigned int count)
{
    *take = (R2dSkeletonTake){.fps = skeleton->fps};
    take->duration = skeleton->animations[0].duration;
    take->least = take->duration;
    if (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = 0u,
                   .text = text, .length = length, .body_out = &s_take_body, .entries_out = take->entries,
                   .entries_room = R2D_SKELETON_TAKE_KEYS, .entries_count_out = &take->count,
                   .owner = g_view_owner) != REDDO2D_READ)
    {
        return 0;
    }
    take->length = s_take_body.bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->text, .src = text + s_take_body.from, .bytes = s_take_body.bytes);
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &take->entries[at];
        // a search gives 1 or 0
        entry->selected =
            (unsigned int)EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = lines, .count = count,
                                     .bytes = EMBED_SIZEOF(unsigned int), .name = entry->statement);
        take->least = ((entry->selected != 0u) && (entry->time < take->least)) ? entry->time : take->least;
    }
    return 1;
}

// The keys of `take` written with the selected ones `shift` seconds on: 1, or 0 where the body has no room. Each key
// gets its line in the text
static int take_written(R2dSkeletonTake *take, double shift)
{
    VerbaLinea out = mmgr_line_over(s_take_written, EMBED_SIZEOF(s_take_written));
    unsigned int lines = 0u;
    const int written =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &s_take_body, .text = take->text,
                   .entries = take->entries, .entries_count = take->count, .write = REDDO2D_DOPESHEET_MOVED,
                   .shift = shift, .factor = 1.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    // the body is below TAKE_CHECK_BYTES bytes
    s_take_length = (unsigned int)out.at;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        unsigned int *const line = &take->entries[at].line;
        *line += (*line != REDDO2D_NONE) ? s_take_body.line : 0u;
    }
    return written && mmgr_line_ok(&out);
}

#endif
