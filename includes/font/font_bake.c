// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_bake.c: a font program baked into a sheet of glyph cells. Each glyph with a character gets one record and one
// cell. A locale layer puts its form of a glyph and its order array in place of the base's.
//
// A stroke becomes one closed contour. The contour follows the left side of the pen along the stroke's path. It turns
// at the end by the stroke's tip, and comes back along the right side. The pen's width goes from the width at the start
// to the width at the end. All the contours of a glyph go to the one rasterizer (coverage.h) in one draw by the nonzero
// rule. The draw's floats and edges lie in one cell of the temporary tier, which goes back before the bake returns.
//
// The sheet is one movable cell of the caller's owner. The tables of points are static arrays at compile-time bounds.
// The shape is the read of png.c: one temporary cell, given back before the return
#include "../arith/arith.h"
#include "../coverage/coverage.h"
#include "../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "font_program.h"
#include "memoria_operor/memoria_operor.h"

// The segments of a path and the segments of the half turn at a stop. Then the points that the contour of one stroke
// holds at most, and the points of one glyph
#define FONT_BAKE_STEPS 16u
#define FONT_BAKE_CAP 8u
#define FONT_BAKE_STROKE_POINTS ((2u * (FONT_BAKE_STEPS + 1u)) + (2u * FONT_BAKE_CAP) + 2u)
#define FONT_BAKE_POINTS (FONT_PROGRAM_STROKES * FONT_BAKE_STROKE_POINTS)

// the bounds of the pen in percent of its width
#define FONT_BAKE_PEN_MIN 1u
#define FONT_BAKE_PEN_MAX 400u

// the share of a sweep's path, at its end, where the pen's width goes down to nothing
#define FONT_BAKE_SWEEP 0.25f

// the cosine and the sine of k eighths of a half turn, for k from 0 to 8
static const float s_cosines[FONT_BAKE_CAP + 1u] = {1.0f,         0.92387953f,  0.70710678f,  0.38268343f, 0.0f,
                                                    -0.38268343f, -0.70710678f, -0.92387953f, -1.0f};
static const float s_sines[FONT_BAKE_CAP + 1u] = {0.0f,        0.38268343f, 0.70710678f, 0.92387953f, 1.0f,
                                                  0.92387953f, 0.70710678f, 0.38268343f, 0.0f};

// the points of the contours of one glyph in pixels with y up, and the end of each contour
static float s_x[FONT_BAKE_POINTS];
static float s_y[FONT_BAKE_POINTS];
static unsigned int s_end[FONT_PROGRAM_STROKES];

// the move and the scale that the components around a stroke give it, in design units
typedef struct
{
    float dx;
    float dy;
    float scale;
} FontPlace;

// the counts of the points and the contours of one glyph as they fill
typedef struct
{
    unsigned int points;
    unsigned int contours;
} FontMade;

typedef struct
{
    const FontProgram *program;
    const FontStroke *stroke;
    FontPlace place;
    FontMade *made;
    float pixels_a_unit;
    float pen;
    float at;
    float center_x;
    float center_y;
    float half;
    float sign;
    float *point_out;
    float *way_out;
    float *across_out;
    unsigned int glyph;
    unsigned int base;
    unsigned int layer;
    unsigned int code;
    unsigned int fact;
    unsigned int fallback;
    FontSheetGlyph *record;
} FontBakeCtx;

// The point of the stroke's path at `at` into `point_out`, and the way of the path there into `way_out`. A line takes
// its first two points, a quadratic curve three and a cubic curve four
EMBED_INLINE void font_path_point(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    const float t = args->at;
    const float u = 1.0f - t;
    float weights[4] = {u, t, 0.0f, 0.0f};
    float slopes[4] = {-1.0f, 1.0f, 0.0f, 0.0f};
    if (stroke->kind == FONT_STROKE_QUAD)
    {
        weights[0] = u * u;
        weights[1] = 2.0f * u * t;
        weights[2] = t * t;
        slopes[0] = -2.0f * u;
        slopes[1] = 2.0f * (u - t);
        slopes[2] = 2.0f * t;
    }
    else if (stroke->kind == FONT_STROKE_CUBIC)
    {
        weights[0] = u * u * u;
        weights[1] = 3.0f * u * u * t;
        weights[2] = 3.0f * u * t * t;
        weights[3] = t * t * t;
        slopes[0] = -3.0f * u * u;
        slopes[1] = 3.0f * u * (u - (2.0f * t));
        slopes[2] = 3.0f * t * ((2.0f * u) - t);
        slopes[3] = 3.0f * t * t;
    }
    float *const point = args->point_out;
    float *const way = args->way_out;
    point[0] = 0.0f;
    point[1] = 0.0f;
    way[0] = 0.0f;
    way[1] = 0.0f;
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
        point[0] += weights[control] * (float)stroke->x[control];
        point[1] += weights[control] * (float)stroke->y[control];
        way[0] += slopes[control] * (float)stroke->x[control];
        way[1] += slopes[control] * (float)stroke->y[control];
    }
}

