// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_shape.c: the shapes and the layers of an SVG document. A step of the walk at an element that draws reads the
// numbers of its shape, in the units of the element. Then it puts the shape in the table of shapes. A size of 0 draws
// nothing, and a size below 0 is a refusal. A step also opens the layer of its element where the element needs one
// (svg_element.c)
#include "../../base/arith/arith.h"
#include "svg_internal.h"

unsigned int svg_layer_opened(const SvgStep *step, const SvgLayerAsk *ask)
{
    SvgWalk *const walk = step->walk;
    SvgOpen *const open = step->open;
    Reddo2dSvgStyle *const style = &open->style;
    open->layer = step->top->layer;
    open->own_layer = 0u;
    // a clip takes the outlines of its children alone, with no opacity, mask or filter
    const unsigned int clip = (walk->resource_kind == REDDO2D_SVG_CLIP) ? 1u : 0u;
    const unsigned int effects = ((style->clip_path.length != 0u) ||
                                  ((clip == 0u) && ((style->mask.length != 0u) || (style->filter.length != 0u))))
                                     ? 1u
                                     : 0u;
    // a shape draws apart where two of its parts can lie over each other: its fill, its stroke and its markers
    const unsigned int markers =
        (style->marker_start.length != 0u) || (style->marker_mid.length != 0u) || (style->marker_end.length != 0u);
    const unsigned int both =
        (((style->fill.kind != REDDO2D_SVG_PAINT_NONE) && (style->stroke.kind != REDDO2D_SVG_PAINT_NONE)) ||
         (markers == 1u))
            ? 1u
            : 0u;
    const unsigned int faded =
        ((clip == 0u) && (style->opacity < 1.0f) && ((ask->shape == 0u) || (both == 1u))) ? 1u : 0u;
    if ((ask->clips == 0u) && (effects == 0u) && (faded == 0u))
    {
        return REDDO2D_READ;
    }
    const unsigned int room = (walk->store == 1u) ? walk->document->layers_room : REDDO2D_SHAPES;
    walk->refused_at = step->element->at;
    if (walk->layers_count >= room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if (walk->store == 1u)
    {
        walk->document->layers[walk->layers_count] = (Reddo2dSvgLayer){
            .node = walk->node,
            .first_shape = walk->shapes_count,
            .parent = step->top->layer,
            .opacity = (clip == 1u) ? 1.0f : style->opacity,
            .clip_path = style->clip_path,
            .mask = (clip == 1u) ? (Reddo2dXmlPiece){.at = 0u, .length = 0u} : style->mask,
            .filter = (clip == 1u) ? (Reddo2dXmlPiece){.at = 0u, .length = 0u} : style->filter,
            .clips = ask->clips,
            .box = {ask->box[0], ask->box[1], ask->box[2], ask->box[3]},
            .box_transform = ask->box_transform,
            .transform = open->transform,
            .viewport_width = step->top->viewport_width,
            .viewport_height = step->top->viewport_height,
        };
    }
    open->layer = walk->layers_count;
    open->own_layer = 1u;
    walk->layers_count += 1u;
    // the layer of a shape holds its opacity, and the paint draws the shape whole into the layer
    style->opacity = (ask->shape == 1u) ? 1.0f : style->opacity;
    return REDDO2D_READ;
}

// The numbers of a rect: x, y, width and height, then the radii of its corners. A radius that the rect does not give
// takes the other, and each takes half its side at most. `drawn` takes 0 for a side of 0
static unsigned int element_rect(const SvgStep *step, float *numbers, unsigned int *drawn)
{
    const float across = step->top->viewport_width;
    const float down = step->top->viewport_height;
    unsigned int rx_found = 0u;
    unsigned int ry_found = 0u;
    unsigned int answer = svg_step_length(step, "x", across, &numbers[0], EMBED_NULL);
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y", down, &numbers[1], EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "width", across, &numbers[2], EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "height", down, &numbers[3], EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "rx", across, &numbers[4], &rx_found) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "ry", down, &numbers[5], &ry_found) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    numbers[4] = ((rx_found == 0u) && (ry_found == 1u)) ? numbers[5] : numbers[4];
    numbers[5] = ((ry_found == 0u) && (rx_found == 1u)) ? numbers[4] : numbers[5];
    numbers[4] = (numbers[4] > (numbers[2] / 2.0f)) ? (numbers[2] / 2.0f) : numbers[4];
    numbers[5] = (numbers[5] > (numbers[3] / 2.0f)) ? (numbers[3] / 2.0f) : numbers[5];
    *drawn = ((numbers[2] > 0.0f) && (numbers[3] > 0.0f)) ? 1u : 0u;
    step->walk->refused_at = step->element->at;
    return ((numbers[2] < 0.0f) || (numbers[3] < 0.0f) || (numbers[4] < 0.0f) || (numbers[5] < 0.0f)) ? REDDO2D_RANGE
                                                                                                      : REDDO2D_READ;
}

// The numbers of a circle, cx, cy and r, or of an ellipse, cx, cy, rx and ry. A radius of an ellipse that it does not
// give takes the other. The r of a circle is of the diagonal of the viewport. `drawn` takes 0 for a radius of 0
static unsigned int element_round(const SvgStep *step, unsigned int kind, float *numbers, unsigned int *drawn)
{
    const float across = step->top->viewport_width;
    const float down = step->top->viewport_height;
    const float diagonal = (float)arith_root((double)((across * across) + (down * down)) / 2.0);
    const unsigned int circle = kind == REDDO2D_SVG_CIRCLE;
    unsigned int rx_found = 0u;
    unsigned int ry_found = 0u;
    unsigned int answer = svg_step_length(step, "cx", across, &numbers[0], EMBED_NULL);
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "cy", down, &numbers[1], EMBED_NULL) : answer;
    answer =
        ((answer == REDDO2D_READ) && circle) ? svg_step_length(step, "r", diagonal, &numbers[2], EMBED_NULL) : answer;
    answer =
        ((answer == REDDO2D_READ) && !circle) ? svg_step_length(step, "rx", across, &numbers[2], &rx_found) : answer;
    answer = ((answer == REDDO2D_READ) && !circle) ? svg_step_length(step, "ry", down, &numbers[3], &ry_found) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    numbers[2] = ((rx_found == 0u) && (ry_found == 1u)) ? numbers[3] : numbers[2];
    numbers[3] = ((ry_found == 0u) && (rx_found == 1u)) ? numbers[2] : numbers[3];
    *drawn = ((numbers[2] > 0.0f) && ((circle == 1u) || (numbers[3] > 0.0f))) ? 1u : 0u;
    step->walk->refused_at = step->element->at;
    return ((numbers[2] < 0.0f) || (numbers[3] < 0.0f)) ? REDDO2D_RANGE : REDDO2D_READ;
}

