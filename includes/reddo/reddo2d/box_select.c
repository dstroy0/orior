// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// box_select.c: the box that a drag draws round things in a view, and what it selects
#include "box_select.h"

#include "../../base/arith/arith.h"

// the lines that stand for one curve of a path in the test of a box
#define CURVE_LINES 12u

Reddo2dSelectBox reddo2d_box_select_dragged(const Reddo2dBoxSelectCfg *args)
{
    return (Reddo2dSelectBox){
        .left = arith_min_f32(args->from[0], args->to[0]),
        .top = arith_min_f32(args->from[1], args->to[1]),
        .right = arith_max_f32(args->from[0], args->to[0]),
        .bottom = arith_max_f32(args->from[1], args->to[1]),
    };
}

void reddo2d_box_select_picked(const Reddo2dBoxSelectCfg *args)
{
    const Reddo2dSelectBox *const box = &args->box;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const float x = args->places_read[2u * at];
        const float y = args->places_read[(2u * at) + 1u];
        const int inside = (x >= box->left) && (x <= box->right) && (y >= box->top) && (y <= box->bottom);
        args->picks_out[at / 64u] |= (inside ? 1ULL : 0ULL) << (at % 64u);
    }
}

// A line from the place to the right crosses the sides of a polygon around it an odd count of times
int reddo2d_box_select_inside(const Reddo2dBoxSelectCfg *args)
{
    const float x = args->from[0];
    const float y = args->from[1];
    unsigned int crossed = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < args->count) ? (at + 1u) : 0u;
        const float x0 = args->places_read[2u * at];
        const float y0 = args->places_read[(2u * at) + 1u];
        const float x1 = args->places_read[2u * next];
        const float y1 = args->places_read[(2u * next) + 1u];
        const int spans = (y0 > y) != (y1 > y);
        // a side that spans the height of the place has two heights, and the divide is safe
        const float side = spans ? (x0 + ((y - y0) * (x1 - x0) / (y1 - y0))) : x;
        // each truth is 0 or 1
        crossed ^= (unsigned int)(spans && (side > x));
    }
    return crossed != 0u;
}

// 1 where the line from `from` to `to`, x and y of each, meets `box`. The two miss where the line is at one side of the
// box, or where the four corners are at one side of the line
static int line_meets(const float *from, const float *to, const Reddo2dSelectBox *box)
{
    const float across_ends[2] = {box->left, box->right};
    const float down_ends[2] = {box->top, box->bottom};
    const int beside = (arith_max_f32(from[0], to[0]) < box->left) || (arith_min_f32(from[0], to[0]) > box->right) ||
                       (arith_max_f32(from[1], to[1]) < box->top) || (arith_min_f32(from[1], to[1]) > box->bottom);
    const float across = to[0] - from[0];
    const float down = to[1] - from[1];
    unsigned int over = 0u;
    unsigned int under = 0u;
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const float x = across_ends[corner & 1u] - from[0];
        const float y = down_ends[corner >> 1u] - from[1];
        const float side = (across * y) - (down * x);
        // each truth is 0 or 1
        over += (unsigned int)(side > 0.0f);
        under += (unsigned int)(side < 0.0f);
    }
    return !beside && (over != 4u) && (under != 4u);
}

// 1 where the curve of a path from the knot at `places` to the next knot meets `box`. The knot and its handle come
// first, then the handle of the next knot and that knot
static int curve_meets(const float *places, const float *next, const Reddo2dSelectBox *box)
{
    float from[2] = {places[0], places[1]};
    int meets = 0;
    for (unsigned int line = 1u; !meets && (line <= CURVE_LINES); line += 1u)
    {
        const float part = (float)line / (float)CURVE_LINES;
        const float left = 1.0f - part;
        const float weights[4] = {left * left * left, 3.0f * left * left * part, 3.0f * left * part * part,
                                  part * part * part};
        const float to[2] = {
            (weights[0] * places[0]) + (weights[1] * places[2]) + (weights[2] * next[0]) + (weights[3] * next[2]),
            (weights[0] * places[1]) + (weights[1] * places[3]) + (weights[2] * next[1]) + (weights[3] * next[3])};
        meets = line_meets(from, to, box);
        from[0] = to[0];
        from[1] = to[1];
    }
    return meets;
}

int reddo2d_box_select_path(const Reddo2dBoxSelectCfg *args)
{
    const unsigned int knots = args->count / 3u;
    const unsigned int curves = ((args->closed != 0u) || (knots == 0u)) ? knots : (knots - 1u);
    int meets = 0;
    for (unsigned int knot = 0u; !meets && (knot < curves); knot += 1u)
    {
        const unsigned int next = ((knot + 1u) < knots) ? (knot + 1u) : 0u;
        meets = curve_meets(&args->places_read[(6u * knot) + 2u], &args->places_read[6u * next], &args->box);
    }
    return meets;
}

int reddo2d_box_select_polygon(const Reddo2dBoxSelectCfg *args)
{
    // a polygon that covers the box has its corner inside, and no side of it touches the box
    int meets = EMBED_CALL(reddo2d_box_select.inside, Reddo2dBoxSelectCfg, .places_read = args->places_read,
                           .count = args->count, .from = {args->box.left, args->box.top});
    for (unsigned int at = 0u; !meets && (at < args->count); at += 1u)
    {
        const unsigned int next = ((at + 1u) < args->count) ? (at + 1u) : 0u;
        meets = line_meets(&args->places_read[2u * at], &args->places_read[2u * next], &args->box);
    }
    return meets;
}
