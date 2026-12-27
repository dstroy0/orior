// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_bake.c: a font program baked into a sheet of records. Each glyph with a character gets one record, and each kern
// pair its pixels. A locale layer puts its form of a glyph and its order array in place of the base's.
//
// A frame draws one glyph. Each stroke keeps its Bezier path, and the place of its components becomes its matrix. The
// inverse-mapped rasterizer (font_inverse.h) takes each pixel back through that matrix to the path itself. The pen's
// half width there, less the distance to the path, gives the pixel's share. A start and a stop end round.
//
// The pen's width goes from the width at the start to the width at the end. A hook adds a short line from the end,
// back to the right side, that comes to a point. The draw's floats lie in the caller's room.
//
// The sheet is one movable cell of the caller's owner. The window's glyph cache (glyphs.c) keeps the masks that the
// frames draw. The curves and the matrices of a glyph are static arrays at compile-time bounds
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "font_inverse.h"
#include "font_program.h"
#include "memoria_operor/memoria_operor.h"

// the segments of the sum that measures the length of a stroke's path
#define FONT_BAKE_STEPS 16u
// the curves of one glyph: the edges of each stroke, or its curve and its hook
#define FONT_BAKE_CURVES (FONT_PROGRAM_EDGES * FONT_PROGRAM_STROKES)

_Static_assert(FONT_PROGRAM_EDGES >= 2u, "a stroke of the pen puts its curve and its hook in the room of its edges");

_Static_assert(FONT_PROGRAM_STROKES <= FONT_INVERSE_MATRICES, "the rasterizer holds the matrix of each stroke");

// the curves of one glyph in design units, and the matrix of each stroke into pixels with y up
static FontInverseCurve s_curve[FONT_BAKE_CURVES];
static float s_matrix[FONT_PROGRAM_STROKES][6];

// the move that the components around a stroke give it, in design units, and their scale across and their scale down
typedef struct
{
    float dx;
    float dy;
    float scale_x;
    float scale_y;
} FontPlace;

