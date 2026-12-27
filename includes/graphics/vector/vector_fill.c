// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vector_fill.c: the cover of an outline and of the round pen. A pixel has 4 rows of 4 samples. The lines of the
// contours go in order of their tops once, and the last point of a contour joins its first. Each row of samples finds
// where it crosses the lines that it meets, and a line that ends above the row goes.
//
// The row sorts its crossings once by their place across. A run between two crossings is inside by the rule of the
// fill, and it counts the samples that it holds. A pixel takes the share of its samples inside.
//
// A capsule gives each pixel the distance from its middle to the edge of the capsule, from 0 to 1
#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "vector.h"

// the samples across and down a pixel
#define FILL_SAMPLES 4u

// The lines of a fill in order of their tops, `count` of them. Those from `first` to `next` are the lines that the row
// at hand can meet
typedef struct
{
    unsigned int count;
    unsigned int first;
    unsigned int next;
} FillEdges;

typedef struct
{
    const VectorCfg *fill;
    FillEdges *edges;
    float sample_y;
    float x0;
    float x1;
    int samples_width;
    int *seen_from;
    int *seen_to;
} FillCtx;

// the order of two crossings by their place across
static int fill_crossing_order(const void *left, const void *right)
{
    const float left_x = ((const VectorCrossing *)left)->x;
    const float right_x = ((const VectorCrossing *)right)->x;
    if (left_x > right_x)
    {
        return 1;
    }
    return (left_x < right_x) ? -1 : 0;
}

// the order of two lines by their tops
static int fill_edge_order(const void *left, const void *right)
{
    const float left_top = ((const VectorFillWork *)left)->edge.top;
    const float right_top = ((const VectorFillWork *)right)->edge.top;
    if (left_top > right_top)
    {
        return 1;
    }
    return (left_top < right_top) ? -1 : 0;
}

// The lines of the outline that a row of the cover can meet, into the work of the fill, in order of their tops. A line
// with no height crosses no row
static void fill_edges_found(const VectorCfg *fill, FillEdges *edges)
{
    const VectorOutline *const outline = fill->outline_read;
    // the rows of a cover are far fewer than a float counts
    const float foot = (float)fill->height;
    unsigned int first = 0u;
    *edges = (FillEdges){0u, 0u, 0u};
    for (unsigned int contour = 0u; contour < outline->contours_count; contour += 1u)
    {
        const unsigned int end = outline->ends[contour];
        for (unsigned int at = first; at < end; at += 1u)
        {
            const unsigned int to = ((at + 1u) < end) ? (at + 1u) : first;
            const float top = arith_min_f32(outline->points[at].y, outline->points[to].y);
            const float bottom = arith_max_f32(outline->points[at].y, outline->points[to].y);
            fill->work[edges->count].edge = (VectorEdge){top, bottom, at, to};
            // a line that no row meets leaves its place to the next one
            edges->count += ((top < bottom) && (bottom > 0.0f) && (top < foot)) ? 1u : 0u;
        }
        first = end;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = fill->work, .scratch = fill->scratch,
                     .bytes = EMBED_SIZEOF(VectorFillWork), .count = edges->count, .order = fill_edge_order);
}

// The lines that the row of samples at `sample_y` meets. Those that begin at or above it come in, and those that end at
// or above it go out
EMBED_INLINE void fill_edges_stepped(const FillCtx *args)
{
    FillEdges *const edges = args->edges;
    VectorFillWork *const work = args->fill->work;
    while ((edges->next < edges->count) && (work[edges->next].edge.top <= args->sample_y))
    {
        edges->next += 1u;
    }
    unsigned int kept = edges->next;
    for (unsigned int at = edges->next; at > edges->first; at -= 1u)
    {
        const VectorEdge edge = work[at - 1u].edge;
        kept -= (edge.bottom > args->sample_y) ? 1u : 0u;
        // a line that goes out writes over a place that is out already
        work[(edge.bottom > args->sample_y) ? kept : (at - 1u)].edge = edge;
    }
    edges->first = kept;
}