// The point, the unit way and the left side of the path at `at`. A path with no length goes to the right
EMBED_INLINE void font_way_unit(const FontBakeCtx *args)
{
    EMBED_CALL(font_path_point, FontBakeCtx, .stroke = args->stroke, .at = args->at, .point_out = args->point_out,
               .way_out = args->way_out);
    float *const way = args->way_out;
    const float length = arith_hypot_f32(way[0], way[1]);
    way[0] = (length > 0.0f) ? (way[0] / length) : 1.0f;
    way[1] = (length > 0.0f) ? (way[1] / length) : 0.0f;
    args->across_out[0] = -way[1];
    args->across_out[1] = way[0];
}

// The half width of the pen at `at` along the stroke, in design units. A sweep goes down to nothing over its last
// quarter
EMBED_INLINE float font_half_width(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    // a width is from 0 to FONT_PROGRAM_EM_MAX, which a float holds whole
    const float from = (float)stroke->width_from;
    const float to = (float)stroke->width_to;
    float half = 0.5f * args->pen * (from + ((to - from) * args->at));
    if ((stroke->tip == FONT_TIP_SWEEP) && (args->at > 1.0f - FONT_BAKE_SWEEP))
    {
        half *= (1.0f - args->at) / FONT_BAKE_SWEEP;
    }
    return half;
}

// The design point at `center_x` and `center_y`, placed by the components, put after the glyph's points in pixels
EMBED_INLINE void font_point_put(const FontBakeCtx *args)
{
    FontMade *const made = args->made;
    if (made->points >= FONT_BAKE_POINTS)
    {
        return;
    }
    const float x = args->place.dx + (args->place.scale * args->center_x);
    const float y = args->place.dy + (args->place.scale * args->center_y);
    s_x[made->points] = x * args->pixels_a_unit;
    s_y[made->points] = -y * args->pixels_a_unit;
    made->points += 1u;
}

// The half turn of a stop around the center. It goes from the side `across_out` through the way `way_out` to the
// other side, at the radius `half`
EMBED_INLINE void font_cap_put(const FontBakeCtx *args)
{
    const float *const across = args->across_out;
    const float *const way = args->way_out;
    for (unsigned int step = 1u; step < FONT_BAKE_CAP; step += 1u)
    {
        EMBED_CALL(
            font_point_put, FontBakeCtx, .made = args->made, .place = args->place, .pixels_a_unit = args->pixels_a_unit,
            .center_x = args->center_x + (args->half * ((across[0] * s_cosines[step]) + (way[0] * s_sines[step]))),
            .center_y = args->center_y + (args->half * ((across[1] * s_cosines[step]) + (way[1] * s_sines[step]))));
    }
}

// A dot: a whole turn of the pen's half width around its point, in the turn of the contour of a line
EMBED_INLINE void font_dot_made(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    const float half = EMBED_CALL(font_half_width, FontBakeCtx, .stroke = stroke, .pen = args->pen, .at = 0.0f);
    for (unsigned int step = 0u; step < 2u * FONT_BAKE_CAP; step += 1u)
    {
        const unsigned int angle = step % FONT_BAKE_CAP;
        const float sign = (step < FONT_BAKE_CAP) ? 1.0f : -1.0f;
        // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
        EMBED_CALL(font_point_put, FontBakeCtx, .made = args->made, .place = args->place,
                   .pixels_a_unit = args->pixels_a_unit,
                   .center_x = (float)stroke->x[0] + (sign * half * s_sines[angle]),
                   .center_y = (float)stroke->y[0] + (sign * half * s_cosines[angle]));
    }
}

