// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_outline.c: the outline of a shape of an SVG document, in the units of the shape. A path goes through the read of
// the path language (vector_path.c). A rect, a circle and an ellipse are arcs of an ellipse, cut into lines a step of
// VECTOR_STEP pixels apart at most. A line, a polyline and a polygon put their points as they are. An image is the rect
// of its place, and a run of text is the outlines of its glyphs (svg_text.c). A closed contour ends at its first point
// again, as the read of a path closes one
#include "../../base/arith/arith.h"
#include "svg_internal.h"

// a half turn and a whole turn in radians
#define OUTLINE_PI 3.14159265358979f
#define OUTLINE_TURN (2.0f * OUTLINE_PI)

// the point x, y put at the end of the outline: 1, or 0 where the outline has no room
unsigned int svg_outline_point_put(VectorOutline *outline, float x, float y)
{
    if (outline->points_count >= outline->points_room)
    {
        return 0u;
    }
    outline->points[outline->points_count] = (VectorPoint){.x = x, .y = y};
    outline->points_count += 1u;
    return 1u;
}

// The contour that runs from the point `first` to the end of the outline, ended, and closed where `closed` is 1. A
// closed contour takes its first point again at its end. The answer is 1, or 0 where the outline has no room
unsigned int svg_outline_contour_ended(VectorOutline *outline, unsigned int first, unsigned int closed)
{
    if ((outline->points_count == first) || (outline->contours_count >= outline->contours_room))
    {
        return (outline->points_count == first) ? 1u : 0u;
    }
    const VectorPoint start = outline->points[first];
    if ((closed == 1u) && (svg_outline_point_put(outline, start.x, start.y) == 0u))
    {
        return 0u;
    }
    outline->ends[outline->contours_count] = outline->points_count;
    outline->closed[outline->contours_count] = (unsigned char)closed;
    outline->contours_count += 1u;
    return 1u;
}

// An arc of the ellipse about cx, cy with the radii rx and ry, from the angle `from` through `sweep`, put at the end of
// the outline. Its points lie a step of VECTOR_STEP pixels apart at most, at `pixels` pixels a unit. The answer is 1,
// or 0 where the outline has no room
static unsigned int outline_arc_put(VectorOutline *outline, const float *ellipse, float from, float sweep, float pixels)
{
    const float radius = (ellipse[2] > ellipse[3]) ? ellipse[2] : ellipse[3];
    const float steps_wanted = arith_ceil_f32((sweep < 0.0f ? -sweep : sweep) * radius * pixels / VECTOR_STEP);
    // the steps of an arc are 1 at least, and the room of the outline bounds them far below an unsigned int
    const unsigned int steps = (steps_wanted < 1.0f) ? 1u : (unsigned int)steps_wanted;
    unsigned int whole = 1u;
    for (unsigned int step = 0u; (step <= steps) && (whole == 1u); step += 1u)
    {
        const double angle = (double)(from + (sweep * (float)step / (float)steps));
        whole = svg_outline_point_put(outline, ellipse[0] + (ellipse[2] * (float)arith_cos(angle)),
                                      ellipse[1] + (ellipse[3] * (float)arith_sin(angle)));
    }
    return whole;
}

// a rect with its corners round by rx and ry, or square where either is 0: 1, or 0 where the outline has no room
static unsigned int outline_rect_put(VectorOutline *outline, const float *numbers, float pixels)
{
    const float x = numbers[0];
    const float y = numbers[1];
    const float width = numbers[2];
    const float height = numbers[3];
    const float rx = numbers[4];
    const float ry = numbers[5];
    if ((rx <= 0.0f) || (ry <= 0.0f))
    {
        return svg_outline_point_put(outline, x, y) & svg_outline_point_put(outline, x + width, y) &
               svg_outline_point_put(outline, x + width, y + height) & svg_outline_point_put(outline, x, y + height);
    }
    const float corners[4][4] = {{x + width - rx, y + ry, rx, ry},
                                 {x + width - rx, y + height - ry, rx, ry},
                                 {x + rx, y + height - ry, rx, ry},
                                 {x + rx, y + ry, rx, ry}};
    unsigned int whole = 1u;
    for (unsigned int corner = 0u; (corner < 4u) && (whole == 1u); corner += 1u)
    {
        // each corner turns a quarter, from the top right round to the top left
        whole = outline_arc_put(outline, corners[corner], ((float)corner - 1.0f) * OUTLINE_TURN / 4.0f,
                                OUTLINE_TURN / 4.0f, pixels);
    }
    return whole;
}

