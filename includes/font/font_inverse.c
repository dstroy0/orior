// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_inverse.c: the inverse-mapped matrix rasterizer of the fonts (font_inverse.h). Each pixel goes back through the
// inverse of each curve's matrix. The draw then measures the curve itself at that point, in the curve's own units.
//
// The nearest point of a curve comes from seeds along the curve, then a golden section search around the best seed.
// The linear part of the matrix turns each distance into pixels. The winding of a fill counts the crossings of a ray
// from the pixel's center to the right. The half-open rule on pixel y counts each crossing once.
//
// The share of a pixel is the area inside the pixel of the half plane of the nearest edge. The edge is the signed
// distance in pixels from the pixel's center, at right angles to the way to the nearest point. The inverse matrices
// are a static array at a compile-time bound
#include "font_inverse.h"
#include "../arith/arith.h"

// The seeds of a curve and of a line, and the steps of the golden section search. Then the golden ratio's inverse,
// and the share of a sweep's path, at its end, where the pen's width goes down to nothing
#define FONT_INVERSE_SEEDS 16u
#define FONT_INVERSE_LINE_SEEDS 4u
#define FONT_INVERSE_STEPS 16u
#define FONT_INVERSE_GOLDEN 0.61803399f
#define FONT_INVERSE_SWEEP 0.25f
// half the diagonal of a pixel
#define FONT_INVERSE_HALF_DIAGONAL 0.70710678f
// the steps of the search for a crossing along a part of a curve that goes one way in pixel y
#define FONT_INVERSE_ROOT_STEPS 24u

// the inverse of each matrix of the draw, and the scale of its area, 0 where it has no inverse
static float s_inverse[FONT_INVERSE_MATRICES][6];
static float s_scale[FONT_INVERSE_MATRICES];

typedef struct
{
    const FontInverseCurve *curve;
    const float *matrix;
    float scale;
    float qx;
    float qy;
    float at;
    float lo;
    float hi;
    float *point_out;
    FontInverseCurve *curve_out;
} FontInverseCtx;

// the point of the curve at `at` into `point_out`, in the curve's units
EMBED_INLINE void inverse_point(const FontInverseCtx *args)
{
    const FontInverseCurve *const curve = args->curve;
    const float t = args->at;
    const float u = 1.0f - t;
    float weights[4] = {u, t, 0.0f, 0.0f};
    if (curve->degree == 2u)
    {
        weights[0] = u * u;
        weights[1] = 2.0f * u * t;
        weights[2] = t * t;
    }
    else if (curve->degree == 3u)
    {
        weights[0] = u * u * u;
        weights[1] = 3.0f * u * u * t;
        weights[2] = 3.0f * u * t * t;
        weights[3] = t * t * t;
    }
    args->point_out[0] = (weights[0] * curve->x[0]) + (weights[1] * curve->x[1]) + (weights[2] * curve->x[2]) +
                         (weights[3] * curve->x[3]);
    args->point_out[1] = (weights[0] * curve->y[0]) + (weights[1] * curve->y[1]) + (weights[2] * curve->y[2]) +
                         (weights[3] * curve->y[3]);
}

// The half width of the pen at `at`, in pixels, less the distance in pixels from the pixel's center to the curve's
// point at `at`. A fill has no pen, and the value is the negative distance
EMBED_INLINE float inverse_value(const FontInverseCtx *args)
{
    const FontInverseCurve *const curve = args->curve;
    float point[2];
    EMBED_CALL(inverse_point, FontInverseCtx, .curve = curve, .at = args->at, .point_out = point);
    const float *const matrix = args->matrix;
    const float vx = point[0] - args->qx;
    const float vy = point[1] - args->qy;
    const float distance = arith_hypot_f32((matrix[0] * vx) + (matrix[2] * vy), (matrix[1] * vx) + (matrix[3] * vy));
    float half = curve->half_from + ((curve->half_to - curve->half_from) * args->at);
    if ((curve->sweep != 0u) && (args->at > 1.0f - FONT_INVERSE_SWEEP))
    {
        half *= (1.0f - args->at) / FONT_INVERSE_SWEEP;
    }
    return (half * args->scale) - distance;
}