// One side of a stroke: the left side forward where `sign` is 1, and the right side back where it is -1
EMBED_INLINE void font_side_made(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    const unsigned int steps = ((stroke->kind == FONT_STROKE_LINE) && (stroke->tip != FONT_TIP_SWEEP) &&
                                (stroke->width_from == stroke->width_to))
                                   ? 1u
                                   : FONT_BAKE_STEPS;
    float point[2];
    float way[2];
    float across[2];
    for (unsigned int step = 0u; step <= steps; step += 1u)
    {
        // a step is at most FONT_BAKE_STEPS, which a float holds whole
        const float at = (args->sign > 0.0f) ? ((float)step / (float)steps) : ((float)(steps - step) / (float)steps);
        EMBED_CALL(font_way_unit, FontBakeCtx, .stroke = stroke, .at = at, .point_out = point, .way_out = way,
                   .across_out = across);
        const float half = EMBED_CALL(font_half_width, FontBakeCtx, .stroke = stroke, .pen = args->pen, .at = at);
        EMBED_CALL(font_point_put, FontBakeCtx, .made = args->made, .place = args->place,
                   .pixels_a_unit = args->pixels_a_unit, .center_x = point[0] + (args->sign * half * across[0]),
                   .center_y = point[1] + (args->sign * half * across[1]));
    }
}

// The turn of a stroke at one end: at the end where `sign` is 1, and at the start where it is -1. The start always
// stops. The end stops, hooks back to the right side, or comes to a point as a sweep
EMBED_INLINE void font_end_made(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    const float at = (args->sign > 0.0f) ? 1.0f : 0.0f;
    float point[2];
    float way[2];
    float across[2];
    EMBED_CALL(font_way_unit, FontBakeCtx, .stroke = stroke, .at = at, .point_out = point, .way_out = way,
               .across_out = across);
    const float half = EMBED_CALL(font_half_width, FontBakeCtx, .stroke = stroke, .pen = args->pen, .at = at);
    if ((args->sign > 0.0f) && (stroke->tip == FONT_TIP_HOOK))
    {
        EMBED_CALL(font_point_put, FontBakeCtx, .made = args->made, .place = args->place,
                   .pixels_a_unit = args->pixels_a_unit,
                   .center_x = point[0] - (3.0f * half * across[0]) - (half * way[0]),
                   .center_y = point[1] - (3.0f * half * across[1]) - (half * way[1]));
        return;
    }
    if ((args->sign > 0.0f) && (stroke->tip == FONT_TIP_SWEEP))
    {
        return;
    }
    float side[2] = {args->sign * across[0], args->sign * across[1]};
    float along[2] = {args->sign * way[0], args->sign * way[1]};
    EMBED_CALL(font_cap_put, FontBakeCtx, .made = args->made, .place = args->place,
               .pixels_a_unit = args->pixels_a_unit, .center_x = point[0], .center_y = point[1], .half = half,
               .across_out = side, .way_out = along);
}

// One stroke as one closed contour, put after the glyph's contours
EMBED_INLINE void font_stroke_made(const FontBakeCtx *args)
{
    FontMade *const made = args->made;
    if (made->contours >= FONT_PROGRAM_STROKES)
    {
        return;
    }
    if (args->stroke->kind == FONT_STROKE_DOT)
    {
        EMBED_CALL(font_dot_made, FontBakeCtx, .stroke = args->stroke, .made = made, .place = args->place,
                   .pixels_a_unit = args->pixels_a_unit, .pen = args->pen);
    }
    else
    {
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const float sign = (side == 0u) ? 1.0f : -1.0f;
            EMBED_CALL(font_side_made, FontBakeCtx, .stroke = args->stroke, .made = made, .place = args->place,
                       .pixels_a_unit = args->pixels_a_unit, .pen = args->pen, .sign = sign);
            EMBED_CALL(font_end_made, FontBakeCtx, .stroke = args->stroke, .made = made, .place = args->place,
                       .pixels_a_unit = args->pixels_a_unit, .pen = args->pen, .sign = sign);
        }
    }
    s_end[made->contours] = made->points;
    made->contours += 1u;
}

