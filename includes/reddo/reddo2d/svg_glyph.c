// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_glyph.c: the outline of one glyph of a text, in the units of the text. A glyph of a pen program is its strokes,
// as the bake of the program draws them (font_bake.c). A stroke of the pen is a contour round its path. Its sides lie
// a half width of the pen from the path, with a round end at each end of the path. A sweep goes down to a point, a hook
// turns back to the right side, and a dot is a disc. A stroke with an outline puts its edges as they are.
//
// A glyph of the code face is the outline of its TrueType glyph (font_outline.c), with its quadratic curves cut into
// lines. A cut puts a point a step of VECTOR_STEP pixels apart at most
#include "../../base/arith/arith.h"
#include "svg_internal.h"

// a half turn in radians, and the share of the path of a sweep at its end, where the pen goes down to nothing
#define GLYPH_PI 3.14159265358979f
#define GLYPH_SWEEP 0.25f
// the most lines of one curve, and of the half of a round end
#define GLYPH_STEPS 64u
#define GLYPH_ROUND_STEPS 16u

// The move of the components round a stroke in design units, and their scale across and their scale down
typedef struct
{
    float dx;
    float dy;
    float scale_x;
    float scale_y;
} GlyphPlace;

// A path of the pen in design units: its degree and its points, then its half width at its start and at its end.
// Last, 1 in `sweep` where it goes down to a point
typedef struct
{
    unsigned int degree;
    float x[4];
    float y[4];
    float half_from;
    float half_to;
    unsigned int sweep;
} GlyphPath;

// The glyph as it goes into the outline: the program, the map and the pen. Then the place of the components round the
// strokes that go now
typedef struct
{
    const FontProgram *program;
    const SvgGlyphMap *map;
    float pen;
    VectorOutline *outline;
    GlyphPlace place;
} GlyphDraw;

// the design point x, y, placed by the components, put at the end of the outline in the units of the text
static unsigned int glyph_point_put(const GlyphDraw *draw, float x, float y)
{
    const SvgGlyphMap *const map = draw->map;
    const float across = map->scale * (draw->place.dx + (draw->place.scale_x * x));
    const float down = map->scale * ((draw->place.dy + (draw->place.scale_y * y)) - map->baseline);
    return svg_outline_point_put(draw->outline, map->x + across - (map->slant * down), map->y + down);
}

// the steps of a line of `length` design units, a step of VECTOR_STEP pixels at most, from `least` to `most`
static unsigned int glyph_steps(const GlyphDraw *draw, float length, unsigned int least, unsigned int most)
{
    const float scale = arith_max_f32(arith_max_f32(draw->place.scale_x, -draw->place.scale_x),
                                      arith_max_f32(draw->place.scale_y, -draw->place.scale_y));
    const float wanted = arith_ceil_f32(length * scale * draw->map->scale * draw->map->pixels / VECTOR_STEP);
    // the steps lie from `least` to `most`, far inside an unsigned int
    return (wanted < (float)least) ? least : ((wanted > (float)most) ? most : (unsigned int)wanted);
}

// The point of the path at `at` into `point`, and the unit way of the path there into `way`. A path with no length
// goes to the right. A line takes its first two points, a quadratic curve three and a cubic curve four
static void glyph_path_point(const GlyphPath *path, float at, float *point, float *way)
{
    const float rest = 1.0f - at;
    float weights[4] = {rest, at, 0.0f, 0.0f};
    float slopes[4] = {-1.0f, 1.0f, 0.0f, 0.0f};
    if (path->degree == 2u)
    {
        weights[0] = rest * rest;
        weights[1] = 2.0f * rest * at;
        weights[2] = at * at;
        slopes[0] = -2.0f * rest;
        slopes[1] = 2.0f * (rest - at);
        slopes[2] = 2.0f * at;
    }
    else if (path->degree == 3u)
    {
        weights[0] = rest * rest * rest;
        weights[1] = 3.0f * rest * rest * at;
        weights[2] = 3.0f * rest * at * at;
        weights[3] = at * at * at;
        slopes[0] = -3.0f * rest * rest;
        slopes[1] = 3.0f * rest * (rest - (2.0f * at));
        slopes[2] = 3.0f * at * ((2.0f * rest) - at);
        slopes[3] = 3.0f * at * at;
    }
    point[0] = 0.0f;
    point[1] = 0.0f;
    way[0] = 0.0f;
    way[1] = 0.0f;
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        point[0] += weights[control] * path->x[control];
        point[1] += weights[control] * path->y[control];
        way[0] += slopes[control] * path->x[control];
        way[1] += slopes[control] * path->y[control];
    }
    const float length = arith_hypot_f32(way[0], way[1]);
    way[0] = (length > 0.0f) ? (way[0] / length) : 1.0f;
    way[1] = (length > 0.0f) ? (way[1] / length) : 0.0f;
}