// The greatest value of the curve from its start to its end. The seeds find the best part of the path, and the golden
// section search closes on the best point inside that part. The way in pixels from the pixel's center to the curve's
// point there goes in `point_out`
EMBED_INLINE float inverse_best(const FontInverseCtx *args)
{
    const FontInverseCurve *const curve = args->curve;
    const unsigned int seeds = (curve->degree == 1u) ? FONT_INVERSE_LINE_SEEDS : FONT_INVERSE_SEEDS;
    float best = -ARITH_F32_MAX;
    unsigned int best_seed = 0u;
    for (unsigned int seed = 0u; seed <= seeds; seed += 1u)
    {
        // a seed is at most FONT_INVERSE_SEEDS, which a float holds whole
        const float value =
            EMBED_CALL(inverse_value, FontInverseCtx, .curve = curve, .matrix = args->matrix, .scale = args->scale,
                       .qx = args->qx, .qy = args->qy, .at = curve->end * ((float)seed / (float)seeds));
        best_seed = (value > best) ? seed : best_seed;
        best = (value > best) ? value : best;
    }
    // the seed's neighbors are within the seeds, and the floats hold them whole
    float lo = curve->end * ((float)((best_seed > 0u) ? (best_seed - 1u) : 0u) / (float)seeds);
    float hi = curve->end * ((float)((best_seed < seeds) ? (best_seed + 1u) : seeds) / (float)seeds);
    float first = hi - (FONT_INVERSE_GOLDEN * (hi - lo));
    float second = lo + (FONT_INVERSE_GOLDEN * (hi - lo));
    float first_value = EMBED_CALL(inverse_value, FontInverseCtx, .curve = curve, .matrix = args->matrix,
                                   .scale = args->scale, .qx = args->qx, .qy = args->qy, .at = first);
    float second_value = EMBED_CALL(inverse_value, FontInverseCtx, .curve = curve, .matrix = args->matrix,
                                    .scale = args->scale, .qx = args->qx, .qy = args->qy, .at = second);
    for (unsigned int step = 0u; step < FONT_INVERSE_STEPS; step += 1u)
    {
        if (first_value < second_value)
        {
            lo = first;
            first = second;
            first_value = second_value;
            second = lo + (FONT_INVERSE_GOLDEN * (hi - lo));
            second_value = EMBED_CALL(inverse_value, FontInverseCtx, .curve = curve, .matrix = args->matrix,
                                      .scale = args->scale, .qx = args->qx, .qy = args->qy, .at = second);
        }
        else
        {
            hi = second;
            second = first;
            second_value = first_value;
            first = hi - (FONT_INVERSE_GOLDEN * (hi - lo));
            first_value = EMBED_CALL(inverse_value, FontInverseCtx, .curve = curve, .matrix = args->matrix,
                                     .scale = args->scale, .qx = args->qx, .qy = args->qy, .at = first);
        }
    }
    float at = curve->end * ((float)best_seed / (float)seeds);
    at = (first_value > best) ? first : at;
    best = arith_max_f32(best, first_value);
    at = (second_value > best) ? second : at;
    best = arith_max_f32(best, second_value);
    float point[2];
    EMBED_CALL(inverse_point, FontInverseCtx, .curve = curve, .at = at, .point_out = point);
    const float *const matrix = args->matrix;
    const float vx = point[0] - args->qx;
    const float vy = point[1] - args->qy;
    args->point_out[0] = (matrix[0] * vx) + (matrix[2] * vy);
    args->point_out[1] = (matrix[1] * vx) + (matrix[3] * vy);
    return best;
}

