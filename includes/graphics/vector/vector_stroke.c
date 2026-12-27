// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vector_stroke.c: the outline of a stroke. Each line of a contour becomes a quad of the width of the stroke. Each
// join and each cap becomes a polygon of its own. Each polygon winds one way, and thus the fill of all of them by
// nonzero is their union. The dashes cut each contour into pieces, and each piece has its own caps. The dashes begin
// again at each contour, as SVG 1.1 has them
#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "vector.h"

// the points of the polygon of a disc at most and at least, and the half turn in radians
#define STROKE_DISC_MOST 256u
#define STROKE_DISC_LEAST 8u
#define STROKE_PI 3.14159265f
// a line shorter than this, in units, has no way, and the stroke takes it as no line
#define STROKE_SHORT 1e-6f

// The state of one stroke: the outline that it puts its polygons on, the half width, the pixels of a unit and the
// answer. Then the piece that it strokes: whether a piece is open, its first point, and the point of the pen. Then
// the way of its first line and of its last line, and whether it has a line yet
typedef struct
{
    const VectorCfg *stroke;
    VectorOutline *outline;
    float half;
    float pixels;
    unsigned int answer;
    int begun;
    VectorPoint start;
    VectorPoint at;
    VectorPoint first_way;
    VectorPoint last_way;
    int has_way;
} StrokeLine;

typedef struct
{
    StrokeLine *line;
    const VectorPoint *points;
    unsigned int count;
    VectorPoint point;
    VectorPoint way;
    VectorPoint way_after;
    int closed;
} StrokeCtx;

// The polygon of `count` points at `points` put on the outline as a contour of its own. It goes in reverse where it
// winds the other way. VECTOR_FULL goes into the answer where the outline has no room for it
EMBED_INLINE void stroke_polygon(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    VectorOutline *const outline = line->outline;
    if ((outline->points_count + args->count > outline->points_room) ||
        (outline->contours_count >= outline->contours_room))
    {
        line->answer = VECTOR_FULL;
        return;
    }
    float twice_area = 0.0f;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const VectorPoint *const from = &args->points[at];
        const VectorPoint *const to = &args->points[((at + 1u) < args->count) ? (at + 1u) : 0u];
        twice_area += (from->x * to->y) - (to->x * from->y);
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        outline->points[outline->points_count + at] =
            (twice_area < 0.0f) ? args->points[args->count - 1u - at] : args->points[at];
    }
    outline->points_count += args->count;
    outline->ends[outline->contours_count] = outline->points_count;
    outline->closed[outline->contours_count] = 1u;
    outline->contours_count += 1u;
}

// a disc of the half width about `point`, as a polygon inside VECTOR_FLAT pixels of it
EMBED_INLINE void stroke_disc(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    unsigned int steps = vector_arc_steps(2.0f * STROKE_PI, line->half * line->pixels);
    steps = (steps < STROKE_DISC_LEAST) ? STROKE_DISC_LEAST : ((steps > STROKE_DISC_MOST) ? STROKE_DISC_MOST : steps);
    VectorPoint points[STROKE_DISC_MOST];
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        const float angle = 2.0f * STROKE_PI * (float)step / (float)steps;
        points[step].x = args->point.x + (line->half * arith_cos_f32(angle));
        points[step].y = args->point.y + (line->half * arith_sin_f32(angle));
    }
    EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = steps);
}

// The cap at `point`, the end of a piece, where `way` goes out of the piece. A butt cap is no polygon. A square cap is
// the square of the half width past the end, and a round cap is a disc
EMBED_INLINE void stroke_cap(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    const unsigned int cap = line->stroke->cap;
    if (cap == VECTOR_CAP_ROUND)
    {
        EMBED_CALL(stroke_disc, StrokeCtx, .line = line, .point = args->point);
        return;
    }
    if (cap != VECTOR_CAP_SQUARE)
    {
        return;
    }
    const float side_x = -args->way.y * line->half;
    const float side_y = args->way.x * line->half;
    const float out_x = args->way.x * line->half;
    const float out_y = args->way.y * line->half;
    const VectorPoint points[4] = {{args->point.x + side_x, args->point.y + side_y},
                                   {args->point.x + side_x + out_x, args->point.y + side_y + out_y},
                                   {args->point.x - side_x + out_x, args->point.y - side_y + out_y},
                                   {args->point.x - side_x, args->point.y - side_y}};
    EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = 4u);
}