// The crossings of the row of samples at `sample_y` with each line that it meets, into `crossings`. Each has the way
// that its line winds. The answer is their count
EMBED_INLINE unsigned int fill_crossings_found(const FillCtx *args, VectorCrossing *crossings)
{
    const VectorPoint *const points = args->fill->outline_read->points;
    unsigned int count = 0u;
    for (unsigned int at = args->edges->first; at < args->edges->next; at += 1u)
    {
        const VectorEdge *const edge = &args->fill->work[at].edge;
        const VectorPoint *const from = &points[edge->from];
        const VectorPoint *const to = &points[edge->to];
        crossings[count].x = from->x + ((args->sample_y - from->y) * (to->x - from->x) / (to->y - from->y));
        crossings[count].way = (to->y > from->y) ? 1 : -1;
        count += 1u;
    }
    return count;
}

// A run across the row from x0 to x1 in pixels, counted into the counts of the fill across the samples that it covers.
// The pixels inside it take their samples whole. The span of the samples of the runs of the row grows to hold it. A
// sample is at the middle of its part of a pixel, the first at or past each end
EMBED_INLINE void fill_run_counted(const FillCtx *args)
{
    const int first = (int)arith_ceil_f32((args->x0 * (float)FILL_SAMPLES) - 0.5f);
    const int end = (int)arith_ceil_f32((args->x1 * (float)FILL_SAMPLES) - 0.5f);
    const int sample = (first < 0) ? 0 : first;
    const int stop = (end > args->samples_width) ? args->samples_width : end;
    *args->seen_from = ((sample < stop) && (sample < *args->seen_from)) ? sample : *args->seen_from;
    *args->seen_to = ((sample < stop) && (stop > *args->seen_to)) ? stop : *args->seen_to;
    if (sample >= stop)
    {
        return;
    }
    // the samples lie on the row, and are not negative
    const unsigned int from = (unsigned int)sample;
    const unsigned int to = (unsigned int)stop;
    const unsigned int left = from / FILL_SAMPLES;
    const unsigned int right = to / FILL_SAMPLES;
    unsigned char *const counts = args->fill->counts;
    if (left == right)
    {
        // a pixel's count of its samples stays inside a byte, here and below
        counts[left] = (unsigned char)(counts[left] + (to - from));
        return;
    }
    counts[left] = (unsigned char)(counts[left] + (FILL_SAMPLES - (from % FILL_SAMPLES)));
    for (unsigned int pixel = left + 1u; pixel < right; pixel += 1u)
    {
        counts[pixel] = (unsigned char)(counts[pixel] + FILL_SAMPLES);
    }
    // a run that ends with a whole pixel has no part of the next one, which can lie past the row
    if ((to % FILL_SAMPLES) != 0u)
    {
        counts[right] = (unsigned char)(counts[right] + (to % FILL_SAMPLES));
    }
}

// a row of samples at `sample_y` counted: each run inside by the rule of the fill
EMBED_INLINE void fill_sample_row(const FillCtx *args)
{
    const VectorCfg *const fill = args->fill;
    fill_edges_stepped(args);
    // The lines stand in order, and the scratch of their sort is free. It holds the crossings, and the scratch of their
    // sort after them, as a row crosses a line one time. Explicit cast takes its places as crossings, two for each
    VectorCrossing *const found = (VectorCrossing *)(void *)fill->scratch;
    const unsigned int crossings = fill_crossings_found(args, found);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = found, .scratch = found + crossings,
                     .bytes = EMBED_SIZEOF(VectorCrossing), .count = crossings, .order = fill_crossing_order);
    int winding = 0;
    float run_from = 0.0f;
    for (unsigned int at = 0u; at < crossings; at += 1u)
    {
        const int before = winding;
        winding += (fill->rule == VECTOR_EVENODD) ? 1 : found[at].way;
        const int inside_before = (fill->rule == VECTOR_EVENODD) ? ((before & 1) != 0) : (before != 0);
        const int inside_after = (fill->rule == VECTOR_EVENODD) ? ((winding & 1) != 0) : (winding != 0);
        if (!inside_before && inside_after)
        {
            run_from = found[at].x;
        }
        else if (inside_before && !inside_after)
        {
            EMBED_CALL(fill_run_counted, FillCtx, .fill = fill, .x0 = run_from, .x1 = found[at].x,
                       .samples_width = args->samples_width, .seen_from = args->seen_from, .seen_to = args->seen_to);
        }
    }
}