// The strokes of the glyph `glyph` in their order, with its components at their places. The read holds the depth of
// components to FONT_PROGRAM_DEPTH, and a component comes before each glyph that uses it. Thus this call ends
static void font_glyph_made(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    const FontGlyph *const glyph = &program->glyph[args->glyph];
    unsigned int use = glyph->use_first;
    const unsigned int uses_end = glyph->use_first + glyph->use_count;
    for (unsigned int own = 0u; own <= glyph->stroke_count; own += 1u)
    {
        for (; (use < uses_end) && (program->use[use].at == own); use += 1u)
        {
            const FontUse *const component = &program->use[use];
            // a move is within twice FONT_PROGRAM_EM_MAX of 0, and a scale is at most 1000, which floats hold whole
            const FontPlace place = {args->place.dx + (args->place.scale * (float)component->dx),
                                     args->place.dy + (args->place.scale * (float)component->dy),
                                     args->place.scale * ((float)component->scale / 100.0f)};
            font_glyph_made(&(FontBakeCtx){.program = program,
                                           .glyph = component->component,
                                           .place = place,
                                           .made = args->made,
                                           .pixels_a_unit = args->pixels_a_unit,
                                           .pen = args->pen});
        }
        if (own < glyph->stroke_count)
        {
            EMBED_CALL(font_stroke_made, FontBakeCtx, .stroke = &program->stroke[glyph->stroke_first + own],
                       .made = args->made, .place = args->place, .pixels_a_unit = args->pixels_a_unit,
                       .pen = args->pen);
        }
    }
}

// 1 where a rule puts the strokes of the component `glyph` last
EMBED_INLINE int font_rule_last(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    for (unsigned int rule = 0u; rule < program->rules; rule += 1u)
    {
        if ((program->rule[rule].form == FONT_RULE_LAST) && (program->rule[rule].component == args->glyph))
        {
            return 1;
        }
    }
    return 0;
}

// The order array of the glyph `glyph` where no order names it. The strokes go in the order of the program, and the
// strokes of a component that a rule puts last go after the rest
EMBED_INLINE void font_order_made(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    const FontGlyph *const glyph = &program->glyph[args->glyph];
    FontSheetGlyph *const record = args->record;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        unsigned int number = 1u;
        unsigned int use = glyph->use_first;
        const unsigned int uses_end = glyph->use_first + glyph->use_count;
        for (unsigned int own = 0u; own <= glyph->stroke_count; own += 1u)
        {
            for (; (use < uses_end) && (program->use[use].at == own); use += 1u)
            {
                const unsigned int component = program->use[use].component;
                const unsigned int strokes = program->glyph[component].strokes;
                const int last = EMBED_CALL(font_rule_last, FontBakeCtx, .program = program, .glyph = component);
                for (unsigned int stroke = 0u; (stroke < strokes) && (last == (int)pass); stroke += 1u)
                {
                    // a stroke's number is at most FONT_PROGRAM_STROKES, inside a byte
                    record->piece[record->pieces] = (unsigned char)(number + stroke);
                    record->pieces += 1u;
                }
                number += strokes;
            }
            if ((own < glyph->stroke_count) && (pass == 0u))
            {
                record->piece[record->pieces] = (unsigned char)number;
                record->pieces += 1u;
            }
            number += (own < glyph->stroke_count) ? 1u : 0u;
        }
    }
}

// The order array of the glyph `glyph` into the record. An order of the layer comes first, then an order of the base,
// then the order of the program
EMBED_INLINE void font_order_put(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    FontSheetGlyph *const record = args->record;
    const FontOrder *found = NULL;
    for (unsigned int at = 0u; at < program->orders; at += 1u)
    {
        const FontOrder *const order = &program->order[at];
        const int ours = order->glyph == args->glyph;
        found = (ours && (order->layer == args->layer) && (args->layer != FONT_BASE)) ? order : found;
        found = (ours && (order->layer == FONT_BASE) && (found == NULL)) ? order : found;
    }
    record->pieces = 0u;
    if (found == NULL)
    {
        EMBED_CALL(font_order_made, FontBakeCtx, .program = program, .glyph = args->glyph, .record = record);
        return;
    }
    record->pieces = found->count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->piece, .src = found->piece, .bytes = found->count);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->joined, .src = found->joined, .bytes = found->count);
}

