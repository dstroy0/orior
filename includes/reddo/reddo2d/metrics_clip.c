// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// metrics_clip.c: a clip in convex parts, as the runtimes of Spine cut with it. The polygon goes into triangles by its
// ears. Then each edge between two parts goes away where the polygon without it stays convex, as Hertel and Mehlhorn do
// it. The parts are at most four times the least count.
//
// A part is a ring of half edges, and each half edge knows the one that goes the other way beside it
#include "metrics.h"

#include "memoria_operor/memoria_operor.h"

// twice the area of the triangle `one`, `two`, `three` of the vertices at `places`, with the sign of its turn
static float clip_turn(const float *places, unsigned int one, unsigned int two, unsigned int three)
{
    const float *const start = &places[2u * one];
    const float *const middle = &places[2u * two];
    const float *const end = &places[2u * three];
    return ((middle[0] - start[0]) * (end[1] - middle[1])) - ((middle[1] - start[1]) * (end[0] - middle[0]));
}

// 1 where the vertex `at` is inside the triangle `corners` or on its edge, and is none of its corners
static int clip_holds(const float *places, const unsigned int *corners, unsigned int at)
{
    const int own = (at == corners[0]) || (at == corners[1]) || (at == corners[2]);
    return !own && (clip_turn(places, corners[0], corners[1], at) >= 0.0f) &&
           (clip_turn(places, corners[1], corners[2], at) >= 0.0f) &&
           (clip_turn(places, corners[2], corners[0], at) >= 0.0f);
}

// the three half edges of the triangle `corners` put with the edges of `clip`
static void clip_triangle_put(Reddo2dMetricsClip *clip, const unsigned int *corners)
{
    const unsigned int first = clip->edges;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        clip->from[first + at] = corners[at];
        clip->next[first + at] = first + ((at + 1u) % 3u);
        clip->beside[first + at] = REDDO2D_NONE;
    }
    clip->edges += 3u;
}

// The polygon of `clip` as triangles. Each step cuts off an ear: a corner that turns with the polygon and has no other
// vertex in its triangle. A polygon that crosses itself has a step with no ear, and the step then takes the next corner
static void clip_ears_cut(Reddo2dMetricsClip *clip)
{
    unsigned int ring[REDDO2D_METRICS_CLIP_VERTICES];
    for (unsigned int at = 0u; at < clip->vertices; at += 1u)
    {
        ring[at] = at;
    }
    unsigned int left = clip->vertices;
    while (left > 2u)
    {
        unsigned int ear = left;
        unsigned int corners[3] = {ring[left - 1u], ring[0], ring[1]};
        for (unsigned int at = 0u; (ear == left) && (at < left); at += 1u)
        {
            const unsigned int tried[3] = {ring[(at + left - 1u) % left], ring[at], ring[(at + 1u) % left]};
            int clear = clip_turn(clip->places, tried[0], tried[1], tried[2]) > 0.0f;
            for (unsigned int other = 0u; clear && (other < left); other += 1u)
            {
                clear = !clip_holds(clip->places, tried, ring[other]);
            }
            if (clear)
            {
                ear = at;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = corners, .src = tried, .bytes = EMBED_SIZEOF(corners));
            }
        }
        ear = (ear == left) ? 0u : ear;
        clip_triangle_put(clip, corners);
        left -= 1u;
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &ring[ear], .src = &ring[ear + 1u],
                   .bytes = (embed_word)(left - ear) * EMBED_SIZEOF(ring[0]));
    }
}

// the half edge before `edge` in its part
static unsigned int clip_before(const Reddo2dMetricsClip *clip, unsigned int edge)
{
    unsigned int before = edge;
    while (clip->next[before] != edge)
    {
        before = clip->next[before];
    }
    return before;
}

// each half edge of the triangles with the one that goes the other way
static void clip_sides_found(Reddo2dMetricsClip *clip)
{
    for (unsigned int edge = 0u; edge < clip->edges; edge += 1u)
    {
        const unsigned int to = clip->from[clip->next[edge]];
        for (unsigned int other = edge + 1u; other < clip->edges; other += 1u)
        {
            const int opposite = (clip->from[other] == to) && (clip->from[clip->next[other]] == clip->from[edge]) &&
                                 (clip->beside[other] == REDDO2D_NONE) && (clip->beside[edge] == REDDO2D_NONE);
            clip->beside[edge] = opposite ? other : clip->beside[edge];
            clip->beside[other] = opposite ? edge : clip->beside[other];
        }
    }
}

