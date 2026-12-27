// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_trace.c: Trace of the edit mode of a mesh in Spine. It begins with the outline of the pixels of the image
// (edit_mesh_outline.c), and takes corners away until the count of Detail stays.
//
// Each step makes the polygon larger, and so the hull never cuts off a pixel. A corner that goes into the polygon can
// go. The hull then goes straight between the corners beside it. Two corners that go out can become one, where the
// lines on the two sides of them meet. The step that adds the least area goes first.
//
// The steps keep the lines of the pixels, which are level and upright. Between them, each corner that goes out slides
// along its two sides, until the side after it touches the outline. The hull thus lies close to the image.
//
// Refinement repeats the last steps with a small change of each area, and the hull with the least area stays
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the most corners of an outline, and the corners that each try of Refinement begins with
#define TRACE_CORNERS 4096u
#define TRACE_TRIES_FROM 256u
_Static_assert(TRACE_TRIES_FROM <= TRACE_CORNERS, "edit_mesh_trace.c: a try takes its corners from the outline");
// the vertices of a hull at Detail 0, and those that Detail 100 adds
#define TRACE_LEAST 4u
#define TRACE_ADDS 60u
_Static_assert((TRACE_LEAST + TRACE_ADDS) <= REDDO2D_EDIT_VERTICES, "edit_mesh_trace.c: a hull is inside the bound");
_Static_assert((TRACE_LEAST + TRACE_ADDS) <= TRACE_TRIES_FROM, "edit_mesh_trace.c: a try ends with fewer corners");
// the area of a step that is not there, and the area below which a step changes nothing that shows
#define TRACE_NEVER 1.0e30
#define TRACE_FREE 1.0e-9
// the part of an area that a try can add to it
#define TRACE_CHANGE 0.5
// The corners of a try come down in steps, from TRACE_STEPS times the count of the vertices, and by a half each time.
// The corners slide after each step, TRACE_SLIDES times round the polygon at most
#define TRACE_STEPS 4u
#define TRACE_SLIDES 8u
// the least share of a side that a corner slides along it
#define TRACE_STILL 1.0e-6
// the area by which a place can be outside of a triangle and count as inside
#define TRACE_NEAR 1.0e-6
// the middle of Concavity, where the two steps have the same priority
#define TRACE_MIDDLE 50.0

// A corner of the polygon: its place, the place that its step gives it, and the area that the step adds. Then come the
// corners before and after it. Last comes 1 where the step deletes the corner, and 0 where it joins the next one to it
typedef struct
{
    double place[2];
    double made[2];
    double area;
    unsigned int before;
    unsigned int after;
    unsigned int deletes;
} TraceCorner;

// The polygon of a try. First come its corners, one of them and their count. Then come the sides of the image in the
// units of the corners, and the share of the area that a deleted corner has. Last come the state of the changes of a
// try and the part that they add
typedef struct
{
    TraceCorner *corner;
    unsigned int first;
    unsigned int count;
    double side[2];
    double concave;
    unsigned int random;
    double change;
} Trace;

// the lesser of two counts
static unsigned int trace_least(unsigned int one, unsigned int other)
{
    return (one < other) ? one : other;
}

// the cross product of the move from `one` to `two` and the move from `three` to `four`
static double trace_cross(const double *one, const double *two, const double *three, const double *four)
{
    return ((two[0] - one[0]) * (four[1] - three[1])) - ((two[1] - one[1]) * (four[0] - three[0]));
}

// a number from 0 to 1 for the change of an area. The state wraps, as an unsigned number does
static double trace_random(Trace *trace)
{
    trace->random = (trace->random * 1664525u) + 1013904223u;
    return (double)(trace->random >> 16) / 65536.0;
}

// The step of the corner `at` and its area. The outline has the image at its right, and y goes down. Thus a corner that
// goes out has a cross product above 0
static void trace_measured(Trace *trace, unsigned int at)
{
    TraceCorner *const own = &trace->corner[at];
    const TraceCorner *const before = &trace->corner[own->before];
    const TraceCorner *const after = &trace->corner[own->after];
    const TraceCorner *const last = &trace->corner[after->after];
    const double turn = trace_cross(before->place, own->place, own->place, after->place);
    const double change = 1.0 + (trace->change * trace_random(trace));
    own->area = TRACE_NEVER;
    own->deletes = 0u;
    if (turn <= 0.0)
    {
        own->deletes = 1u;
        own->area = -turn * 0.5 * trace->concave * change;
        return;
    }
    // the line before the corner goes on, and the line after the next corner goes back, until the two meet
    const double meets = trace_cross(before->place, own->place, last->place, after->place);
    if ((trace->count < 4u) || (meets == 0.0) ||
        (trace_cross(own->place, after->place, after->place, last->place) <= 0.0))
    {
        return;
    }
    const double along = trace_cross(own->place, after->place, last->place, after->place) / meets;
    const double back = trace_cross(own->place, after->place, before->place, own->place) / meets;
    own->made[0] = own->place[0] + (along * (own->place[0] - before->place[0]));
    own->made[1] = own->place[1] + (along * (own->place[1] - before->place[1]));
    const int inside = (own->made[0] >= 0.0) && (own->made[0] <= trace->side[0]) && (own->made[1] >= 0.0) &&
                       (own->made[1] <= trace->side[1]);
    if (inside && (along >= 0.0) && (back >= 0.0))
    {
        const double area = trace_cross(own->place, after->place, own->place, own->made) * 0.5;
        own->area = ((area < 0.0) ? -area : area) * change;
    }
}