unsigned int svg_shape_put(const SvgStep *step, unsigned int kind)
{
    SvgWalk *const walk = step->walk;
    const float across = step->top->viewport_width;
    const float down = step->top->viewport_height;
    float numbers[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    unsigned int drawn = 1u;
    unsigned int answer = REDDO2D_READ;
    const char *const data_name = (kind == REDDO2D_SVG_PATH)                                          ? "d"
                                  : ((kind == REDDO2D_SVG_POLYLINE) || (kind == REDDO2D_SVG_POLYGON)) ? "points"
                                                                                                      : "href";
    const SvgAttribute plain = svg_attribute(walk->xml, walk->node, data_name);
    const SvgAttribute data = ((kind == REDDO2D_SVG_IMAGE) && (plain.found == 0u))
                                  ? svg_attribute(walk->xml, walk->node, "xlink:href")
                                  : plain;
    switch (kind)
    {
    case REDDO2D_SVG_RECT:
        answer = element_rect(step, numbers, &drawn);
        break;
    case REDDO2D_SVG_CIRCLE:
    case REDDO2D_SVG_ELLIPSE:
        answer = element_round(step, kind, numbers, &drawn);
        break;
    case REDDO2D_SVG_LINE:
        answer = svg_step_length(step, "x1", across, &numbers[0], EMBED_NULL);
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y1", down, &numbers[1], EMBED_NULL) : answer;
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "x2", across, &numbers[2], EMBED_NULL) : answer;
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y2", down, &numbers[3], EMBED_NULL) : answer;
        break;
    case REDDO2D_SVG_IMAGE: {
        // whether the file gives the width and the height, as auto takes the size of the image
        unsigned int given[2] = {0u, 0u};
        answer = svg_step_length(step, "x", across, &numbers[0], EMBED_NULL);
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y", down, &numbers[1], EMBED_NULL) : answer;
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "width", across, &numbers[2], &given[0]) : answer;
        answer = (answer == REDDO2D_READ) ? svg_step_length(step, "height", down, &numbers[3], &given[1]) : answer;
        numbers[4] = (float)given[0];
        numbers[5] = (float)given[1];
        walk->refused_at = (answer == REDDO2D_READ) ? step->element->at : walk->refused_at;
        answer = ((answer == REDDO2D_READ) && ((numbers[2] < 0.0f) || (numbers[3] < 0.0f))) ? REDDO2D_RANGE : answer;
        drawn = (svg_trimmed(walk->xml->text, data.value).length != 0u) ? 1u : 0u;
        break;
    }
    default:
        drawn = (svg_trimmed(walk->xml->text, data.value).length != 0u) ? 1u : 0u;
        break;
    }
    const unsigned int room = (walk->store == 1u) ? walk->document->shapes_room : REDDO2D_SHAPES;
    if ((answer != REDDO2D_READ) || (drawn == 0u))
    {
        return answer;
    }
    walk->refused_at = step->element->at;
    if (walk->shapes_count >= room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if (walk->store == 1u)
    {
        Reddo2dSvgShape *const shape = &walk->document->shapes[walk->shapes_count];
        shape->kind = kind;
        shape->node = walk->node;
        shape->group = step->open->group;
        shape->transform = step->open->transform;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shape->numbers, .src = numbers, .bytes = EMBED_SIZEOF(numbers));
        shape->data = svg_trimmed(walk->xml->text, data.value);
        shape->viewport_width = across;
        shape->viewport_height = down;
        shape->style = step->open->style;
    }
    walk->shapes_count += 1u;
    return REDDO2D_READ;
}

