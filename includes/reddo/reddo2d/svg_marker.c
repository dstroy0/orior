// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_marker.c: the markers of SVG. A path, a line, a polyline and a polygon take marker-start at their first vertex,
// marker-end at their last, and marker-mid at each other. A vertex of a path is the end of a command, which the read
// of the path gives (vector_path.c). Each point of the other shapes is a vertex, and the close of a polygon is one too.
//
// A marker turns to the angle of the path at its vertex where its orient is auto. That angle halves the way in and the
// way out, and auto-start-reverse turns the first marker back. A marker scales by the stroke width for strokeWidth
// units. Its viewBox maps into markerWidth by markerHeight, and refX and refY lie on the vertex. Its children paint
// apart, clip to its viewport where its overflow hides, and go over the layer of the shape
#include "../../platform/platform_pool.h"
#include "svg_paint_internal.h"

// a half turn in radians
#define MARKER_PI 3.14159265358979f

// the size of a marker where it gives none
#define MARKER_SIDE 3.0f

// A marker at a vertex: its place in the units of the shape, and the angle of the path there in radians. Then which
// marker it takes, 0 for the start, 1 for the middle and 2 for the end
typedef struct
{
    float x;
    float y;
    float angle;
    unsigned int which;
} MarkerPlace;

// The frame of a marker. It holds 1 in `stroke_units` where the stroke width scales it, and its size. It holds the map
// of its viewBox and the place of its ref after that map. It holds its orient: 1 in `turned` for auto, 1 in `reverse`
// for auto-start-reverse, else the angle. Last come 1 in `clips` where its viewport clips, and 0 in `drawn` for none
typedef struct
{
    unsigned int stroke_units;
    float width;
    float height;
    VectorTransform map;
    float ref_x;
    float ref_y;
    unsigned int turned;
    unsigned int reverse;
    float angle;
    unsigned int clips;
    unsigned int drawn;
} MarkerFrame;

// The angle of `value` in radians into `angle`: a number with deg, rad, grad, turn or no unit, which is deg. The answer
// is REDDO2D_READ, REDDO2D_NUMBER, or REDDO2D_UNKNOWN for another unit
static unsigned int marker_angle_read(const char *text, Reddo2dXmlPiece value, float *angle)
{
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + value.at,
                                                         .cap = value.length, .other = "+-.0123456789");
    const Reddo2dXmlPiece unit = {.at = value.at + length, .length = value.length - length};
    unsigned int count = 0u;
    const unsigned int answer = EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = text,
                                           .piece = (Reddo2dXmlPiece){.at = value.at, .length = length},
                                           .numbers_out = angle, .numbers_room = 1u, .count_out = &count);
    const float factor = ((unit.length == 0u) || svg_is(text, unit, "deg")) ? (MARKER_PI / 180.0f)
                         : svg_is(text, unit, "rad")                        ? 1.0f
                         : svg_is(text, unit, "grad")                       ? (MARKER_PI / 200.0f)
                         : svg_is(text, unit, "turn")                       ? (2.0f * MARKER_PI)
                                                                            : 0.0f;
    *angle *= factor;
    return ((answer != REDDO2D_READ) || (count != 1u)) ? REDDO2D_NUMBER
           : (factor == 0.0f)                          ? REDDO2D_UNKNOWN
                                                       : REDDO2D_READ;
}

// The length `name` of the marker into `length`, `first` where it gives none. The words of `words`, three of them,
// stand for 0, a half and all of `side`. The answer is the answer of the read
static unsigned int marker_length(const Reddo2dSvgResource *resource, const Reddo2dXml *xml, const char *name,
                                  const char *const *words, float side, float first, float *length)
{
    const Reddo2dXmlPiece value = svg_trimmed(xml->text, svg_attribute(xml, resource->node, name).value);
    *length = first;
    for (unsigned int word = 0u; (words != EMBED_NULL) && (word < 3u); word += 1u)
    {
        if (svg_is(xml->text, value, words[word]))
        {
            *length = side * (float)word / 2.0f;
            return REDDO2D_READ;
        }
    }
    return (value.length != 0u)
               ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = xml->text, .piece = value,
                            .reference = side, .font_size = resource->style.font_size, .length_out = length)
               : REDDO2D_READ;
}