// The share of a pixel that the half plane of an edge covers. The edge is a line at `at` pixels from the pixel's
// center, and its normal goes along (qx, qy). The share is the exact area of the half plane inside the pixel. A
// normal of no length takes the axis
EMBED_INLINE float inverse_box_share(const FontInverseCtx *args)
{
    const float length = arith_hypot_f32(args->qx, args->qy);
    const float first = (length > 0.0f) ? (arith_abs_f32(args->qx) / length) : 1.0f;
    const float second = (length > 0.0f) ? (arith_abs_f32(args->qy) / length) : 0.0f;
    const float wide = arith_max_f32(first, second);
    const float narrow = arith_min_f32(first, second);
    const float outer = 0.5f * (wide + narrow);
    const float inner = 0.5f * (wide - narrow);
    const float at = args->at;
    if (at <= -outer)
    {
        return 0.0f;
    }
    if (at >= outer)
    {
        return 1.0f;
    }
    if (at < -inner)
    {
        return ((at + outer) * (at + outer)) / (2.0f * wide * narrow);
    }
    if (at > inner)
    {
        return 1.0f - (((outer - at) * (outer - at)) / (2.0f * wide * narrow));
    }
    return 0.5f + (at / wide);
}

// the pixel y of the curve's point at `at`, less the pixel y of the pixel's center
EMBED_INLINE float inverse_height(const FontInverseCtx *args)
{
    float point[2];
    EMBED_CALL(inverse_point, FontInverseCtx, .curve = args->curve, .at = args->at, .point_out = point);
    return (args->matrix[1] * (point[0] - args->qx)) + (args->matrix[3] * (point[1] - args->qy));
}

// The crossing of one part of the curve, from `lo` to `hi`, with the ray to the right of the pixel's center. The part
// goes one way in pixel y. The result is 1 where it crosses up, -1 where it crosses down, and 0 where it does not cross
EMBED_INLINE int inverse_part_crossed(const FontInverseCtx *args)
{
    float lo = args->lo;
    float hi = args->hi;
    const float from = EMBED_CALL(inverse_height, FontInverseCtx, .curve = args->curve, .matrix = args->matrix,
                                  .qx = args->qx, .qy = args->qy, .at = lo);
    const float to = EMBED_CALL(inverse_height, FontInverseCtx, .curve = args->curve, .matrix = args->matrix,
                                .qx = args->qx, .qy = args->qy, .at = hi);
    if ((from < 0.0f) == (to < 0.0f))
    {
        return 0;
    }
    for (unsigned int step = 0u; step < FONT_INVERSE_ROOT_STEPS; step += 1u)
    {
        const float middle = 0.5f * (lo + hi);
        const float height = EMBED_CALL(inverse_height, FontInverseCtx, .curve = args->curve, .matrix = args->matrix,
                                        .qx = args->qx, .qy = args->qy, .at = middle);
        const int below = (height < 0.0f) == (from < 0.0f);
        lo = below ? middle : lo;
        hi = below ? hi : middle;
    }
    float point[2];
    EMBED_CALL(inverse_point, FontInverseCtx, .curve = args->curve, .at = 0.5f * (lo + hi), .point_out = point);
    const float across = (args->matrix[0] * (point[0] - args->qx)) + (args->matrix[2] * (point[1] - args->qy));
    if (across <= 0.0f)
    {
        return 0;
    }
    return (to > from) ? 1 : -1;
}