// The counts of the curves and the matrices of one glyph as they fill. Then the number of the next stroke in the order
// of the program. `amount` holds the share of each stroke to draw, from 0 to 1, and EMBED_NULL draws each stroke whole.
// Where `length` is there, the walk draws nothing and puts the length of each stroke in it, in design units
typedef struct
{
    unsigned int curves;
    unsigned int matrices;
    unsigned int number;
    const float *amount;
    float *length;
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
    float *point_out;
    float *way_out;
    float *across_out;
    unsigned int glyph;
    unsigned int base;
    unsigned int layer;
    unsigned int code;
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

// The length of a stroke's path in design units, after the scales of its components, along FONT_BAKE_STEPS segments.
// A dot is as long as its width, at the root of the product of the two scales
EMBED_INLINE float font_length_of(const FontBakeCtx *args)
{
    const FontStroke *const stroke = args->stroke;
    if (stroke->kind == FONT_STROKE_DOT)
    {
        // a width is from 0 to FONT_PROGRAM_EM_MAX, which a float holds whole
        return arith_root_f32(args->place.scale_x * args->place.scale_y) * (float)stroke->width_from;
    }
    float length = 0.0f;
    float before[2];
    float point[2];
    float way[2];
    EMBED_CALL(font_path_point, FontBakeCtx, .stroke = stroke, .at = 0.0f, .point_out = before, .way_out = way);
    for (unsigned int step = 1u; step <= FONT_BAKE_STEPS; step += 1u)
    {
        // a step is at most FONT_BAKE_STEPS, which a float holds whole
        EMBED_CALL(font_path_point, FontBakeCtx, .stroke = stroke, .at = (float)step / (float)FONT_BAKE_STEPS,
                   .point_out = point, .way_out = way);
        length +=
            arith_hypot_f32(args->place.scale_x * (point[0] - before[0]), args->place.scale_y * (point[1] - before[1]));
        before[0] = point[0];
        before[1] = point[1];
    }
    return length;
}

// The hook at the end of a whole stroke into `curve`. It is a line from the end back to the right side, three half
// widths across and one back. The pen's width goes down to nothing along it
typedef struct
{
    const FontStroke *stroke;
    float half;
    FontInverseCurve *curve_out;
} FontHookCtx;
EMBED_INLINE void font_hook_made(const FontHookCtx *args)
{
    float point[2];
    float way[2];
    float across[2];
    EMBED_CALL(font_way_unit, FontBakeCtx, .stroke = args->stroke, .at = 1.0f, .point_out = point, .way_out = way,
               .across_out = across);
    FontInverseCurve *const curve = args->curve_out;
    curve->degree = 1u;
    curve->x[0] = point[0];
    curve->y[0] = point[1];
    curve->x[1] = point[0] - (3.0f * args->half * across[0]) - (args->half * way[0]);
    curve->y[1] = point[1] - (3.0f * args->half * across[1]) - (args->half * way[1]);
    curve->half_from = args->half;
    curve->half_to = 0.0f;
    curve->end = 1.0f;
}

// One stroke as one curve, put after the glyph's curves with the matrix of its place. A whole stroke with a hook puts
// its hook after it. A whole stroke with an outline puts its edges in place of its curve, and the pen does not change
// them. A part of a stroke draws with its pen. The stroke takes the next number of the order of the program. A walk
// that measures puts the stroke's length at its number, and draws nothing
EMBED_INLINE void font_stroke_made(const FontBakeCtx *args)
{
    FontMade *const made = args->made;
    const unsigned int number = made->number;
    made->number += 1u;
    if ((made->matrices >= FONT_PROGRAM_STROKES) || (number >= FONT_PROGRAM_STROKES))
    {
        return;
    }
    if (made->length != EMBED_NULL)
    {
        made->length[number] = EMBED_CALL(font_length_of, FontBakeCtx, .stroke = args->stroke, .place = args->place);
        return;
    }
    const FontStroke *const stroke = args->stroke;
    const float share =
        (stroke->kind == FONT_STROKE_DOT) ? 1.0f : ((made->amount != EMBED_NULL) ? made->amount[number] : 1.0f);
    if ((made->amount != EMBED_NULL) && (made->amount[number] <= 0.0f))
    {
        return;
    }
    // the matrix of the place: design units, moved and scaled by the components, into pixels with y up
    float *const matrix = s_matrix[made->matrices];
    matrix[0] = args->pixels_a_unit * args->place.scale_x;
    matrix[1] = 0.0f;
    matrix[2] = 0.0f;
    matrix[3] = -args->pixels_a_unit * args->place.scale_y;
    matrix[4] = args->pixels_a_unit * args->place.dx;
    matrix[5] = -args->pixels_a_unit * args->place.dy;
    if ((share >= 1.0f) && (stroke->edges > 0u))
    {
        for (unsigned int at = 0u; at < stroke->edges; at += 1u)
        {
            const FontEdge *const edge = &args->program->edge[stroke->edge_first + at];
            FontInverseCurve *const outline = &s_curve[made->curves];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = outline, .val = 0, .bytes = EMBED_SIZEOF(*outline));
            outline->degree = (edge->kind == FONT_STROKE_CUBIC) ? 3u : ((edge->kind == FONT_STROKE_QUAD) ? 2u : 1u);
            for (unsigned int control = 0u; control < 4u; control += 1u)
            {
                // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
                outline->x[control] = (float)edge->x[control];
                outline->y[control] = (float)edge->y[control];
            }
            outline->end = 1.0f;
            outline->outline = 1u;
            outline->matrix = made->matrices;
            made->curves += 1u;
        }
        made->matrices += 1u;
        return;
    }
    FontInverseCurve *const curve = &s_curve[made->curves];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = curve, .val = 0, .bytes = EMBED_SIZEOF(*curve));
    curve->degree = (stroke->kind == FONT_STROKE_CUBIC) ? 3u : ((stroke->kind == FONT_STROKE_QUAD) ? 2u : 1u);
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
        curve->x[control] = (float)stroke->x[(stroke->kind == FONT_STROKE_DOT) ? 0u : control];
        curve->y[control] = (float)stroke->y[(stroke->kind == FONT_STROKE_DOT) ? 0u : control];
    }
    // a width is from 0 to FONT_PROGRAM_EM_MAX, which a float holds whole
    curve->half_from = 0.5f * args->pen * (float)stroke->width_from;
    curve->half_to =
        0.5f * args->pen * (float)((stroke->kind == FONT_STROKE_DOT) ? stroke->width_from : stroke->width_to);
    curve->sweep = (stroke->kind != FONT_STROKE_DOT) && (stroke->tip == FONT_TIP_SWEEP);
    curve->end = share;
    curve->matrix = made->matrices;
    made->curves += 1u;
    if ((share >= 1.0f) && (stroke->kind != FONT_STROKE_DOT) && (stroke->tip == FONT_TIP_HOOK))
    {
        FontInverseCurve *const hook = &s_curve[made->curves];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = hook, .val = 0, .bytes = EMBED_SIZEOF(*hook));
        EMBED_CALL(font_hook_made, FontHookCtx, .stroke = stroke, .half = curve->half_to, .curve_out = hook);
        hook->matrix = made->matrices;
        made->curves += 1u;
    }
    made->matrices += 1u;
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
            const FontPlace place = {args->place.dx + (args->place.scale_x * (float)component->dx),
                                     args->place.dy + (args->place.scale_y * (float)component->dy),
                                     args->place.scale_x * ((float)component->scale_x / 100.0f),
                                     args->place.scale_y * ((float)component->scale_y / 100.0f)};
            font_glyph_made(&(FontBakeCtx){.program = program,
                                           .glyph = component->component,
                                           .place = place,
                                           .made = args->made,
                                           .pixels_a_unit = args->pixels_a_unit,
                                           .pen = args->pen});
        }
        if (own < glyph->stroke_count)
        {
            EMBED_CALL(font_stroke_made, FontBakeCtx, .program = program,
                       .stroke = &program->stroke[glyph->stroke_first + own], .made = args->made, .place = args->place,
                       .pixels_a_unit = args->pixels_a_unit, .pen = args->pen);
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
    const FontOrder *found = EMBED_NULL;
    for (unsigned int at = 0u; at < program->orders; at += 1u)
    {
        const FontOrder *const order = &program->order[at];
        const int ours = order->glyph == args->glyph;
        found = (ours && (order->layer == args->layer) && (args->layer != FONT_BASE)) ? order : found;
        found = (ours && (order->layer == FONT_BASE) && (found == EMBED_NULL)) ? order : found;
    }
    record->pieces = 0u;
    if (found == EMBED_NULL)
    {
        EMBED_CALL(font_order_made, FontBakeCtx, .program = program, .glyph = args->glyph, .record = record);
        return;
    }
    record->pieces = found->count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->piece, .src = found->piece, .bytes = found->count);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->joined, .src = found->joined, .bytes = found->count);
}

