// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hull.c: the convex hull of a polygon as a wrap. From a corner, the next corner is the place with no other place to
// the left of the line to it. Of two places on one line, the farther one is the corner. A clip has a few places, and
// each step looks at each of them once
#include "hull.h"

unsigned int reddo2d_hull_first(const Reddo2dHullCfg *args)
{
    const float *const places = args->places_read;
    unsigned int first = 0u;
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        const float across = places[2u * at] - places[2u * first];
        const float down = places[(2u * at) + 1u] - places[(2u * first) + 1u];
        first = ((across < 0.0f) || ((across == 0.0f) && (down < 0.0f))) ? at : first;
    }
    return first;
}

unsigned int reddo2d_hull_next(const Reddo2dHullCfg *args)
{
    const float *const places = args->places_read;
    const float from_x = places[2u * args->at];
    const float from_y = places[(2u * args->at) + 1u];
    unsigned int next = args->at;
    float next_x = 0.0f;
    float next_y = 0.0f;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const float x = places[2u * at] - from_x;
        const float y = places[(2u * at) + 1u] - from_y;
        const float side = (next_x * y) - (next_y * x);
        const int farther = ((x * x) + (y * y)) > ((next_x * next_x) + (next_y * next_y));
        const int takes = (side < 0.0f) || ((side == 0.0f) && farther);
        next = takes ? at : next;
        next_x = takes ? x : next_x;
        next_y = takes ? y : next_y;
    }
    return next;
}