void vector_cover_fill(const VectorCfg *args)
{
    const VectorOutline *const outline = args->outline_read;
    if (outline->points_count < 3u)
    {
        return;
    }
    float min_y = outline->points[0].y;
    float max_y = outline->points[0].y;
    for (unsigned int at = 1u; at < outline->points_count; at += 1u)
    {
        min_y = arith_min_f32(min_y, outline->points[at].y);
        max_y = arith_max_f32(max_y, outline->points[at].y);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->counts, .val = 0, .bytes = args->width);
    // the sides of the cover are far inside what an int holds. The fill clips the column of a sample past them
    const int pixel_height = (int)args->height;
    const int samples_width = (int)args->width * (int)FILL_SAMPLES;
    const int top = (int)arith_floor_f32(min_y);
    const int bottom = (int)arith_ceil_f32(max_y);
    const float step = 1.0f / (float)FILL_SAMPLES;
    FillEdges edges;
    fill_edges_found(args, &edges);
    for (int y = (top < 0) ? 0 : top; (y <= bottom) && (y < pixel_height); y += 1)
    {
        int seen_from = samples_width;
        int seen_to = 0;
        for (unsigned int row = 0u; row < FILL_SAMPLES; row += 1u)
        {
            EMBED_CALL(fill_sample_row, FillCtx, .fill = args, .edges = &edges,
                       .sample_y = (float)y + (((float)row + 0.5f) * step), .samples_width = samples_width,
                       .seen_from = &seen_from, .seen_to = &seen_to);
        }
        // the pixels that this row touched take their shares, where those are more than they have
        const int pixels_to = (seen_to + (int)FILL_SAMPLES - 1) / (int)FILL_SAMPLES;
        for (int x = seen_from / (int)FILL_SAMPLES; x < pixels_to; x += 1)
        {
            // the pixel lies on the cover: its place is not negative
            const unsigned int count = args->counts[(unsigned int)x];
            args->counts[(unsigned int)x] = 0u;
            float *const had = &args->cover[((unsigned int)y * args->width) + (unsigned int)x];
            const float share = (float)count / (float)(FILL_SAMPLES * FILL_SAMPLES);
            *had = arith_max_f32(*had, share);
        }
    }
}

void vector_cover_capsule(const VectorCfg *args)
{
    // the sides of the cover are far inside what an int represents
    const int width = (int)args->width;
    const int height = (int)args->height;
    const int left = (int)arith_floor_f32(arith_min_f32(args->x0, args->x1) - args->radius - 1.0f);
    const int right = (int)arith_ceil_f32(arith_max_f32(args->x0, args->x1) + args->radius + 1.0f);
    const int top = (int)arith_floor_f32(arith_min_f32(args->y0, args->y1) - args->radius - 1.0f);
    const int bottom = (int)arith_ceil_f32(arith_max_f32(args->y0, args->y1) + args->radius + 1.0f);
    const float run_x = args->x1 - args->x0;
    const float run_y = args->y1 - args->y0;
    const float length_sq = (run_x * run_x) + (run_y * run_y);
    for (int y = (top < 0) ? 0 : top; (y <= bottom) && (y < height); y += 1)
    {
        for (int x = (left < 0) ? 0 : left; (x <= right) && (x < width); x += 1)
        {
            const float from_x = ((float)x + 0.5f) - args->x0;
            const float from_y = ((float)y + 0.5f) - args->y0;
            const float along = (length_sq > 0.0f) ? ((from_x * run_x) + (from_y * run_y)) / length_sq : 0.0f;
            const float clamped = arith_min_f32(arith_max_f32(along, 0.0f), 1.0f);
            const float away = arith_hypot_f32(from_x - (clamped * run_x), from_y - (clamped * run_y));
            const float share = args->radius + 0.5f - away;
            // the pixel lies on the cover: its place is not negative
            float *const had = &args->cover[((unsigned int)y * args->width) + (unsigned int)x];
            if (share > *had)
            {
                *had = (share > 1.0f) ? 1.0f : share;
            }
        }
    }
}