// The facts of the category of the character `code` into the record: its width, its step, its joins and the neighbor
// that it draws onto. A character in no category is 1 cell wide, steps as the font steps, joins nothing and takes a
// cell of its own
EMBED_INLINE void font_facts_put(const FontBakeCtx *args)
{
    FontSheetGlyph *const record = args->record;
    const FontCategory *const category = font_program_category(args->program, args->code);
    record->width = (category != EMBED_NULL) ? category->width : 1u;
    record->step = (category != EMBED_NULL) ? category->step : FONT_DIRECTION_NONE;
    record->joins = (category != EMBED_NULL) ? category->joins : 0u;
    record->onto = (category != EMBED_NULL) ? category->onto : FONT_DIRECTION_NONE;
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
    const embed_word length = (args->tag != EMBED_NULL)
                                  ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->tag, .cap = FONT_PROGRAM_TAG)
                                  : 0u;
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

unsigned long long font_bake_bytes(const FontBakeCfg *args)
{
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return 0ULL;
    }
    const FontProgram *const program = args->program;
    return ((unsigned long long)program->coded * EMBED_SIZEOF(FontSheetGlyph)) +
           ((unsigned long long)program->kerns * EMBED_SIZEOF(FontKern));
}

unsigned long long font_bake_frame_bytes(const FontBakeCfg *args)
{
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return 0ULL;
    }
    // the floats of a cell two columns wide
    return (unsigned long long)args->pixels * 2ULL * FONT_PROGRAM_COLUMN(args->pixels) * EMBED_SIZEOF(float);
}