// The value of the fact `fact` of the character `code`, or `fallback` where no range holds it. The ranges go by fact
// and first character. A binary search finds the last range of the fact that begins at or before the character
EMBED_INLINE unsigned int font_fact_of(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    unsigned int low = 0u;
    unsigned int high = program->ranges;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const FontRange *const range = &program->range[middle];
        const int before = (range->fact < args->fact) || ((range->fact == args->fact) && (range->first <= args->code));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    const FontRange *const range = (low > 0u) ? &program->range[low - 1u] : NULL;
    return ((range != NULL) && (range->fact == args->fact) && (range->last >= args->code)) ? range->value
                                                                                           : args->fallback;
}

// the form of the glyph of the base `base` in the layer `layer`, or `base` where the layer has none
EMBED_INLINE unsigned int font_form_of(const FontBakeCtx *args)
{
    const FontProgram *const program = args->program;
    for (unsigned int glyph = 0u; (args->layer != FONT_BASE) && (glyph < program->glyphs); glyph += 1u)
    {
        if ((program->glyph[glyph].layer == args->layer) && (program->glyph[glyph].base == args->base))
        {
            return glyph;
        }
    }
    return args->base;
}

// The layer whose tag is `tag`, or FONT_BASE where the tag is empty or no layer has it
EMBED_INLINE unsigned int font_layer_of(const FontBakeCfg *args)
{
    const FontProgram *const program = args->program;
    const size_t length =
        (args->tag != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->tag, .cap = FONT_PROGRAM_TAG) : 0u;
    for (unsigned int layer = 0u; (length != 0u) && (length < FONT_PROGRAM_TAG) && (layer < program->layers);
         layer += 1u)
    {
        if ((program->layer[layer].tag[length] == '\0') &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = program->layer[layer].tag, .other = args->tag, .bytes = length) ==
             0))
        {
            return layer;
        }
    }
    return FONT_BASE;
}

// the pixels of one column of a cell at a height of `pixels`, half the height rounded up
EMBED_INLINE unsigned int font_column_of(unsigned int pixels)
{
    return (pixels + 1u) / 2u;
}

unsigned long long font_bake_bytes(const FontBakeCfg *args)
{
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return 0ULL;
    }
    const FontProgram *const program = args->program;
    const unsigned long long cell = (unsigned long long)args->pixels * 2ULL * font_column_of(args->pixels);
    return ((unsigned long long)program->coded * (sizeof(FontSheetGlyph) + cell)) +
           ((unsigned long long)program->kerns * sizeof(FontKern));
}

// A design length in pixels, rounded to the nearest
EMBED_INLINE int font_pixels_of(const FontBakeCtx *args)
{
    // a length is within FONT_PROGRAM_EM_MAX of 0 and the scale at most 16 pixels a unit, inside an int
    return (int)arith_round_f32(args->center_x * args->pixels_a_unit);
}