// the length of the lines between the points of the path, which no curve of it passes
static float glyph_path_length(const GlyphPath *path)
{
    float length = 0.0f;
    for (unsigned int at = 0u; at < path->degree; at += 1u)
    {
        length += arith_hypot_f32(path->x[at + 1u] - path->x[at], path->y[at + 1u] - path->y[at]);
    }
    return length;
}

// the half width of the pen along the path at `at`, which a sweep takes down to nothing at its end
static float glyph_half(const GlyphPath *path, float at)
{
    const float half = path->half_from + ((path->half_to - path->half_from) * at);
    return ((path->sweep == 1u) && (at > (1.0f - GLYPH_SWEEP))) ? (half * (1.0f - at) / GLYPH_SWEEP) : half;
}

// The half of a round end about the point of the path at `at`, from the side `side` round to its other side. The way
// `ahead` is 1 at the end of the path and -1 at its start. The answer is 1, or 0 where the outline has no room
static unsigned int glyph_round_put(const GlyphDraw *draw, const GlyphPath *path, float at, float ahead)
{
    float point[2];
    float way[2];
    glyph_path_point(path, at, point, way);
    const float half = glyph_half(path, at);
    const unsigned int steps = glyph_steps(draw, GLYPH_PI * half, 2u, GLYPH_ROUND_STEPS);
    unsigned int whole = 1u;
    for (unsigned int step = 1u; (step < steps) && (whole == 1u); step += 1u)
    {
        // a step is at most GLYPH_ROUND_STEPS, which a float holds whole
        const float angle = GLYPH_PI * (float)step / (float)steps;
        const float side = ahead * arith_cos_f32(angle);
        const float forward = ahead * arith_sin_f32(angle);
        whole = glyph_point_put(draw, point[0] + (half * ((-way[1] * side) + (way[0] * forward))),
                                point[1] + (half * ((way[0] * side) + (way[1] * forward))));
    }
    return whole;
}

// The contour from `first` to the end of the outline turned to wind one way, by the sign of its area
static void glyph_wound(VectorOutline *outline, unsigned int first)
{
    const unsigned int end = outline->points_count;
    float area = 0.0f;
    for (unsigned int at = first; at < end; at += 1u)
    {
        const VectorPoint here = outline->points[at];
        const VectorPoint next = outline->points[((at + 1u) < end) ? (at + 1u) : first];
        area += (here.x * next.y) - (next.x * here.y);
    }
    for (unsigned int low = first, high = end - 1u; (area < 0.0f) && (low < high); low += 1u, high -= 1u)
    {
        const VectorPoint kept = outline->points[low];
        outline->points[low] = outline->points[high];
        outline->points[high] = kept;
    }
}

// The contour of the pen along the path: its left side and the round end at its end. Then its right side back and
// the round end at its start. The answer is 1, or 0 where the outline has no room
static unsigned int glyph_path_put(const GlyphDraw *draw, const GlyphPath *path)
{
    VectorOutline *const outline = draw->outline;
    const unsigned int first = outline->points_count;
    const unsigned int steps = glyph_steps(draw, glyph_path_length(path), 1u, GLYPH_STEPS);
    float point[2];
    float way[2];
    unsigned int whole = 1u;
    for (unsigned int side = 0u; (side < 2u) && (whole == 1u); side += 1u)
    {
        // the left side goes from the start, and the right side goes back from the end
        const float across = (side == 0u) ? 1.0f : -1.0f;
        for (unsigned int step = 0u; (step <= steps) && (whole == 1u); step += 1u)
        {
            // a step is at most GLYPH_STEPS, which a float holds whole
            const float at = (float)((side == 0u) ? step : (steps - step)) / (float)steps;
            glyph_path_point(path, at, point, way);
            const float half = across * glyph_half(path, at);
            whole = glyph_point_put(draw, point[0] - (way[1] * half), point[1] + (way[0] * half));
        }
        whole = (whole == 1u) ? glyph_round_put(draw, path, (side == 0u) ? 1.0f : 0.0f, across) : whole;
    }
    if (whole == 1u)
    {
        glyph_wound(outline, first);
    }
    return (whole == 1u) ? svg_outline_contour_ended(outline, first, 1u) : 0u;
}

