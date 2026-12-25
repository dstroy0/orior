// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_graph_row.c: the names and the dots of the rows of the Graph. A row whose `part` is 0 shows its name
#include "skeleton_graph_row.h"

unsigned int r2d_skeleton_graph_row_stepped(const R2dSkeletonGraphRowCfg *args)
{
    unsigned int at = (args->at < args->count) ? args->at : args->count;
    while ((at > 0u) && (at < args->count) && (args->rows[at].part != 0u))
    {
        at -= 1u;
    }
    for (long long left = args->steps; (left > 0LL) && (at < args->count); left -= 1LL)
    {
        at += 1u;
        while ((at < args->count) && (args->rows[at].part != 0u))
        {
            at += 1u;
        }
    }
    for (long long left = args->steps; (left < 0LL) && (at > 0u); left += 1LL)
    {
        at -= 1u;
        while ((at > 0u) && (args->rows[at].part != 0u))
        {
            at -= 1u;
        }
    }
    return at;
}

int r2d_skeleton_graph_row_dotted(const R2dSkeletonGraphRowCfg *args)
{
    return args->rows[args->at].timeline != REDDO2D_NONE;
}

unsigned int r2d_skeleton_graph_row_reached(const R2dSkeletonGraphRowCfg *args)
{
    const unsigned int kind = args->rows[args->at].kind;
    unsigned int end = (kind == REDDO2D_DOPESHEET_OVERVIEW) ? args->count : (args->at + 1u);
    while ((end < args->count) && (args->rows[end].kind == REDDO2D_DOPESHEET_TIMELINE) &&
           ((kind == REDDO2D_DOPESHEET_RECORD) || (args->rows[end].part != 0u)))
    {
        end += 1u;
    }
    return end;
}

int r2d_skeleton_graph_row_alone(const R2dSkeletonGraphRowCfg *args)
{
    const unsigned int end = r2d_skeleton_graph_row_reached(args);
    int alone = 1;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int reached = (at >= args->at) && (at < end);
        const int dotted = args->rows[at].timeline != REDDO2D_NONE;
        alone = alone && (!dotted || ((args->rows[at].shown != 0u) == reached));
    }
    return alone;
}