unsigned int svg_text_opened(const SvgStep *step)
{
    SvgOpen *const open = step->open;
    const float across = step->top->viewport_width;
    const float down = step->top->viewport_height;
    // a `text` places its first run at 0, 0 where it gives no x or y
    const unsigned int text = svg_is(step->walk->xml->text, step->element->name, "text") ? 1u : 0u;
    unsigned int given[2] = {0u, 0u};
    unsigned int answer = svg_step_length(step, "x", across, &open->text_place[0], &given[0]);
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y", down, &open->text_place[1], &given[1]) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "dx", across, &open->text_place[2], EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "dy", down, &open->text_place[3], EMBED_NULL) : answer;
    open->text_given[0] = (text == 1u) ? 2u : given[0];
    open->text_given[1] = (text == 1u) ? 2u : given[1];
    return answer;
}

unsigned int svg_text_run_put(SvgWalk *walk)
{
    const Reddo2dXmlNode *const node = &walk->xml->nodes[walk->node];
    if (node->text.length == 0u)
    {
        return REDDO2D_READ;
    }
    // x, y, dx, dy, then what gives x and what gives y, as SvgOpen gives them in `text_given`
    float numbers[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    for (unsigned int at = walk->open_count; (at > 0u) && (walk->open[at - 1u].text_inside == 1u); at -= 1u)
    {
        SvgOpen *const open = &walk->open[at - 1u];
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            // the element nearest the run that gives a place sets it, and a count of 2 is exact in a float
            const unsigned int taken = (numbers[4u + axis] == 0.0f) && (open->text_given[axis] != 0u);
            numbers[axis] = (taken == 1u) ? open->text_place[axis] : numbers[axis];
            numbers[4u + axis] = (taken == 1u) ? (float)open->text_given[axis] : numbers[4u + axis];
            numbers[2u + axis] += open->text_place[2u + axis];
            open->text_given[axis] = 0u;
            open->text_place[2u + axis] = 0.0f;
        }
    }
    const unsigned int room = (walk->store == 1u) ? walk->document->shapes_room : REDDO2D_SHAPES;
    walk->refused_at = node->at;
    if (walk->shapes_count >= room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if (walk->store == 1u)
    {
        const SvgOpen *const top = &walk->open[walk->open_count - 1u]; // NOSONAR
        Reddo2dSvgShape *const shape = &walk->document->shapes[walk->shapes_count];
        shape->kind = REDDO2D_SVG_TEXT;
        shape->node = walk->node;
        shape->group = top->group;
        shape->transform = top->transform;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shape->numbers, .src = numbers, .bytes = EMBED_SIZEOF(numbers));
        shape->data = node->text;
        shape->viewport_width = top->viewport_width;
        shape->viewport_height = top->viewport_height;
        shape->style = top->style;
        // the layer of the `text` or the `tspan` holds its opacity
        shape->style.opacity = 1.0f;
    }
    walk->shapes_count += 1u;
    return REDDO2D_READ;
}