// The wedge of a round join about `point`, from the side `before` to the side `after`, as a polygon with its arc
// inside VECTOR_FLAT pixels. The lines on each side of the join cover the rest of its disc. The arc
// turns the way that the lines turn, by `turn` and `along`, the sine and the cosine of the angle between them
EMBED_INLINE void stroke_wedge(const StrokeCtx *args, VectorPoint before, VectorPoint after, float turn, float along)
{
    StrokeLine *const line = args->line;
    const float angle = arith_atan2_f32(arith_abs_f32(turn), along);
    unsigned int steps = vector_arc_steps(angle, line->half * line->pixels);
    steps = (steps < 1u) ? 1u : ((steps > STROKE_DISC_MOST) ? STROKE_DISC_MOST : steps);
    VectorPoint points[STROKE_DISC_MOST + 2u];
    points[0] = args->point;
    points[1] = before;
    points[steps + 1u] = after;
    const float side_x = before.x - args->point.x;
    const float side_y = before.y - args->point.y;
    for (unsigned int step = 1u; step < steps; step += 1u)
    {
        const float part = ((turn > 0.0f) ? angle : -angle) * (float)step / (float)steps;
        const float cosine = arith_cos_f32(part);
        const float sine = arith_sin_f32(part);
        points[step + 1u].x = args->point.x + (side_x * cosine) - (side_y * sine);
        points[step + 1u].y = args->point.y + (side_x * sine) + (side_y * cosine);
    }
    EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = steps + 2u);
}

// The join at `point` from a line of the way `way` to a line of the way `way_after`. A round join is a wedge. A miter
// join is the point where the outer sides meet, where the miter is no longer than the limit, else a bevel. A bevel join
// is the triangle between the outer sides
EMBED_INLINE void stroke_join(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    const float turn = (args->way.x * args->way_after.y) - (args->way.y * args->way_after.x);
    const float along = (args->way.x * args->way_after.x) + (args->way.y * args->way_after.y);
    if ((arith_abs_f32(turn) < STROKE_SHORT) && (along > 0.0f))
    {
        return;
    }
    // the outer side is the side away from the turn
    const float outer = (turn > 0.0f) ? -1.0f : 1.0f;
    const float before_x = -args->way.y * outer;
    const float before_y = args->way.x * outer;
    const float after_x = -args->way_after.y * outer;
    const float after_y = args->way_after.x * outer;
    const VectorPoint before = {args->point.x + (before_x * line->half), args->point.y + (before_y * line->half)};
    const VectorPoint after = {args->point.x + (after_x * line->half), args->point.y + (after_y * line->half)};
    if (line->stroke->join == VECTOR_JOIN_ROUND)
    {
        stroke_wedge(args, before, after, turn, along);
        return;
    }
    const float middle_length = arith_hypot_f32(before_x + after_x, before_y + after_y);
    // The miter is the half width over the cosine between the middle and a side. Its ratio to the half width is the
    // ratio of SVG to the width, 1 over the sine of half the angle between the two lines
    const float cosine = (middle_length > STROKE_SHORT)
                             ? (((before_x + after_x) * before_x) + ((before_y + after_y) * before_y)) / middle_length
                             : 0.0f;
    if ((line->stroke->join == VECTOR_JOIN_MITER) && (cosine > STROKE_SHORT) &&
        ((1.0f / cosine) <= line->stroke->miter_limit))
    {
        const float reach = line->half / (cosine * middle_length);
        const VectorPoint points[4] = {
            args->point,
            before,
            {args->point.x + ((before_x + after_x) * reach), args->point.y + ((before_y + after_y) * reach)},
            after};
        EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = 4u);
        return;
    }
    const VectorPoint points[3] = {args->point, before, after};
    EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = 3u);
}

// a piece begun at `point`
EMBED_INLINE void stroke_piece_begun(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    line->begun = 1;
    line->start = args->point;
    line->at = args->point;
    line->has_way = 0;
}

// A line of the piece from the pen to `point`, as its quad, with the join from the line before it. A line shorter than
// STROKE_SHORT is no line
EMBED_INLINE void stroke_piece_line(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    const float run_x = args->point.x - line->at.x;
    const float run_y = args->point.y - line->at.y;
    const float length = arith_hypot_f32(run_x, run_y);
    if (length < STROKE_SHORT)
    {
        return;
    }
    const VectorPoint way = {run_x / length, run_y / length};
    const float side_x = -way.y * line->half;
    const float side_y = way.x * line->half;
    const VectorPoint points[4] = {{line->at.x + side_x, line->at.y + side_y},
                                   {args->point.x + side_x, args->point.y + side_y},
                                   {args->point.x - side_x, args->point.y - side_y},
                                   {line->at.x - side_x, line->at.y - side_y}};
    EMBED_CALL(stroke_polygon, StrokeCtx, .line = line, .points = points, .count = 4u);
    if (line->has_way)
    {
        EMBED_CALL(stroke_join, StrokeCtx, .line = line, .point = line->at, .way = line->last_way, .way_after = way);
    }
    else
    {
        line->first_way = way;
    }
    line->has_way = 1;
    line->last_way = way;
    line->at = args->point;
}

// The piece ended. A piece with no line is a dot: a disc for a round cap, a square for a square cap, else nothing. A
// closed piece joins its last line to its first. An open piece has a cap at each end
EMBED_INLINE void stroke_piece_ended(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    if (!line->begun)
    {
        return;
    }
    line->begun = 0;
    if (!line->has_way)
    {
        static const VectorPoint s_across = {1.0f, 0.0f};
        static const VectorPoint s_back = {-1.0f, 0.0f};
        EMBED_CALL(stroke_cap, StrokeCtx, .line = line, .point = line->start, .way = s_across);
        if (line->stroke->cap == VECTOR_CAP_SQUARE)
        {
            EMBED_CALL(stroke_cap, StrokeCtx, .line = line, .point = line->start, .way = s_back);
        }
        return;
    }
    if (args->closed)
    {
        EMBED_CALL(stroke_join, StrokeCtx, .line = line, .point = line->start, .way = line->last_way,
                   .way_after = line->first_way);
        return;
    }
    const VectorPoint back = {-line->first_way.x, -line->first_way.y};
    EMBED_CALL(stroke_cap, StrokeCtx, .line = line, .point = line->start, .way = back);
    EMBED_CALL(stroke_cap, StrokeCtx, .line = line, .point = line->at, .way = line->last_way);
}