// The points of a polyline or a polygon, from its `points`, put at the end of the outline. A last number with no pair
// goes by. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL where the outline has no room, or the answer of the read
static unsigned int outline_points_put(const SvgOutlineCtx *args)
{
    VectorOutline *const outline = args->outline;
    unsigned int count = 0u;
    // a point is two floats in a row, and the room keeps one point for the close
    const unsigned int answer = EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = args->document->xml->text,
                                           .piece = args->shape->data, .numbers_out = (float *)(void *)outline->points,
                                           .numbers_room = (outline->points_room - 1u) * 2u, .count_out = &count);
    outline->points_count = (answer == REDDO2D_READ) ? (count / 2u) : 0u;
    return answer;
}

unsigned int svg_outline_made(const SvgOutlineCtx *args)
{
    VectorOutline *const outline = args->outline;
    const Reddo2dSvgShape *const shape = args->shape;
    const float *const numbers = shape->numbers;
    outline->points_count = 0u;
    outline->contours_count = 0u;
    unsigned int whole = 1u;
    unsigned int closed = 1u;
    switch (shape->kind)
    {
    case REDDO2D_SVG_PATH: {
        const unsigned int answer = EMBED_CALL(
            vector_path.read, VectorCfg, .text = args->document->xml->text + shape->data.at,
            .length = shape->data.length, .pixels = args->pixels, .outline = outline, .vertices = args->vertices,
            .vertices_room = outline->points_room, .vertices_out = args->vertices_out);
        return (answer == VECTOR_FULL) ? REDDO2D_TABLE_FULL : REDDO2D_READ;
    }
    case REDDO2D_SVG_TEXT:
        return svg_text_outline(args->text, args->document, shape, outline, args->pixels);
    case REDDO2D_SVG_IMAGE: {
        // an image is the box of its viewport, with no round corners
        const float box[6] = {numbers[0], numbers[1], numbers[2], numbers[3], 0.0f, 0.0f};
        whole = outline_rect_put(outline, box, args->pixels);
        break;
    }
    case REDDO2D_SVG_RECT:
        whole = outline_rect_put(outline, numbers, args->pixels);
        break;
    case REDDO2D_SVG_CIRCLE:
    case REDDO2D_SVG_ELLIPSE: {
        const float ellipse[4] = {numbers[0], numbers[1], numbers[2],
                                  (shape->kind == REDDO2D_SVG_CIRCLE) ? numbers[2] : numbers[3]};
        whole = outline_arc_put(outline, ellipse, 0.0f, OUTLINE_TURN, args->pixels);
        // the arc ends at its first point, and the close puts no point twice
        outline->points_count -= (whole == 1u) ? 1u : 0u;
        break;
    }
    case REDDO2D_SVG_LINE:
        whole = svg_outline_point_put(outline, numbers[0], numbers[1]) &
                svg_outline_point_put(outline, numbers[2], numbers[3]);
        closed = 0u;
        break;
    default: {
        const unsigned int answer = outline_points_put(args);
        if (answer != REDDO2D_READ)
        {
            return (answer == REDDO2D_TABLE_FULL) ? REDDO2D_TABLE_FULL : answer;
        }
        closed = (shape->kind == REDDO2D_SVG_POLYGON) ? 1u : 0u;
        break;
    }
    }
    whole = (whole == 1u) ? svg_outline_contour_ended(outline, 0u, closed) : 0u;
    // each point of a shape that is not a path is a vertex, and the points have the room of the vertices
    for (unsigned int at = 0u; (args->vertices != NULL) && (at < outline->points_count); at += 1u)
    {
        args->vertices[at] = at;
    }
    if (args->vertices_out != NULL)
    {
        *args->vertices_out = outline->points_count;
    }
    return (whole == 1u) ? REDDO2D_READ : REDDO2D_TABLE_FULL;
}

void svg_outline_box(const VectorOutline *outline, float *box)
{
    box[0] = 0.0f;
    box[1] = 0.0f;
    box[2] = 0.0f;
    box[3] = 0.0f;
    if (outline->points_count == 0u)
    {
        return;
    }
    float least_x = outline->points[0].x;
    float least_y = outline->points[0].y;
    float most_x = least_x;
    float most_y = least_y;
    for (unsigned int at = 1u; at < outline->points_count; at += 1u)
    {
        least_x = arith_min_f32(least_x, outline->points[at].x);
        least_y = arith_min_f32(least_y, outline->points[at].y);
        most_x = arith_max_f32(most_x, outline->points[at].x);
        most_y = arith_max_f32(most_y, outline->points[at].y);
    }
    box[0] = least_x;
    box[1] = least_y;
    box[2] = most_x - least_x;
    box[3] = most_y - least_y;
}