// The two boxes of the curve in pixels from its points, and the extremum of its pixel y. The hull of a Bezier curve's
// points holds the curve, and each box holds the hull. The first box lies along the pixel axes. The second box lies
// along the line from the first point to the last point. A curve whose first and last points are one point takes the
// pixel x axis for that line. Each box of a stroke grows by the widest half of its pen
EMBED_INLINE void inverse_prepared(const FontInverseCtx *args)
{
    FontInverseCurve *const curve = args->curve_out;
    const float *const matrix = args->matrix;
    float pixel_x[4];
    float pixel_y[4];
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        pixel_x[at] = (matrix[0] * curve->x[at]) + (matrix[2] * curve->y[at]) + matrix[4];
        pixel_y[at] = (matrix[1] * curve->x[at]) + (matrix[3] * curve->y[at]) + matrix[5];
    }
    const float chord_x = pixel_x[curve->degree] - pixel_x[0];
    const float chord_y = pixel_y[curve->degree] - pixel_y[0];
    const float chord = arith_hypot_f32(chord_x, chord_y);
    curve->frame[0] = pixel_x[0];
    curve->frame[1] = pixel_y[0];
    curve->frame[2] = (chord > 0.0f) ? (chord_x / chord) : 1.0f;
    curve->frame[3] = (chord > 0.0f) ? (chord_y / chord) : 0.0f;
    curve->box[0] = ARITH_F32_MAX;
    curve->box[1] = ARITH_F32_MAX;
    curve->box[2] = -ARITH_F32_MAX;
    curve->box[3] = -ARITH_F32_MAX;
    curve->span[0] = ARITH_F32_MAX;
    curve->span[1] = -ARITH_F32_MAX;
    curve->span[2] = ARITH_F32_MAX;
    curve->span[3] = -ARITH_F32_MAX;
    for (unsigned int at = 0u; at <= curve->degree; at += 1u)
    {
        curve->box[0] = arith_min_f32(curve->box[0], pixel_x[at]);
        curve->box[1] = arith_min_f32(curve->box[1], pixel_y[at]);
        curve->box[2] = arith_max_f32(curve->box[2], pixel_x[at]);
        curve->box[3] = arith_max_f32(curve->box[3], pixel_y[at]);
        const float from_x = pixel_x[at] - curve->frame[0];
        const float from_y = pixel_y[at] - curve->frame[1];
        const float along = (from_x * curve->frame[2]) + (from_y * curve->frame[3]);
        const float across = (from_y * curve->frame[2]) - (from_x * curve->frame[3]);
        curve->span[0] = arith_min_f32(curve->span[0], along);
        curve->span[1] = arith_max_f32(curve->span[1], along);
        curve->span[2] = arith_min_f32(curve->span[2], across);
        curve->span[3] = arith_max_f32(curve->span[3], across);
    }
    const float half = arith_max_f32(curve->half_from, curve->half_to) * args->scale;
    curve->box[0] -= half;
    curve->box[1] -= half;
    curve->box[2] += half;
    curve->box[3] += half;
    curve->span[0] -= half;
    curve->span[1] += half;
    curve->span[2] -= half;
    curve->span[3] += half;
    curve->split = 1.0f;
    if (curve->degree == 2u)
    {
        const float first = (matrix[1] * curve->x[0]) + (matrix[3] * curve->y[0]);
        const float control = (matrix[1] * curve->x[1]) + (matrix[3] * curve->y[1]);
        const float last = (matrix[1] * curve->x[2]) + (matrix[3] * curve->y[2]);
        const float bend = first - (2.0f * control) + last;
        const float at = (bend != 0.0f) ? ((first - control) / bend) : 1.0f;
        curve->split = ((at > 0.0f) && (at < 1.0f)) ? at : 1.0f;
    }
}

// the square of the distance in pixels from the point (x, y) to the curve's box, 0 inside it
EMBED_INLINE float inverse_box_square(const FontInverseCtx *args)
{
    const float *const box = args->curve->box;
    const float dx = arith_max_f32(arith_max_f32(box[0] - args->qx, args->qx - box[2]), 0.0f);
    const float dy = arith_max_f32(arith_max_f32(box[1] - args->qy, args->qy - box[3]), 0.0f);
    return (dx * dx) + (dy * dy);
}