// A design length in pixels, rounded to the nearest
EMBED_INLINE int font_pixels_of(const FontBakeCtx *args)
{
    // a length is within FONT_PROGRAM_EM_MAX of 0 and the scale at most 16 pixels a unit, inside an int
    return (int)arith_round_f32(args->center_x * args->pixels_a_unit);
}

// The cell of the glyph `glyph`, `width` cells wide, drawn into `bytes_out` at a byte a pixel, `width` columns a row.
// The share of each stroke comes from `amount`, and EMBED_NULL draws each stroke whole. The draw's floats go in `cover`
typedef struct
{
    const FontProgram *program;
    unsigned int glyph;
    unsigned int width;
    unsigned int pixels;
    unsigned int column;
    float pixels_a_unit;
    float pen;
    const float *amount;
    float *cover;
    unsigned char *bytes_out;
} FontCoverCtx;
EMBED_INLINE void font_cover_drawn(const FontCoverCtx *args)
{
    FontMade made = {0u, 0u, 0u, args->amount, EMBED_NULL};
    font_glyph_made(&(FontBakeCtx){.program = args->program,
                                   .glyph = args->glyph,
                                   .place = {0.0f, 0.0f, 1.0f, 1.0f},
                                   .made = &made,
                                   .pixels_a_unit = args->pixels_a_unit,
                                   .pen = args->pen});
    const unsigned int width = args->width * args->column;
    // each pixel goes back through its stroke's matrix to the path, the cell's top left corner at (0, 0)
    EMBED_CALL(font_inverse.draw, FontInverseCfg, .curves = s_curve, .count = made.curves,
               .matrix = (const float (*)[6])s_matrix, .matrices = made.matrices, .fill = 0, .reach = 0.0f,
               .origin_x = 0.0f, .origin_y = 0.0f, .cover = args->cover, .width = width, .height = args->pixels);
    const unsigned long long pixels = (unsigned long long)args->pixels * width;
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // a share is from 0 to 1, and its byte from 0 to 255
        args->bytes_out[at] = (unsigned char)arith_round_f32(255.0f * args->cover[at]);
    }
}

// The record of each glyph with a character, and each kern pair in pixels, into the sheet. The answer is FONT_READ, or
// FONT_NO_CELL where a write passes the sheet
typedef struct
{
    const FontBakeCfg *bake;
    FontSheet *sheet;
    unsigned int layer;
} FontSheetFillCtx;
EMBED_INLINE unsigned int font_sheet_filled(const FontSheetFillCtx *args)
{
    const FontProgram *const program = args->bake->program;
    const FontSheet *const sheet = args->sheet;
    // the em is from FONT_PROGRAM_EM_MIN to FONT_PROGRAM_EM_MAX and the pixels at most 256, which floats hold whole
    const float pixels_a_unit = (float)args->bake->pixels / (float)program->em;
    static FontSheetGlyph s_record;
    for (unsigned int at = 0u; at < program->coded; at += 1u)
    {
        const unsigned int base = program->by_code[at].glyph;
        const unsigned int code = program->by_code[at].code;
        const unsigned int drawn =
            EMBED_CALL(font_form_of, FontBakeCtx, .program = program, .layer = args->layer, .base = base);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_record, .val = 0, .bytes = EMBED_SIZEOF(s_record));
        s_record.code = code;
        EMBED_CALL(font_facts_put, FontBakeCtx, .program = program, .code = code, .record = &s_record);
        EMBED_CALL(font_order_put, FontBakeCtx, .program = program, .glyph = drawn, .layer = args->layer,
                   .record = &s_record);
        if (!g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = sheet->cell,
                                                                     .offset = at * EMBED_SIZEOF(FontSheetGlyph),
                                                                     .src = &s_record,
                                                                     .bytes = EMBED_SIZEOF(FontSheetGlyph)}))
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
        if (!g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = sheet->cell,
                                    .offset = sheet->kern_at + (at * EMBED_SIZEOF(FontKern)),
                                    .src = &pixels_kern,
                                    .bytes = EMBED_SIZEOF(FontKern)}))
        {
            return FONT_NO_CELL;
        }
    }
    return FONT_READ;
}