// The record and the cell of each glyph with a character, into the sheet. The draw's floats, edges and one cell of
// bytes lie in `room`. The answer is FONT_READ, or FONT_NO_CELL where a write passes the sheet
typedef struct
{
    const FontBakeCfg *bake;
    FontSheet *sheet;
    unsigned char *room;
    unsigned int layer;
} FontSheetFillCtx;
EMBED_INLINE unsigned int font_sheet_filled(const FontSheetFillCtx *args)
{
    const FontProgram *const program = args->bake->program;
    const FontSheet *const sheet = args->sheet;
    const unsigned int pixels = args->bake->pixels;
    const unsigned int row = 2u * sheet->column;
    float *const cover = (float *)(void *)args->room;
    void *const edges = args->room + ((unsigned long long)pixels * row * sizeof(float));
    unsigned char *const bytes = (unsigned char *)edges + (FONT_BAKE_POINTS * COVERAGE_EDGE_BYTES);
    // the em is from FONT_PROGRAM_EM_MIN to FONT_PROGRAM_EM_MAX and the pixels at most 256, which floats hold whole
    const float pixels_a_unit = (float)pixels / (float)program->em;
    const float pen = (float)args->bake->pen / 100.0f;
    static FontSheetGlyph s_record;
    for (unsigned int at = 0u; at < program->coded; at += 1u)
    {
        const unsigned int base = program->by_code[at].glyph;
        const unsigned int code = program->by_code[at].code;
        const unsigned int drawn =
            EMBED_CALL(font_form_of, FontBakeCtx, .program = program, .layer = args->layer, .base = base);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_record, .val = 0, .bytes = sizeof(s_record));
        s_record.code = code;
        s_record.width = EMBED_CALL(font_fact_of, FontBakeCtx, .program = program, .fact = FONT_FACT_WIDTH,
                                    .code = code, .fallback = 1u);
        s_record.class_id = EMBED_CALL(font_fact_of, FontBakeCtx, .program = program, .fact = FONT_FACT_CLASS,
                                       .code = code, .fallback = FONT_CLASS_L);
        s_record.join = EMBED_CALL(font_fact_of, FontBakeCtx, .program = program, .fact = FONT_FACT_JOIN, .code = code,
                                   .fallback = FONT_JOIN_NONE);
        s_record.cluster = EMBED_CALL(font_fact_of, FontBakeCtx, .program = program, .fact = FONT_FACT_CLUSTER,
                                      .code = code, .fallback = 0u);
        s_record.cell = at;
        EMBED_CALL(font_order_put, FontBakeCtx, .program = program, .glyph = drawn, .layer = args->layer,
                   .record = &s_record);
        FontMade made = {0u, 0u};
        font_glyph_made(&(FontBakeCtx){.program = program,
                                       .glyph = drawn,
                                       .place = {0.0f, 0.0f, 1.0f},
                                       .made = &made,
                                       .pixels_a_unit = pixels_a_unit,
                                       .pen = pen});
        const unsigned int width = s_record.width * sheet->column;
        EMBED_CALL(coverage.draw, CoverageCfg, .x = s_x, .y = s_y, .end = s_end, .contours = made.contours,
                   .origin_x = 0.0f, .origin_y = 0.0f, .cover = cover, .width = width, .height = pixels,
                   .scratch = edges, .scratch_bytes = FONT_BAKE_POINTS * COVERAGE_EDGE_BYTES);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .val = 0, .bytes = sheet->cell_bytes);
        for (unsigned int down = 0u; down < pixels; down += 1u)
        {
            for (unsigned int across = 0u; across < width; across += 1u)
            {
                // a share is from 0 to 1, and its byte from 0 to 255
                bytes[(down * row) + across] = (unsigned char)arith_round_f32(255.0f * cover[(down * width) + across]);
            }
        }
        const embed_bool written =
            g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                    .offset = at * sizeof(FontSheetGlyph),
                                                                    .src = &s_record,
                                                                    .bytes = sizeof(FontSheetGlyph)}) &&
            g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = sheet->cell,
                                    .offset = sheet->cells_at + (at * sheet->cell_bytes),
                                    .src = bytes,
                                    .bytes = sheet->cell_bytes});
        if (!written)
        {
            return FONT_NO_CELL;
        }
    }
    for (unsigned int at = 0u; at < program->kerns; at += 1u)
    {
        const FontKern *const kern = &program->kern[at];
        // the units of a kern are within FONT_PROGRAM_EM_MAX of 0, which a float holds whole
        const FontKern pixels_kern = {
            kern->left, kern->right,
            EMBED_CALL(font_pixels_of, FontBakeCtx, .center_x = (float)kern->units, .pixels_a_unit = pixels_a_unit)};
        if (!g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                     .offset = sheet->kern_at + (at * sizeof(FontKern)),
                                                                     .src = &pixels_kern,
                                                                     .bytes = sizeof(FontKern)}))
        {
            return FONT_NO_CELL;
        }
    }
    return FONT_READ;
}