// the square of the distance in pixels from the point (x, y) to the curve's box along its first and last points, 0
// inside it
EMBED_INLINE float inverse_frame_square(const FontInverseCtx *args)
{
    const float *const frame = args->curve->frame;
    const float *const span = args->curve->span;
    const float from_x = args->qx - frame[0];
    const float from_y = args->qy - frame[1];
    const float along = (from_x * frame[2]) + (from_y * frame[3]);
    const float across = (from_y * frame[2]) - (from_x * frame[3]);
    const float past_along = arith_max_f32(arith_max_f32(span[0] - along, along - span[1]), 0.0f);
    const float past_across = arith_max_f32(arith_max_f32(span[2] - across, across - span[3]), 0.0f);
    return (past_along * past_along) + (past_across * past_across);
}

// One shape of edges at one pixel: its winding, the value of its nearest edge, and the way to that edge
typedef struct
{
    int winding;
    float best;
    float way[2];
} FontInverseShape;

// The share of one pixel that the shape `shape` covers, with each edge moved `reach` pixels away from the ink. The
// value of an edge is the negative distance to it, and the winding gives its side
typedef struct
{
    const FontInverseShape *shape;
    float reach;
} FontInverseShapeCtx;
EMBED_INLINE float inverse_shape_share(const FontInverseShapeCtx *args)
{
    const FontInverseShape *const shape = args->shape;
    const float distance = (shape->best > -ARITH_F32_MAX) ? -shape->best : ARITH_F32_MAX;
    const float signed_distance = (shape->winding != 0) ? distance : -distance;
    return EMBED_CALL(inverse_box_share, FontInverseCtx, .at = signed_distance + args->reach, .qx = shape->way[0],
                      .qy = shape->way[1]);
}

// The share of one pixel, its center at (x, y) in pixels. A run of edges with one matrix is one shape, with its own
// winding and its own distance to its nearest edge. Thus the edge of a shape inside another shape leaves no seam. The
// strokes give the greatest value of all of them. The share is the greatest of the shapes and the strokes. A draw
// whose `fill` is 1 takes each curve as an edge
typedef struct
{
    const FontInverseCfg *draw;
    float x;
    float y;
} FontInverseShareCtx;
EMBED_INLINE float inverse_share(const FontInverseShareCtx *args)
{
    const FontInverseCfg *const draw = args->draw;
    const float reach = draw->reach;
    // a half plane covers part of a pixel out to half the pixel's diagonal from its center
    const float near = FONT_INVERSE_HALF_DIAGONAL + reach;
    // the cull compares squares, and so takes no root for each curve at each pixel
    const float near_square = near * near;
    float filled = 0.0f;
    int open = 0;
    unsigned int open_place = 0u;
    FontInverseShape shape = {0, -ARITH_F32_MAX, {0.0f, 0.0f}};
    float best = -ARITH_F32_MAX;
    float way[2] = {0.0f, 0.0f};
    for (unsigned int at = 0u; at < draw->count; at += 1u)
    {
        const FontInverseCurve *const curve = &draw->curves[at];
        const unsigned int place = curve->matrix;
        if ((place >= draw->matrices) || (place >= FONT_INVERSE_MATRICES) || (s_scale[place] == 0.0f))
        {
            continue;
        }
        const float *const inverse = s_inverse[place];
        const float qx = (inverse[0] * args->x) + (inverse[2] * args->y) + inverse[4];
        const float qy = (inverse[1] * args->x) + (inverse[3] * args->y) + inverse[5];
        const float *const matrix = draw->matrix[place];
        const float *const box = curve->box;
        const int edge = (draw->fill != 0) || (curve->outline != 0u);
        // an edge with a new matrix ends the shape before it
        if (edge && open && (place != open_place))
        {
            const float ended = EMBED_CALL(inverse_shape_share, FontInverseShapeCtx, .shape = &shape, .reach = reach);
            filled = arith_max_f32(filled, ended);
            shape = (FontInverseShape){0, -ARITH_F32_MAX, {0.0f, 0.0f}};
        }
        open = open || edge;
        open_place = edge ? place : open_place;
        if (edge && (args->y >= box[1]) && (args->y <= box[3]) && (args->x < box[2]))
        {
            shape.winding += EMBED_CALL(inverse_part_crossed, FontInverseCtx, .curve = curve, .matrix = matrix,
                                        .qx = qx, .qy = qy, .lo = 0.0f, .hi = curve->split);
            shape.winding += (curve->split < 1.0f)
                                 ? EMBED_CALL(inverse_part_crossed, FontInverseCtx, .curve = curve, .matrix = matrix,
                                              .qx = qx, .qy = qy, .lo = curve->split, .hi = 1.0f)
                                 : 0;
        }
        // each box holds the curve with its pen, so a pixel far from either box takes no share from the curve
        if ((EMBED_CALL(inverse_box_square, FontInverseCtx, .curve = curve, .qx = args->x, .qy = args->y) >
             near_square) ||
            (EMBED_CALL(inverse_frame_square, FontInverseCtx, .curve = curve, .qx = args->x, .qy = args->y) >
             near_square))
        {
            continue;
        }
        float toward[2];
        const float value = EMBED_CALL(inverse_best, FontInverseCtx, .curve = curve, .matrix = matrix,
                                       .scale = s_scale[place], .qx = qx, .qy = qy, .point_out = toward);
        float *const kept = edge ? shape.way : way;
        float *const kept_best = edge ? &shape.best : &best;
        kept[0] = (value > *kept_best) ? toward[0] : kept[0];
        kept[1] = (value > *kept_best) ? toward[1] : kept[1];
        *kept_best = arith_max_f32(*kept_best, value);
        // A pixel whose center lies a pixel inside a pen is whole. No share is more than whole, so the curves after
        // this one cannot change the share
        if (!edge && ((best + reach) >= 1.0f))
        {
            return 1.0f;
        }
    }
    const float stroked = EMBED_CALL(inverse_box_share, FontInverseCtx, .at = best + reach, .qx = way[0], .qy = way[1]);
    const float last = open ? EMBED_CALL(inverse_shape_share, FontInverseShapeCtx, .shape = &shape, .reach = reach)
                            : 0.0f;
    return arith_max_f32(stroked, arith_max_f32(filled, last));
}