unsigned int font_bake(const FontBakeCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sheet, .val = 0, .bytes = EMBED_SIZEOF(*sheet));
    const FontProgram *const program = args->program;
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return FONT_PIXELS;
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
    sheet->column = FONT_PROGRAM_COLUMN(args->pixels);
    const int stepped = (layer != FONT_BASE) && (program->layer[layer].step != FONT_DIRECTION_NONE);
    sheet->step = stepped ? program->layer[layer].step : program->step;
    sheet->line = stepped ? program->layer[layer].line : program->line;
    // the baseline is from 0 to the em, and its pixels are from 0 to the height
    sheet->baseline = (unsigned int)EMBED_CALL(font_pixels_of, FontBakeCtx, .center_x = (float)program->baseline,
                                               .pixels_a_unit = pixels_a_unit);
    sheet->glyphs = program->coded;
    sheet->kerns = program->kerns;
    sheet->kern_at = (unsigned long long)program->coded * EMBED_SIZEOF(FontSheetGlyph);
    sheet->owner = args->owner;
    sheet->cell = (bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(bytes, args->owner) : EMBED_NULL;
    unsigned int answer = ((sheet->cell == EMBED_NULL) && (bytes != 0ULL)) ? FONT_NO_CELL : FONT_READ;
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_sheet_filled, FontSheetFillCtx, .bake = args, .sheet = sheet, .layer = layer)
                 : answer;
    if ((answer != FONT_READ) && (sheet->cell != EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_release(sheet->cell, args->owner);
        sheet->cell = EMBED_NULL;
    }
    return answer;
}

// The share of each stroke that a frame draws, into `amount` at the strokes' numbers. The pieces of the record go in
// groups, and a piece that joins the piece before it stays in that piece's group. Each group before `stroke` is whole,
// and the frame draws no group after it. The frame draws the group `stroke` to `share` thousandths of its length, its
// pieces one after the other
typedef struct
{
    const FontSheetGlyph *record;
    const float *length;
    float *amount;
    unsigned int stroke;
    unsigned int share;
} FontAmountCtx;
EMBED_INLINE void font_amounts_put(const FontAmountCtx *args)
{
    const FontSheetGlyph *const record = args->record;
    float total = 0.0f;
    unsigned int group = 0u;
    for (unsigned int piece = 0u; piece < record->pieces; piece += 1u)
    {
        group += ((piece > 0u) && (record->joined[piece] == 0u)) ? 1u : 0u;
        total += (group == args->stroke) ? args->length[record->piece[piece] - 1u] : 0.0f;
    }
    // the share is at most 1000, which a float holds whole
    float left = total * ((float)args->share / 1000.0f);
    group = 0u;
    for (unsigned int piece = 0u; piece < record->pieces; piece += 1u)
    {
        group += ((piece > 0u) && (record->joined[piece] == 0u)) ? 1u : 0u;
        const unsigned int number = record->piece[piece] - 1u;
        const float length = args->length[number];
        float amount = (group < args->stroke) ? 1.0f : 0.0f;
        if (group == args->stroke)
        {
            amount = (length > 0.0f) ? arith_min_f32(1.0f, left / length) : ((left > 0.0f) ? 1.0f : 0.0f);
            amount = arith_max_f32(0.0f, amount);
            left -= length;
        }
        args->amount[number] = amount;
    }
}