// A contour of `count` points at `points` cut by the dashes of the stroke, each dash a piece. The dashes begin at the
// offset of the stroke. An odd count of lengths repeats once, as SVG 1.1 has it
EMBED_INLINE void stroke_dashed(const StrokeCtx *args)
{
    StrokeLine *const line = args->line;
    const VectorCfg *const stroke = line->stroke;
    float pattern[VECTOR_DASHES * 2u];
    const unsigned int given = (stroke->dash_count < VECTOR_DASHES) ? stroke->dash_count : VECTOR_DASHES;
    const unsigned int lengths = ((given & 1u) != 0u) ? (given * 2u) : given;
    float total = 0.0f;
    for (unsigned int at = 0u; at < lengths; at += 1u)
    {
        pattern[at] = arith_max_f32(stroke->dashes[at % given], 0.0f);
        total += pattern[at];
    }
    // the place of the offset in the pattern: the dash it falls in, and the length of the dash left
    float offset = arith_remainder_f32(stroke->dash_offset, total);
    offset = (offset < 0.0f) ? (offset + total) : offset;
    unsigned int dash = 0u;
    while (offset >= pattern[dash]) // NOSONAR
    {
        offset -= pattern[dash];
        dash = (dash + 1u) % lengths;
    }
    float left = pattern[dash] - offset;
    int on = (dash & 1u) == 0u;
    if (on)
    {
        EMBED_CALL(stroke_piece_begun, StrokeCtx, .line = line, .point = args->points[0]);
    }
    for (unsigned int at = 1u; (at < args->count) && (line->answer == VECTOR_READ); at += 1u)
    {
        VectorPoint from = args->points[at - 1u];
        const VectorPoint to = args->points[at];
        float rest = arith_hypot_f32(to.x - from.x, to.y - from.y);
        while ((rest > 0.0f) && (line->answer == VECTOR_READ))
        {
            const float take = arith_min_f32(left, rest);
            const float share = take / rest;
            const VectorPoint reached = {from.x + ((to.x - from.x) * share), from.y + ((to.y - from.y) * share)};
            if (on)
            {
                EMBED_CALL(stroke_piece_line, StrokeCtx, .line = line, .point = reached);
            }
            from = reached;
            rest -= take;
            left -= take;
            if (left <= 0.0f)
            {
                if (on)
                {
                    EMBED_CALL(stroke_piece_ended, StrokeCtx, .line = line, .closed = 0);
                }
                dash = (dash + 1u) % lengths;
                left = pattern[dash];
                on = (dash & 1u) == 0u;
                if (on)
                {
                    EMBED_CALL(stroke_piece_begun, StrokeCtx, .line = line, .point = reached);
                }
            }
        }
    }
    EMBED_CALL(stroke_piece_ended, StrokeCtx, .line = line, .closed = 0);
}

unsigned int vector_outline_stroke(const VectorCfg *args)
{
    StrokeLine line;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &line, .val = 0, .bytes = EMBED_SIZEOF(line));
    line.stroke = args;
    line.outline = args->outline;
    line.half = args->line_width / 2.0f;
    line.pixels = (args->pixels > 0.0f) ? args->pixels : 1.0f;
    line.answer = VECTOR_READ;
    if (line.half <= 0.0f)
    {
        return VECTOR_READ;
    }
    float total = 0.0f;
    for (unsigned int at = 0u; (at < args->dash_count) && (at < VECTOR_DASHES); at += 1u)
    {
        total += arith_max_f32(args->dashes[at], 0.0f);
    }
    const VectorOutline *const read = args->outline_read;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; (contour < read->contours_count) && (line.answer == VECTOR_READ); contour += 1u)
    {
        const unsigned int end = read->ends[contour];
        if (end > first)
        {
            if (total > 0.0f)
            {
                EMBED_CALL(stroke_dashed, StrokeCtx, .line = &line, .points = &read->points[first],
                           .count = end - first);
            }
            else
            {
                EMBED_CALL(stroke_piece_begun, StrokeCtx, .line = &line, .point = read->points[first]);
                for (unsigned int at = first + 1u; (at < end) && (line.answer == VECTOR_READ); at += 1u)
                {
                    EMBED_CALL(stroke_piece_line, StrokeCtx, .line = &line, .point = read->points[at]);
                }
                EMBED_CALL(stroke_piece_ended, StrokeCtx, .line = &line, .closed = read->closed[contour] != 0u);
            }
        }
        first = end;
    }
    return line.answer;
}