// 1 where the place `place` is in the triangle of `one`, `two` and `three`, or on a side of it
static int trace_inside(const double *place, const double *one, const double *two, const double *three)
{
    const double first = trace_cross(one, two, one, place);
    const double second = trace_cross(two, three, two, place);
    const double third = trace_cross(three, one, three, place);
    return ((first >= 0.0) && (second >= 0.0) && (third >= 0.0)) ||
           ((first <= 0.0) && (second <= 0.0) && (third <= 0.0));
}

// 1 where the side from `one` to `two` crosses or touches the line from `from` to `to`. Two sides on one line do not
// cross, and trace_inside finds a corner that lies on the line
static int trace_crosses(const double *one, const double *two, const double *from, const double *to)
{
    const double first = trace_cross(from, to, from, one) * trace_cross(from, to, from, two);
    const double second = trace_cross(one, two, one, from) * trace_cross(one, two, one, to);
    return (first <= 0.0) && (second <= 0.0) && ((first < 0.0) || (second < 0.0));
}

// 1 where the step of the corner `at` leaves the polygon simple. No other corner is in the area that the step adds,
// and no other side goes through it
static int trace_clear(const Trace *trace, unsigned int at)
{
    const TraceCorner *const own = &trace->corner[at];
    const unsigned int next = own->after;
    const double *const beside = trace->corner[own->before].place;
    const double *const after = trace->corner[next].place;
    const double *const third = (own->deletes != 0u) ? beside : own->made;
    // the walk goes over the corners that the step does not touch
    const unsigned int end = own->before;
    // a corner on the straight line between the corners beside it always goes
    if (own->area == 0.0)
    {
        return 1;
    }
    int clear = 1;
    for (unsigned int each = trace->corner[next].after; clear && (each != end); each = trace->corner[each].after)
    {
        const TraceCorner *const one = &trace->corner[each];
        clear = !trace_inside(one->place, own->place, after, third);
        // a side can go through the tip of the new corner with no corner in the area
        clear = clear && ((own->deletes != 0u) ||
                          !trace_crosses(one->place, trace->corner[one->after].place, own->place, own->made));
    }
    return clear;
}

// the step of the corner `at` done, with the steps of the corners beside it measured again
static void trace_stepped(Trace *trace, unsigned int at)
{
    TraceCorner *const own = &trace->corner[at];
    const unsigned int before = own->before;
    const unsigned int after = own->after;
    unsigned int kept = before;
    if (own->deletes != 0u)
    {
        trace->corner[before].after = after;
        trace->corner[after].before = before;
    }
    else
    {
        own->place[0] = own->made[0];
        own->place[1] = own->made[1];
        own->after = trace->corner[after].after;
        trace->corner[own->after].before = at;
        kept = at;
    }
    trace->count -= 1u;
    trace->first = kept;
    // a step reads the corner before it and the two after it
    const unsigned int back = trace->corner[kept].before;
    trace_measured(trace, trace->corner[back].before);
    trace_measured(trace, back);
    trace_measured(trace, kept);
    trace_measured(trace, trace->corner[kept].after);
}

// The steps of `trace` until `target` corners stay. The steps that add no area go on after that. A step that is not
// clear waits for each other step, as a later step can clear it
static void trace_reduced(Trace *trace, unsigned int target)
{
    int stepped = 1;
    while (stepped)
    {
        stepped = 0;
        unsigned int each = trace->first;
        for (unsigned int at = 0u; at < trace->count; at += 1u)
        {
            trace_measured(trace, each);
            each = trace->corner[each].after;
        }
        double least = 0.0;
        while ((trace->count > 3u) && (least < TRACE_NEVER))
        {
            unsigned int found = trace->first;
            each = trace->corner[found].after;
            for (unsigned int at = 1u; at < trace->count; at += 1u)
            {
                found = (trace->corner[each].area < trace->corner[found].area) ? each : found;
                each = trace->corner[each].after;
            }
            least = trace->corner[found].area;
            if ((trace->count <= target) && (least > TRACE_FREE))
            {
                return;
            }
            if ((least < TRACE_NEVER) && trace_clear(trace, found))
            {
                trace_stepped(trace, found);
                stepped = 1;
            }
            else
            {
                trace->corner[found].area = TRACE_NEVER;
            }
        }
    }
}