// The edge `edge` between two parts taken away where the polygon of both stays convex at its two ends. A half edge that
// goes away becomes a ring of its own, with its start at REDDO2D_NONE. 1 where it goes
static int clip_edge_dropped(Reddo2dMetricsClip *clip, unsigned int edge)
{
    const unsigned int other = clip->beside[edge];
    if ((clip->from[edge] == REDDO2D_NONE) || (other == REDDO2D_NONE))
    {
        return 0;
    }
    const unsigned int before = clip_before(clip, edge);
    const unsigned int after = clip->next[edge];
    const unsigned int other_before = clip_before(clip, other);
    const unsigned int other_after = clip->next[other];
    const float start =
        clip_turn(clip->places, clip->from[before], clip->from[edge], clip->from[clip->next[other_after]]);
    const float end =
        clip_turn(clip->places, clip->from[other_before], clip->from[other], clip->from[clip->next[after]]);
    if ((start < 0.0f) || (end < 0.0f))
    {
        return 0;
    }
    clip->next[before] = other_after;
    clip->next[other_before] = after;
    clip->from[edge] = REDDO2D_NONE;
    clip->from[other] = REDDO2D_NONE;
    clip->next[edge] = edge;
    clip->next[other] = other;
    return 1;
}

void metrics_clip_parted(Reddo2dMetricsClip *clip, const float *places, unsigned int vertices)
{
    clip->edges = 0u;
    clip->parts = 0u;
    clip->vertices = ((vertices >= 3u) && (vertices <= REDDO2D_METRICS_CLIP_VERTICES)) ? vertices : 0u;
    float area = 0.0f;
    for (unsigned int at = 0u; at < clip->vertices; at += 1u)
    {
        const float *const one = &places[2u * at];
        const float *const two = &places[2u * ((at + 1u) % clip->vertices)];
        area += (one[0] * two[1]) - (two[0] * one[1]);
    }
    // the vertices go round so that the area is positive
    for (unsigned int at = 0u; at < clip->vertices; at += 1u)
    {
        const unsigned int from = (area < 0.0f) ? (clip->vertices - 1u - at) : at;
        clip->places[2u * at] = places[2u * from];
        clip->places[(2u * at) + 1u] = places[(2u * from) + 1u];
    }
    if (clip->vertices == 0u)
    {
        return;
    }
    clip_ears_cut(clip);
    clip_sides_found(clip);
    // each edge that goes away joins two parts
    unsigned int parts = clip->vertices - 2u;
    for (unsigned int edge = 0u; edge < clip->edges; edge += 1u)
    {
        parts -= clip_edge_dropped(clip, edge) ? 1u : 0u;
    }
    unsigned char known[REDDO2D_METRICS_CLIP_EDGES] = {0u};
    for (unsigned int edge = 0u; (edge < clip->edges) && (clip->parts < parts); edge += 1u)
    {
        if ((clip->from[edge] == REDDO2D_NONE) || (known[edge] != 0u))
        {
            continue;
        }
        clip->first[clip->parts] = edge;
        clip->parts += 1u;
        unsigned int at = edge;
        do
        {
            known[at] = 1u;
            at = clip->next[at];
        } while (at != edge);
    }
}

int metrics_clip_cuts(const Reddo2dMetricsClip *clip, const float *corners)
{
    int whole = 0;
    for (unsigned int part = 0u; !whole && (part < clip->parts); part += 1u)
    {
        const unsigned int first = clip->first[part];
        unsigned int edge = first;
        whole = 1;
        do
        {
            const float *const from = &clip->places[2u * clip->from[edge]];
            const float *const to = &clip->places[2u * clip->from[clip->next[edge]]];
            for (unsigned int corner = 0u; corner < 3u; corner += 1u)
            {
                const float x = corners[2u * corner] - from[0];
                const float y = corners[(2u * corner) + 1u] - from[1];
                whole = whole && ((((to[0] - from[0]) * y) - ((to[1] - from[1]) * x)) >= 0.0f);
            }
            edge = clip->next[edge];
        } while (whole && (edge != first));
    }
    return !whole;
}