// The frame of the marker `resource` from its attributes. The answer is REDDO2D_READ, or the refusal of a value
static unsigned int marker_frame_read(const Reddo2dSvgResource *resource, const Reddo2dXml *xml, MarkerFrame *frame)
{
    static const char *const s_across[3] = {"left", "center", "right"};
    static const char *const s_down[3] = {"top", "center", "bottom"};
    const char *const text = xml->text;
    const unsigned int node = resource->node;
    const Reddo2dXmlPiece units = svg_trimmed(text, svg_attribute(xml, node, "markerUnits").value);
    const Reddo2dXmlPiece orient = svg_trimmed(text, svg_attribute(xml, node, "orient").value);
    const SvgAttribute view_box = svg_attribute(xml, node, "viewBox");
    frame->stroke_units = svg_is(text, units, "userSpaceOnUse") ? 0u : 1u;
    frame->turned = (svg_is(text, orient, "auto") || svg_is(text, orient, "auto-start-reverse")) ? 1u : 0u;
    frame->reverse = svg_is(text, orient, "auto-start-reverse") ? 1u : 0u;
    frame->angle = 0.0f;
    frame->width = MARKER_SIDE;
    frame->height = MARKER_SIDE;
    frame->map = SVG_IDENTITY;
    frame->clips = resource->style.overflow_hidden;
    unsigned int answer = ((units.length == 0u) || svg_is(text, units, "strokeWidth") || (frame->stroke_units == 0u))
                              ? REDDO2D_READ
                              : REDDO2D_UNKNOWN;
    answer = ((answer == REDDO2D_READ) && (orient.length != 0u) && (frame->turned == 0u))
                 ? marker_angle_read(text, orient, &frame->angle)
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? marker_length(resource, xml, "markerWidth", EMBED_NULL, MARKER_SIDE, MARKER_SIDE, &frame->width)
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? marker_length(resource, xml, "markerHeight", EMBED_NULL, MARKER_SIDE, MARKER_SIDE, &frame->height)
                 : answer;
    float box[4] = {0.0f, 0.0f, frame->width, frame->height};
    unsigned int count = 0u;
    answer = ((answer == REDDO2D_READ) && (view_box.found == 1u))
                 ? EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = text, .piece = view_box.value,
                              .numbers_out = box, .numbers_room = 4u, .count_out = &count)
                 : answer;
    answer = ((answer == REDDO2D_TABLE_FULL) || ((view_box.found == 1u) && (answer == REDDO2D_READ) && (count != 4u)))
                 ? REDDO2D_WORD_COUNT
                 : answer;
    frame->drawn = (frame->width > 0.0f) && (frame->height > 0.0f) && (box[2] > 0.0f) && (box[3] > 0.0f);
    float ref[2] = {0.0f, 0.0f};
    answer = (answer == REDDO2D_READ) ? marker_length(resource, xml, "refX", s_across, box[2], 0.0f, &ref[0]) : answer;
    answer = (answer == REDDO2D_READ) ? marker_length(resource, xml, "refY", s_down, box[3], 0.0f, &ref[1]) : answer;
    answer = ((answer == REDDO2D_READ) && (count == 4u) && (frame->drawn == 1u))
                 ? svg_view_box_mapped(text, svg_attribute(xml, node, "preserveAspectRatio").value, frame->width,
                                       frame->height, box, &frame->map)
                 : answer;
    const VectorTransform *const map = &frame->map;
    frame->ref_x = (map->scale_x * ref[0]) + (map->skew_x * ref[1]) + map->move_x;
    frame->ref_y = (map->skew_y * ref[0]) + (map->scale_y * ref[1]) + map->move_y;
    return answer;
}