// the area of the polygon of `trace`, doubled
static double trace_area(const Trace *trace)
{
    const double *const from = trace->corner[trace->first].place;
    double area = 0.0;
    unsigned int each = trace->first;
    for (unsigned int at = 0u; at < trace->count; at += 1u)
    {
        const unsigned int after = trace->corner[each].after;
        area += trace_cross(from, trace->corner[each].place, from, trace->corner[after].place);
        each = after;
    }
    return area;
}

// the corners of `from` in their order into `corners`, and the polygon of them in place of that of `from`
static void trace_copied(Trace *trace, const Trace *from, TraceCorner *corners)
{
    *trace = *from;
    trace->corner = corners;
    trace->first = 0u;
    unsigned int each = from->first;
    for (unsigned int at = 0u; at < from->count; at += 1u)
    {
        corners[at] = from->corner[each];
        corners[at].before = (at == 0u) ? (from->count - 1u) : (at - 1u);
        corners[at].after = ((at + 1u) == from->count) ? 0u : (at + 1u);
        each = from->corner[each].after;
    }
}

// The share of the way from the corner `own` to the corner `to` that the place `place` lets `own` slide. The side from
// `own` to `other` then touches the place. A place outside of the triangle of the three stops nothing, and gives 1. A
// side that touches a place can round to its other side. A place near the triangle thus counts as inside
static double trace_slide(const double *own, const double *to, const double *other, const double *place)
{
    const double turn = (trace_cross(own, to, own, other) < 0.0) ? -1.0 : 1.0;
    const double across = trace_cross(other, place, own, to);
    const int inside = ((turn * trace_cross(own, to, own, place)) >= -TRACE_NEAR) &&
                       ((turn * trace_cross(to, other, to, place)) >= -TRACE_NEAR) &&
                       ((turn * trace_cross(other, own, other, place)) >= -TRACE_NEAR);
    const int at_other = (place[0] == other[0]) && (place[1] == other[1]);
    if (at_other || (across == 0.0) || !inside)
    {
        return 1.0;
    }
    const double share = -trace_cross(other, place, other, own) / across;
    const double least = (share < 0.0) ? 0.0 : share;
    return (least > 1.0) ? 1.0 : least;
}

// The corner `at` slid along its side to the corner before it, or to the corner after it where `way` is 1. No corner of
// `whole` and no corner of the polygon goes out. A corner that comes to the end of its side goes. 1 where it moved
static int trace_slid(Trace *trace, const Trace *whole, unsigned int at, unsigned int way)
{
    TraceCorner *const own = &trace->corner[at];
    const unsigned int to = (way == 0u) ? own->before : own->after;
    const unsigned int other = (way == 0u) ? own->after : own->before;
    const double *const end = trace->corner[to].place;
    const double *const beside = trace->corner[other].place;
    if ((trace->count <= 3u) ||
        (trace_cross(trace->corner[own->before].place, own->place, own->place, trace->corner[own->after].place) <= 0.0))
    {
        return 0;
    }
    double share = 1.0;
    unsigned int each = whole->first;
    for (unsigned int passed = 0u; passed < whole->count; passed += 1u)
    {
        const double slide = trace_slide(own->place, end, beside, whole->corner[each].place);
        share = (slide < share) ? slide : share;
        each = whole->corner[each].after;
    }
    for (each = trace->corner[own->after].after; each != own->before; each = trace->corner[each].after)
    {
        const double slide = trace_slide(own->place, end, beside, trace->corner[each].place);
        share = (slide < share) ? slide : share;
    }
    if (share <= TRACE_STILL)
    {
        return 0;
    }
    if (share == 1.0)
    {
        trace->corner[own->before].after = own->after;
        trace->corner[own->after].before = own->before;
        trace->first = to;
        trace->count -= 1u;
        return 1;
    }
    own->place[0] += share * (end[0] - own->place[0]);
    own->place[1] += share * (end[1] - own->place[1]);
    return 1;
}