void font_inverse_draw(const FontInverseCfg *args)
{
    const unsigned int matrices = (args->matrices < FONT_INVERSE_MATRICES) ? args->matrices : FONT_INVERSE_MATRICES;
    for (unsigned int place = 0u; place < matrices; place += 1u)
    {
        const float *const matrix = args->matrix[place];
        const float determinant = (matrix[0] * matrix[3]) - (matrix[1] * matrix[2]);
        float *const inverse = s_inverse[place];
        s_scale[place] = (determinant != 0.0f) ? arith_root_f32(arith_abs_f32(determinant)) : 0.0f;
        const float over = (determinant != 0.0f) ? (1.0f / determinant) : 0.0f;
        inverse[0] = matrix[3] * over;
        inverse[1] = -matrix[1] * over;
        inverse[2] = -matrix[2] * over;
        inverse[3] = matrix[0] * over;
        inverse[4] = -((inverse[0] * matrix[4]) + (inverse[2] * matrix[5]));
        inverse[5] = -((inverse[1] * matrix[4]) + (inverse[3] * matrix[5]));
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        FontInverseCurve *const curve = &args->curves[at];
        if (curve->matrix >= matrices)
        {
            continue;
        }
        EMBED_CALL(inverse_prepared, FontInverseCtx, .matrix = args->matrix[curve->matrix],
                   .scale = s_scale[curve->matrix], .curve_out = curve);
    }
    for (unsigned long long row = 0ULL; row < args->height; row += 1ULL)
    {
        for (unsigned long long column = 0ULL; column < args->width; column += 1ULL)
        {
            // a pixel's place is far inside what a float holds whole
            args->cover[(row * args->width) + column] =
                EMBED_CALL(inverse_share, FontInverseShareCtx, .draw = args, .x = args->origin_x + (float)column + 0.5f,
                           .y = args->origin_y - (float)row - 0.5f);
        }
    }
}