// The way from the point `from` of the contour from `first` to `end` to the next point apart from it, into `way`. A
// `step` of 1 goes on, and -1 goes back, with the way turned to point on. A closed contour goes round past its ends.
// The answer is 1, or 0 where no point lies apart
static unsigned int marker_way(const VectorOutline *outline, const unsigned int *contour, unsigned int from, int step,
                               float *way)
{
    const unsigned int first = contour[0];
    const unsigned int end = contour[1];
    const VectorPoint origin = outline->points[from];
    unsigned int at = from;
    for (unsigned int taken = 1u; taken < (end - first); taken += 1u)
    {
        // the last point of a closed contour is its first point again, which the way round goes past
        const unsigned int on = ((at + 1u) < end) ? (at + 1u) : ((contour[2] == 1u) ? (first + 1u) : end);
        const unsigned int back = (at > first) ? (at - 1u) : ((contour[2] == 1u) ? (end - 2u) : end);
        at = (step > 0) ? on : back;
        if (at >= end)
        {
            return 0u;
        }
        const float across = outline->points[at].x - origin.x;
        const float down = outline->points[at].y - origin.y;
        const float length = arith_hypot_f32(across, down);
        if (length > 1e-6f)
        {
            way[0] = (float)step * across / length;
            way[1] = (float)step * down / length;
            return 1u;
        }
    }
    return 0u;
}

// The places of the markers of the outline at its vertices, `count` of them, into `places`. The answer is the count
// of the places, one more than the vertices where one vertex takes both the start and the end
static unsigned int marker_places_put(const VectorOutline *outline, const unsigned int *vertices, unsigned int count,
                                      MarkerPlace *places)
{
    unsigned int contour = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int point = vertices[at];
        while (((contour + 1u) < outline->contours_count) && (outline->ends[contour] <= point))
        {
            contour += 1u;
        }
        const unsigned int bounds[3] = {(contour != 0u) ? outline->ends[contour - 1u] : 0u, outline->ends[contour],
                                        outline->closed[contour]};
        float in[2] = {0.0f, 0.0f};
        float out[2] = {0.0f, 0.0f};
        const unsigned int has_in = marker_way(outline, bounds, point, -1, in);
        const unsigned int has_out = marker_way(outline, bounds, point, 1, out);
        const float sum[2] = {(float)has_in * in[0] + (float)has_out * out[0],
                              (float)has_in * in[1] + (float)has_out * out[1]};
        // a turn back has no half way, and takes the way in
        const unsigned int half = (has_in == 1u) && (has_out == 1u) && (arith_hypot_f32(sum[0], sum[1]) > 1e-6f);
        const float *const way = (half == 1u) ? sum : ((has_in == 1u) ? in : out);
        places[at] = (MarkerPlace){.x = outline->points[point].x,
                                   .y = outline->points[point].y,
                                   .angle = arith_atan2_f32(way[1], way[0]),
                                   .which = (at == 0u) ? 0u : (((at + 1u) == count) ? 2u : 1u)};
    }
    places[count] = places[0];
    places[count].which = 2u;
    return (count == 1u) ? 2u : count;
}

// The marker `resource` painted at `place` with its frame, through `to_pixels` and the stroke width. The answer is
// REDDO2D_READ, REDDO2D_RANGE past REDDO2D_SVG_USES, REDDO2D_NO_CELL, or the refusal of a paint inside
static unsigned int marker_painted(const SvgPaint *paint, const Reddo2dSvgResource *resource, const MarkerFrame *frame,
                                   const MarkerPlace *place, VectorTransform to_pixels, float stroke_width)
{
    if (paint->nesting >= REDDO2D_SVG_USES)
    {
        return REDDO2D_RANGE;
    }
    const float angle = (frame->turned == 1u)
                            ? (place->angle + (((frame->reverse == 1u) && (place->which == 0u)) ? MARKER_PI : 0.0f))
                            : frame->angle;
    const float scale = (frame->stroke_units == 1u) ? stroke_width : 1.0f;
    const float cosine = arith_cos_f32(angle) * scale;
    const float sine = arith_sin_f32(angle) * scale;
    VectorTransform clip = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = to_pixels,
               .then = (VectorTransform){.scale_x = cosine,
                                         .skew_y = sine,
                                         .skew_x = -sine,
                                         .scale_y = cosine,
                                         .move_x = place->x,
                                         .move_y = place->y},
               .transform_out = &clip);
    EMBED_CALL(
        reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = clip,
        .then = (VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f, .move_x = -frame->ref_x, .move_y = -frame->ref_y},
        .transform_out = &clip);
    SvgPaint inner;
    svg_paint_nested(paint, &inner);
    // the marker goes over the pixels of the outer paint, at its places
    inner.reach = paint->reach;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = clip, .then = frame->map,
               .transform_out = &inner.transform);
    inner.first_shape = resource->first_shape;
    inner.end_shape = resource->first_shape + resource->shapes;
    inner.first_layer = resource->first_layer;
    inner.stack[0] = svg_layer_cell(&inner);
    if (inner.stack[0] == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int answer = svg_paint_run(&inner);
    if ((answer == REDDO2D_READ) && (frame->clips == 1u))
    {
        const float box[4] = {0.0f, 0.0f, frame->width, frame->height};
        svg_box_clipped(&inner, inner.stack[0], box, clip);
    }
    if (answer == REDDO2D_READ)
    {
        svg_layer_over(paint, inner.stack[0], paint->stack[paint->depth], 255u);
    }
    g_platform_guard->buf_release(inner.stack[0], paint->owner);
    return answer;
}