// the corners of `trace` slid along their sides until none moves
static void trace_tightened(Trace *trace, const Trace *whole)
{
    int moved = 1;
    for (unsigned int round = 0u; moved && (round < TRACE_SLIDES); round += 1u)
    {
        moved = 0;
        unsigned int each = trace->first;
        const unsigned int corners = trace->count;
        for (unsigned int passed = 0u; passed < corners; passed += 1u)
        {
            const unsigned int after = trace->corner[each].after;
            const unsigned int count = trace->count;
            moved = trace_slid(trace, whole, each, 0u) || moved;
            // a corner that went has no other side
            moved = ((trace->count == count) && trace_slid(trace, whole, each, 1u)) || moved;
            each = after;
        }
    }
}

// The polygon of `whole` with the least area of the tries, as places on the image of the mesh into `places`. The
// places are `scale` units of the image apart for each unit of a corner. The answer is their count. `corners` has room
// for the corners of a try
static unsigned int trace_tried(const Reddo2dEditCfg *args, const Trace *whole, TraceCorner *corners,
                                const float *scale, float *places)
{
    const Reddo2dEditTrace *const settings = args->trace_read;
    const unsigned int target = TRACE_LEAST + ((trace_least(settings->detail, 100u) * TRACE_ADDS) / 100u);
    const unsigned int tries = 1u + trace_least(settings->refinement, 100u);
    double least = TRACE_NEVER;
    unsigned int count = 0u;
    for (unsigned int attempt = 0u; attempt < tries; attempt += 1u)
    {
        Trace trace;
        trace_copied(&trace, whole, corners);
        // the product wraps, and gives each try of each seed a state of its own
        trace.random = ((settings->seed * 101u) + attempt) * 2654435761u;
        trace.change = ((settings->seed == 0u) && (attempt == 0u)) ? 0.0 : TRACE_CHANGE;
        for (unsigned int step = TRACE_STEPS; step != 0u; step /= 2u)
        {
            trace_reduced(&trace, step * target);
            trace_tightened(&trace, whole);
        }
        const double area = trace_area(&trace);
        if ((area >= least) || (trace.count > REDDO2D_EDIT_VERTICES))
        {
            continue;
        }
        least = area;
        count = trace.count;
        unsigned int each = trace.first;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            places[2u * at] = (float)trace.corner[each].place[0] * scale[0];
            places[(2u * at) + 1u] = (float)trace.corner[each].place[1] * scale[1];
            each = trace.corner[each].after;
        }
    }
    return count;
}

int reddo2d_edit_mesh_traced(const Reddo2dEditCfg *args)
{
    const embed_word outlined = 2u * (embed_word)TRACE_CORNERS * EMBED_SIZEOF(unsigned int);
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)(TRACE_CORNERS + TRACE_TRIES_FROM) * EMBED_SIZEOF(TraceCorner)) + outlined, args->owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the corners come first, as their places take the alignment of the cell
    TraceCorner *const corners = (TraceCorner *)(void *)cell;
    TraceCorner *const attempts = corners + TRACE_CORNERS;
    unsigned int *const outline = (unsigned int *)(void *)(attempts + TRACE_TRIES_FROM);
    unsigned int side = 1u;
    const unsigned int count = edit_mesh_outlined(args, outline, TRACE_CORNERS, &side);
    float places[2u * REDDO2D_EDIT_VERTICES];
    unsigned int kept = 0u;
    if (count != 0u)
    {
        const Raster *const image = args->image_read;
        Trace whole = {.corner = corners, .count = count};
        whole.side[0] = (double)image->width;
        whole.side[1] = (double)image->height;
        whole.concave = ((double)trace_least(args->trace_read->concavity, 100u) + 1.0) / (TRACE_MIDDLE + 1.0);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            TraceCorner *const corner = &corners[at];
            // a cell of many pixels can go past the side of the image
            corner->place[0] = (double)trace_least(outline[2u * at] * side, image->width);
            corner->place[1] = (double)trace_least(outline[(2u * at) + 1u] * side, image->height);
            corner->before = (at == 0u) ? (count - 1u) : (at - 1u);
            corner->after = ((at + 1u) == count) ? 0u : (at + 1u);
        }
        trace_reduced(&whole, TRACE_TRIES_FROM);
        const float scale[2] = {args->mesh_read->width / (float)image->width,
                                args->mesh_read->height / (float)image->height};
        kept = (whole.count <= TRACE_TRIES_FROM) ? trace_tried(args, &whole, attempts, scale, places) : 0u;
    }
    g_platform_guard->buf_release(cell, args->owner);
    Reddo2dEditCfg drawn = *args;
    drawn.places_read = places;
    drawn.count = kept;
    return (kept >= 3u) && reddo2d_edit_mesh_drawn(&drawn);
}