// The edges of the outline of a stroke as one closed contour. The answer is 1, or 0 where the outline has no room
static unsigned int glyph_edges_put(const GlyphDraw *draw, const FontStroke *stroke)
{
    const FontProgram *const program = draw->program;
    const unsigned int first = draw->outline->points_count;
    unsigned int whole = 1u;
    for (unsigned int at = 0u; (at < stroke->edges) && (whole == 1u); at += 1u)
    {
        const FontEdge *const edge = &program->edge[stroke->edge_first + at];
        GlyphPath path = {.degree =
                              (edge->kind == FONT_STROKE_CUBIC) ? 3u : ((edge->kind == FONT_STROKE_QUAD) ? 2u : 1u)};
        for (unsigned int control = 0u; control < 4u; control += 1u)
        {
            // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
            path.x[control] = (float)edge->x[control];
            path.y[control] = (float)edge->y[control];
        }
        const unsigned int steps = glyph_steps(draw, glyph_path_length(&path), 1u, GLYPH_STEPS);
        float point[2];
        float way[2];
        for (unsigned int step = (at == 0u) ? 0u : 1u; (step <= steps) && (whole == 1u); step += 1u)
        {
            // a step is at most GLYPH_STEPS, which a float holds whole
            glyph_path_point(&path, (float)step / (float)steps, point, way);
            whole = glyph_point_put(draw, point[0], point[1]);
        }
    }
    return (whole == 1u) ? svg_outline_contour_ended(draw->outline, first, 1u) : 0u;
}

// One stroke of the glyph: its edges, or its path with the pen, or a disc for a dot. A stroke with a hook puts its
// hook after it. The answer is 1, or 0 where the outline has no room
static unsigned int glyph_stroke_put(const GlyphDraw *draw, const FontStroke *stroke)
{
    if (stroke->edges > 0u)
    {
        return glyph_edges_put(draw, stroke);
    }
    const unsigned int dot = stroke->kind == FONT_STROKE_DOT;
    // a width is from 0 to FONT_PROGRAM_EM_MAX, which a float holds whole
    GlyphPath path = {.degree =
                          (stroke->kind == FONT_STROKE_CUBIC) ? 3u : ((stroke->kind == FONT_STROKE_QUAD) ? 2u : 1u),
                      .half_from = 0.5f * draw->pen * (float)stroke->width_from,
                      .half_to = 0.5f * draw->pen * (float)(dot ? stroke->width_from : stroke->width_to),
                      .sweep = (!dot && (stroke->tip == FONT_TIP_SWEEP)) ? 1u : 0u};
    for (unsigned int control = 0u; control < 4u; control += 1u)
    {
        // a coordinate is within twice FONT_PROGRAM_EM_MAX of 0, which a float holds whole
        path.x[control] = (float)stroke->x[dot ? 0u : control];
        path.y[control] = (float)stroke->y[dot ? 0u : control];
    }
    // a dot is a path of no length, which its two round ends make a disc
    path.degree = dot ? 1u : path.degree;
    unsigned int whole = glyph_path_put(draw, &path);
    if ((whole == 1u) && !dot && (stroke->tip == FONT_TIP_HOOK))
    {
        float point[2];
        float way[2];
        glyph_path_point(&path, 1.0f, point, way);
        const float half = path.half_to;
        // the hook goes three half widths to the right side and one back, as font_hook_made draws it
        const GlyphPath hook = {.degree = 1u,
                                .x = {point[0], point[0] + (3.0f * half * way[1]) - (half * way[0])},
                                .y = {point[1], point[1] - (3.0f * half * way[0]) - (half * way[1])},
                                .half_from = half,
                                .half_to = 0.0f};
        whole = glyph_path_put(draw, &hook);
    }
    return whole;
}