unsigned int svg_markers_painted(SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels)
{
    const Reddo2dSvgDocument *const document = paint->document;
    const Reddo2dSvgStyle *const style = &shape->style;
    const unsigned int kind = shape->kind;
    const Reddo2dXmlPiece urls[3] = {style->marker_start, style->marker_mid, style->marker_end};
    unsigned int resources[3] = {REDDO2D_NONE, REDDO2D_NONE, REDDO2D_NONE};
    MarkerFrame frames[3];
    unsigned int any = 0u;
    unsigned int answer = REDDO2D_READ;
    const unsigned int marked = (kind == REDDO2D_SVG_PATH) || (kind == REDDO2D_SVG_LINE) ||
                                (kind == REDDO2D_SVG_POLYLINE) || (kind == REDDO2D_SVG_POLYGON);
    for (unsigned int which = 0u; (marked == 1u) && (which < 3u) && (answer == REDDO2D_READ); which += 1u)
    {
        resources[which] =
            (urls[which].length != 0u) ? svg_resource_found(document, urls[which], REDDO2D_SVG_MARKER) : REDDO2D_NONE;
        answer = (resources[which] != REDDO2D_NONE)
                     ? marker_frame_read(&document->resources[resources[which]], document->xml, &frames[which])
                     : answer;
        any = ((resources[which] != REDDO2D_NONE) && (frames[which].drawn == 1u)) ? 1u : any;
    }
    if ((any == 0u) || (answer != REDDO2D_READ))
    {
        return answer;
    }
    const float determinant = (to_pixels.scale_x * to_pixels.scale_y) - (to_pixels.skew_x * to_pixels.skew_y);
    VectorOutline outline = svg_work_outline(paint->work, 0u);
    unsigned int count = 0u;
    const SvgOutlineCtx made = {.document = document,
                                .shape = shape,
                                .outline = &outline,
                                .pixels = arith_root_f32((determinant < 0.0f) ? -determinant : determinant),
                                .vertices = paint->work->vertices,
                                .vertices_out = &count};
    answer = svg_outline_made(&made);
    // the places outlast the work, which each marker paints through
    MarkerPlace *const places =
        ((answer == REDDO2D_READ) && (count != 0u))
            ? g_platform_guard->temporary_buf_alloc((embed_word)(count + 1u) * EMBED_SIZEOF(MarkerPlace), paint->owner)
            : EMBED_NULL;
    if ((answer != REDDO2D_READ) || (count == 0u))
    {
        return answer;
    }
    if (places == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int placed = marker_places_put(&outline, paint->work->vertices, count, places);
    for (unsigned int at = 0u; (at < placed) && (answer == REDDO2D_READ); at += 1u)
    {
        const unsigned int which = places[at].which;
        answer = ((resources[which] != REDDO2D_NONE) && (frames[which].drawn == 1u))
                     ? marker_painted(paint, &document->resources[resources[which]], &frames[which], &places[at],
                                      to_pixels, style->stroke_width)
                     : answer;
    }
    g_platform_guard->buf_release(places, paint->owner);
    return answer;
}
