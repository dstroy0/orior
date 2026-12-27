// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_pick.c: the selection of the keys of the Dopesheet
#include "skeleton_sheet_pick.h"

#include "skeleton_sorted.h"

#include "memoria_operor/memoria_operor.h"

// 1 where the `count` sorted lines at `lines` have the line `line`
static int pick_held(const unsigned int *lines, unsigned int count, unsigned int line)
{
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = lines, .count = count,
                      .bytes = EMBED_SIZEOF(unsigned int), .name = line);
}

unsigned int r2d_skeleton_sheet_pick_row(const R2dSkeletonSheetPickCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &args->rows_read[row];
        found = ((args->at >= held->first) && ((args->at - held->first) < held->keys)) ? row : found;
    }
    return found;
}

unsigned int r2d_skeleton_sheet_pick_under(const R2dSkeletonSheetPickCfg *args)
{
    const unsigned int row = r2d_skeleton_sheet_pick_row(args);
    if (row == REDDO2D_NONE)
    {
        return 0u;
    }
    const R2dSkeletonSheetRow *const held = &args->rows_read[row];
    const R2dSkeletonSheetKey *const pressed = &args->keys_read[args->at];
    unsigned int count = 0u;
    for (unsigned int at = held->first; at < (held->first + held->keys); at += 1u)
    {
        const R2dSkeletonSheetKey *const key = &args->keys_read[at];
        // a key at another place leaves its place to the next key
        args->lines_out[count] = key->line;
        count += (unsigned int)((key->frame == pressed->frame) && (key->part == pressed->part));
    }
    return EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->lines_out, .count = count,
                      .owner = args->owner);
}

unsigned int r2d_skeleton_sheet_pick_chosen(const R2dSkeletonSheetPickCfg *args)
{
    const unsigned int before = (!args->adds && !args->held) ? 0u : args->picked;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < before; at += 1u)
    {
        const unsigned int line = args->lines_out[at];
        args->lines_out[kept] = line;
        kept += (unsigned int)!pick_held(args->under_read, args->under, line);
    }
    // the selection holds only the lines of keys, each once, and thus the keys outside it have room
    const unsigned int joined = (args->adds && args->held) ? 0u : args->under;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->lines_out[kept], .src = args->under_read,
               .bytes = (embed_word)joined * EMBED_SIZEOF(unsigned int));
    return kept + joined;
}

unsigned int r2d_skeleton_sheet_pick_all(const R2dSkeletonSheetPickCfg *args)
{
    const int anchored = args->at < args->count;
    const unsigned int start = anchored ? args->rows_read[args->at].first : 0u;
    const unsigned int keys = anchored ? args->rows_read[args->at].keys : 0u;
    int whole = 1;
    for (unsigned int at = 0u; at < keys; at += 1u)
    {
        whole = whole && (args->keys_read[start + at].selected != 0u);
    }
    // a row with each key in the selection, or no row, gives each key
    const unsigned int first = whole ? 0u : start;
    const unsigned int count = whole ? args->key_count : keys;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        args->lines_out[at] = args->keys_read[first + at].line;
    }
    return count;
}

unsigned int r2d_skeleton_sheet_pick_swept(const R2dSkeletonSheetPickCfg *args)
{
    unsigned int count = 0u;
    args->ends_out[0] = 3.0e38f;
    args->ends_out[1] = -3.0e38f;
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &args->rows_read[row];
        // a row of the Dopesheet is far inside the places of a float
        const int crossed = (args->box.top < (float)(row + 1u)) && (args->box.bottom > (float)row);
        for (unsigned int at = held->first; at < (held->first + held->keys); at += 1u)
        {
            const R2dSkeletonSheetKey *const key = &args->keys_read[at];
            const float stands = r2d_skeleton_key_frames(key);
            const int inside = crossed && (args->box.left <= stands) && (stands <= args->box.right);
            args->ends_out[0] = (inside && (stands < args->ends_out[0])) ? stands : args->ends_out[0];
            args->ends_out[1] = (inside && (stands > args->ends_out[1])) ? stands : args->ends_out[1];
            // each key adds its line once at most, and the keys fit the selection
            args->lines_out[count] = key->line;
            count += (unsigned int)(inside || pick_held(args->under_read, args->under, key->line));
        }
    }
    return count;
}