// The strokes of the glyph `glyph` in their order, with its components at their places. The read holds the depth of
// components to FONT_PROGRAM_DEPTH, and a component comes before each glyph that uses it. Thus this call ends
static unsigned int glyph_strokes_put(const GlyphDraw *draw, unsigned int glyph_at)
{
    const FontProgram *const program = draw->program;
    const FontGlyph *const glyph = &program->glyph[glyph_at];
    unsigned int use = glyph->use_first;
    const unsigned int uses_end = glyph->use_first + glyph->use_count;
    unsigned int whole = 1u;
    for (unsigned int own = 0u; (own <= glyph->stroke_count) && (whole == 1u); own += 1u)
    {
        for (; (use < uses_end) && (program->use[use].at == own) && (whole == 1u); use += 1u)
        {
            const FontUse *const component = &program->use[use];
            GlyphDraw inner = *draw;
            // a move is within twice FONT_PROGRAM_EM_MAX of 0, and a scale is at most 1000, which floats hold whole
            inner.place = (GlyphPlace){draw->place.dx + (draw->place.scale_x * (float)component->dx),
                                       draw->place.dy + (draw->place.scale_y * (float)component->dy),
                                       draw->place.scale_x * ((float)component->scale_x / 100.0f),
                                       draw->place.scale_y * ((float)component->scale_y / 100.0f)};
            whole = glyph_strokes_put(&inner, component->component);
        }
        if ((own < glyph->stroke_count) && (whole == 1u))
        {
            whole = glyph_stroke_put(draw, &program->stroke[glyph->stroke_first + own]);
        }
    }
    return whole;
}

unsigned int svg_glyph_pen_put(const FontProgram *program, unsigned int glyph, const SvgGlyphMap *map, float pen,
                               VectorOutline *outline)
{
    const GlyphDraw draw = {.program = program,
                            .map = map,
                            .pen = pen,
                            .outline = outline,
                            .place = {.dx = 0.0f, .dy = 0.0f, .scale_x = 1.0f, .scale_y = 1.0f}};
    return glyph_strokes_put(&draw, glyph);
}

// the point of the face, through the matrix of its contour, put at the end of the outline in the units of the text
static unsigned int glyph_face_point_put(const SvgGlyphMap *map, const float *matrix, float x, float y,
                                         VectorOutline *outline)
{
    const float across = map->scale * ((matrix[0] * x) + (matrix[2] * y) + matrix[4]);
    // the face goes up from the baseline, and the text goes down
    const float down = -map->scale * ((matrix[1] * x) + (matrix[3] * y) + matrix[5]);
    return svg_outline_point_put(outline, map->x + across - (map->slant * down), map->y + down);
}

unsigned int svg_glyph_face_put(const Font *face, unsigned int glyph, const SvgGlyphMap *map, FontContours *contours,
                                VectorOutline *outline)
{
    static const float s_identity[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    contours->points = 0u;
    contours->contours = 0u;
    contours->matrices = 0u;
    EMBED_CALL(font_outline, FontGlyphMatrixCfg, .font = face, .glyph = glyph, .matrix = s_identity, .depth = 0u,
               .out = contours);
    const GlyphDraw draw = {.map = map, .place = {.scale_x = 1.0f, .scale_y = 1.0f}};
    unsigned int whole = 1u;
    unsigned int start = 0u;
    for (unsigned int contour = 0u; (contour < contours->contours) && (whole == 1u); contour += 1u)
    {
        const unsigned int end =
            (contours->end[contour] < contours->points) ? contours->end[contour] : contours->points;
        const unsigned int count = (end > start) ? (end - start) : 0u;
        const float *const matrix = contours->matrix[contours->placed[contour]];
        const unsigned int first = outline->points_count;
        for (unsigned int at = 0u; (at < count) && (whole == 1u); at += 1u)
        {
            const unsigned int here = start + at;
            if (contours->control[here] != 0u)
            {
                continue;
            }
            whole = glyph_face_point_put(map, matrix, contours->x[here], contours->y[here], outline);
            const unsigned int next = start + ((at + 1u) % count);
            const unsigned int last = start + ((at + 2u) % count);
            if (contours->control[next] == 0u)
            {
                continue;
            }
            // the curve from this point through its control to the point after, with no end of it put twice
            const GlyphPath curve = {.degree = 2u,
                                     .x = {contours->x[here], contours->x[next], contours->x[last]},
                                     .y = {contours->y[here], contours->y[next], contours->y[last]}};
            const unsigned int steps = glyph_steps(&draw, glyph_path_length(&curve), 1u, GLYPH_STEPS);
            float point[2];
            float way[2];
            for (unsigned int step = 1u; (step < steps) && (whole == 1u); step += 1u)
            {
                // a step is at most GLYPH_STEPS, which a float holds whole
                glyph_path_point(&curve, (float)step / (float)steps, point, way);
                whole = glyph_face_point_put(map, matrix, point[0], point[1], outline);
            }
        }
        whole = (whole == 1u) ? svg_outline_contour_ended(outline, first, 1u) : 0u;
        start = end;
    }
    return whole;
}