unsigned int font_bake(const FontBakeCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sheet, .val = 0, .bytes = sizeof(*sheet));
    const FontProgram *const program = args->program;
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return FONT_PIXELS;
    }
    if ((args->pen < FONT_BAKE_PEN_MIN) || (args->pen > FONT_BAKE_PEN_MAX))
    {
        return FONT_RANGE;
    }
    const unsigned long long bytes = font_bake_bytes(args);
    if (bytes > args->budget)
    {
        return FONT_BUDGET;
    }
    const unsigned int layer = font_layer_of(args);
    // the em is from FONT_PROGRAM_EM_MIN to FONT_PROGRAM_EM_MAX and the pixels at most 256, which floats hold whole
    const float pixels_a_unit = (float)args->pixels / (float)program->em;
    sheet->height = args->pixels;
    sheet->column = font_column_of(args->pixels);
    sheet->cell_bytes = (unsigned long long)args->pixels * 2ULL * sheet->column;
    sheet->step = ((layer != FONT_BASE) && (program->layer[layer].step != FONT_BASE)) ? program->layer[layer].step
                                                                                      : program->step;
    // the baseline is from 0 to the em, and its pixels are from 0 to the height
    sheet->baseline = (unsigned int)EMBED_CALL(font_pixels_of, FontBakeCtx, .center_x = (float)program->baseline,
                                               .pixels_a_unit = pixels_a_unit);
    sheet->glyphs = program->coded;
    sheet->kerns = program->kerns;
    sheet->kern_at = (unsigned long long)program->coded * sizeof(FontSheetGlyph);
    sheet->cells_at = sheet->kern_at + ((unsigned long long)program->kerns * sizeof(FontKern));
    sheet->owner = args->owner;
    const unsigned long long room_bytes = ((unsigned long long)args->pixels * 2ULL * sheet->column * sizeof(float)) +
                                          (FONT_BAKE_POINTS * COVERAGE_EDGE_BYTES) + sheet->cell_bytes;
    unsigned char *const room = g_platform_guard->temporary_buf_alloc(room_bytes, args->owner);
    if (room == NULL)
    {
        return FONT_NO_CELL;
    }
    sheet->cell = (bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(bytes, args->owner) : NULL;
    unsigned int answer = ((sheet->cell == NULL) && (bytes != 0ULL)) ? FONT_NO_CELL : FONT_READ;
    answer = (answer == FONT_READ) ? EMBED_CALL(font_sheet_filled, FontSheetFillCtx, .bake = args, .sheet = sheet,
                                                .room = room, .layer = layer)
                                   : answer;
    g_platform_guard->buf_release(room, args->owner);
    if ((answer != FONT_READ) && (sheet->cell != NULL))
    {
        (void)g_platform_guard->movable_buf_release(sheet->cell, args->owner);
        sheet->cell = NULL;
    }
    return answer;
}

int font_sheet_glyph(const FontSheetCfg *args)
{
    const FontSheet *const sheet = args->sheet;
    unsigned int low = 0u;
    unsigned int high = sheet->glyphs;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (!g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                    .offset = middle * sizeof(FontSheetGlyph),
                                                                    .dst = args->glyph,
                                                                    .bytes = sizeof(FontSheetGlyph)}))
        {
            return 0;
        }
        if (args->glyph->code == args->code)
        {
            return 1;
        }
        low = (args->glyph->code < args->code) ? (middle + 1u) : low;
        high = (args->glyph->code < args->code) ? high : middle;
    }
    return 0;
}

int font_sheet_kern(const FontSheetCfg *args)
{
    const FontSheet *const sheet = args->sheet;
    unsigned int low = 0u;
    unsigned int high = sheet->kerns;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        FontKern kern = {0u, 0u, 0};
        if (!g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = sheet->cell,
                                    .offset = sheet->kern_at + (middle * sizeof(FontKern)),
                                    .dst = &kern,
                                    .bytes = sizeof(FontKern)}))
        {
            return 0;
        }
        if ((kern.left == args->code) && (kern.right == args->right))
        {
            return kern.units;
        }
        const int before = (kern.left < args->code) || ((kern.left == args->code) && (kern.right < args->right));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return 0;
}

int font_sheet_cover(const FontSheetCfg *args)
{
    const FontSheet *const sheet = args->sheet;
    if (args->glyph->cell >= sheet->glyphs)
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(
               &(CarcerMovableCfg){.cell = sheet->cell,
                                   .offset = sheet->cells_at + (args->glyph->cell * sheet->cell_bytes),
                                   .dst = args->cover,
                                   .bytes = sheet->cell_bytes})
               ? 1
               : 0;
}

void font_sheet_release(const FontSheetCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    if (sheet->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(sheet->cell, sheet->owner);
        sheet->cell = NULL;
    }
}
