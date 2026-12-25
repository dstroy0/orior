// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_drawn_row.c: the rows under Draw Order in the tree
#include "skeleton_drawn_row.h"

unsigned int r2d_skeleton_drawn_row_end(const R2dSkeletonDrawnRowCfg *args)
{
    unsigned int end = (args->first < args->count) ? (args->first + 1u) : args->count;
    while ((end < args->count) && (args->rows_read[end].kind != REDDO2D_TREE_GROUP))
    {
        end += 1u;
    }
    return end;
}

// the count of the slots from the row of Draw Order to the row `row`
static unsigned int drawn_before(const R2dSkeletonDrawnRowCfg *args, unsigned int row)
{
    unsigned int slots = 0u;
    for (unsigned int at = args->first; (at < row) && (at < args->count); at += 1u)
    {
        slots += (args->rows_read[at].kind == REDDO2D_TREE_DRAWN) ? 1u : 0u;
    }
    return slots;
}

unsigned int r2d_skeleton_drawn_row_before(const R2dSkeletonDrawnRowCfg *args)
{
    return drawn_before(args, args->row);
}

unsigned int r2d_skeleton_drawn_row_at(const R2dSkeletonDrawnRowCfg *args)
{
    unsigned int over = 0u;
    unsigned int row = args->first;
    while ((row < args->count) && ((args->rows_read[row].kind != REDDO2D_TREE_DRAWN) || (over != args->place)))
    {
        over += (args->rows_read[row].kind == REDDO2D_TREE_DRAWN) ? 1u : 0u;
        row += 1u;
    }
    return (row < args->count) ? row : args->count;
}

R2dSkeletonDrawnRun r2d_skeleton_drawn_row_run(const R2dSkeletonDrawnRowCfg *args)
{
    unsigned int end = args->row + 1u;
    while ((end < args->count) && (args->rows_read[end].depth > args->rows_read[args->row].depth))
    {
        end += 1u;
    }
    const unsigned int from = drawn_before(args, args->row);
    return (R2dSkeletonDrawnRun){.from = from, .count = drawn_before(args, end) - from};
}

void r2d_skeleton_drawn_row_ordered(const R2dSkeletonDrawnRowCfg *args)
{
    const unsigned int first = args->first + 1u;
    // the row of each `slot` now
    unsigned int rows[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < args->slots; at += 1u)
    {
        rows[args->places[first + at]] = first + at;
    }
    // the `slot` in front stands first. Each `slot` goes to its row, and the `slot` that was there takes its old row
    for (unsigned int at = 0u; at < args->slots; at += 1u)
    {
        const unsigned int slot = args->order_read[args->slots - 1u - at];
        const unsigned int from = rows[slot];
        const unsigned int to = first + at;
        const unsigned int other = args->places[to];
        if (from != to)
        {
            const R2dSkeletonTreeRow row = args->rows[to];
            args->rows[to] = args->rows[from];
            args->rows[from] = row;
            args->places[to] = slot;
            args->places[from] = other;
            rows[slot] = to;
            rows[other] = from;
        }
    }
}