unsigned int font_bake_frame(const FontBakeCfg *args)
{
    const FontProgram *const program = args->program;
    FontSheetGlyph *const record = args->glyph_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0, .bytes = EMBED_SIZEOF(*record));
    if ((args->pixels < FONT_PROGRAM_PIXELS_MIN) || (args->pixels > FONT_PROGRAM_PIXELS_MAX))
    {
        return FONT_PIXELS;
    }
    if ((args->pen < FONT_PROGRAM_PEN_MIN) || (args->pen > FONT_PROGRAM_PEN_MAX) || (args->share > 1000u))
    {
        return FONT_RANGE;
    }
    if ((args->room == EMBED_NULL) || (args->room_bytes < font_bake_frame_bytes(args)))
    {
        return FONT_NO_CELL;
    }
    const unsigned int base = font_program_coded(program, args->code);
    if (base == FONT_BASE)
    {
        return FONT_NAME_UNKNOWN;
    }
    const unsigned int layer = font_layer_of(args);
    const unsigned int drawn = EMBED_CALL(font_form_of, FontBakeCtx, .program = program, .layer = layer, .base = base);
    record->code = args->code;
    EMBED_CALL(font_facts_put, FontBakeCtx, .program = program, .code = args->code, .record = record);
    EMBED_CALL(font_order_put, FontBakeCtx, .program = program, .glyph = drawn, .layer = layer, .record = record);
    // the em is from FONT_PROGRAM_EM_MIN to FONT_PROGRAM_EM_MAX and the pixels at most 256, which floats hold whole
    const float pixels_a_unit = (float)args->pixels / (float)program->em;
    const float pen = (float)args->pen / 100.0f;
    static float s_length[FONT_PROGRAM_STROKES];
    static float s_amount[FONT_PROGRAM_STROKES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_length, .val = 0, .bytes = EMBED_SIZEOF(s_length));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_amount, .val = 0, .bytes = EMBED_SIZEOF(s_amount));
    FontMade measured = {0u, 0u, 0u, EMBED_NULL, s_length};
    font_glyph_made(&(FontBakeCtx){.program = program,
                                   .glyph = drawn,
                                   .place = {0.0f, 0.0f, 1.0f, 1.0f},
                                   .made = &measured,
                                   .pixels_a_unit = pixels_a_unit,
                                   .pen = pen});
    EMBED_CALL(font_amounts_put, FontAmountCtx, .record = record, .length = s_length, .amount = s_amount,
               .stroke = args->stroke, .share = args->share);
    const unsigned int column = FONT_PROGRAM_COLUMN(args->pixels);
    EMBED_CALL(font_cover_drawn, FontCoverCtx, .program = program, .glyph = drawn, .width = record->width,
               .pixels = args->pixels, .column = column, .pixels_a_unit = pixels_a_unit, .pen = pen, .amount = s_amount,
               .cover = (float *)(void *)args->room, .bytes_out = args->cover_out);
    return FONT_READ;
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
                                                                    .offset = middle * EMBED_SIZEOF(FontSheetGlyph),
                                                                    .dst = args->glyph,
                                                                    .bytes = EMBED_SIZEOF(FontSheetGlyph)}))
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
                                    .offset = sheet->kern_at + (middle * EMBED_SIZEOF(FontKern)),
                                    .dst = &kern,
                                    .bytes = EMBED_SIZEOF(FontKern)}))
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

int font_sheet_move(const FontSheetCfg *args)
{
    // the move across and down of each neighbor, clockwise from the cell above, with y down
    static const int s_across[FONT_DIRECTIONS] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int s_down[FONT_DIRECTIONS] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const int known = args->direction < FONT_DIRECTIONS;
    *args->across_out = known ? s_across[args->direction] : 0;
    *args->down_out = known ? s_down[args->direction] : 0;
    return known;
}

void font_sheet_release(const FontSheetCfg *args)
{
    FontSheet *const sheet = args->sheet_out;
    if (sheet->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(sheet->cell, sheet->owner);
        sheet->cell = EMBED_NULL;
    }
}
