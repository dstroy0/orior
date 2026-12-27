// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_region.c: the region of a filter of SVG and the subregions of its primitives. The region is a box of
// the pixels of the paint. It holds the corners of the region of the filter through the transform of its target
#include "../../base/arith/arith.h"
#include "svg_filter_internal.h"

// a filter has a region of -10%, -10%, 120% and 120% where it gives none
#define FILTER_EDGE -0.1f
#define FILTER_SIDE 1.2f

// The length `name` of the element `node` into `length`, of `reference` for a %, or `first` where the element gives
// none. The answer is the answer of the read
static unsigned int filter_length(const SvgFilter *filter, unsigned int node, const char *name, float reference,
                                  float first, float *length)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const Reddo2dXmlPiece value = svg_trimmed(xml->text, svg_attribute(xml, node, name).value);
    *length = first;
    return (value.length != 0u) ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = xml->text, .piece = value,
                                             .reference = reference, .font_size = filter->resource->style.font_size,
                                             .length_out = length)
                                : REDDO2D_READ;
}

// The box of the pixels of the paint that the rect x, y, width and height covers through `to_pixels`, into `box`. It
// is the left, the top, the right and the bottom, inside `inside`
static void filter_pixels_box(const float *rect, VectorTransform to_pixels, const int *inside, int *box)
{
    float least[2] = {0.0f, 0.0f};
    float most[2] = {0.0f, 0.0f};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const float x = rect[0] + (((corner & 1u) != 0u) ? rect[2] : 0.0f);
        const float y = rect[1] + (((corner & 2u) != 0u) ? rect[3] : 0.0f);
        const float across = (to_pixels.scale_x * x) + (to_pixels.skew_x * y) + to_pixels.move_x;
        const float down = (to_pixels.skew_y * x) + (to_pixels.scale_y * y) + to_pixels.move_y;
        least[0] = (corner == 0u) ? across : arith_min_f32(least[0], across);
        least[1] = (corner == 0u) ? down : arith_min_f32(least[1], down);
        most[0] = (corner == 0u) ? across : arith_max_f32(most[0], across);
        most[1] = (corner == 0u) ? down : arith_max_f32(most[1], down);
    }
    // a place of the paint is far inside the range of an int
    box[0] = (int)arith_max_f32(arith_floor_f32(least[0]), (float)inside[0]);
    box[1] = (int)arith_max_f32(arith_floor_f32(least[1]), (float)inside[1]);
    box[2] = (int)arith_min_f32(arith_ceil_f32(most[0]), (float)inside[2]);
    box[3] = (int)arith_min_f32(arith_ceil_f32(most[1]), (float)inside[3]);
    box[2] = (box[2] < box[0]) ? box[0] : box[2];
    box[3] = (box[3] < box[1]) ? box[1] : box[3];
}

unsigned int svg_filter_region_read(SvgFilter *filter, const SvgTarget *target)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int node = filter->resource->node;
    unsigned int in_box = 1u;
    unsigned int answer = svg_units_read(xml->text, svg_attribute(xml, node, "filterUnits").value, 1u, &in_box);
    answer = (answer == REDDO2D_READ) ? svg_units_read(xml->text, svg_attribute(xml, node, "primitiveUnits").value, 0u,
                                                       &filter->units_in_box)
                                      : answer;
    const float across = (in_box == 1u) ? 1.0f : target->viewport_width;
    const float down = (in_box == 1u) ? 1.0f : target->viewport_height;
    float *const region = filter->region_user;
    answer =
        (answer == REDDO2D_READ) ? filter_length(filter, node, "x", across, FILTER_EDGE * across, &region[0]) : answer;
    answer = (answer == REDDO2D_READ) ? filter_length(filter, node, "y", down, FILTER_EDGE * down, &region[1]) : answer;
    answer = (answer == REDDO2D_READ) ? filter_length(filter, node, "width", across, FILTER_SIDE * across, &region[2])
                                      : answer;
    answer =
        (answer == REDDO2D_READ) ? filter_length(filter, node, "height", down, FILTER_SIDE * down, &region[3]) : answer;
    const float *const box = target->box;
    const unsigned int empty = (box[2] <= 0.0f) || (box[3] <= 0.0f);
    filter->width = 0u;
    if ((answer != REDDO2D_READ) || ((empty == 1u) && ((in_box == 1u) || (filter->units_in_box == 1u))))
    {
        return answer;
    }
    if (in_box == 1u)
    {
        region[0] = box[0] + (region[0] * box[2]);
        region[1] = box[1] + (region[1] * box[3]);
        region[2] *= box[2];
        region[3] *= box[3];
    }
    const SvgPaint *const paint = filter->paint;
    const int inside[4] = {paint->left, paint->top, paint->right, paint->bottom};
    filter_pixels_box(region, target->to_pixels, inside, filter->region);
    const unsigned int sized = (region[2] > 0.0f) && (region[3] > 0.0f);
    // the region lies inside the paint, and its sides are not negative
    filter->width = (sized == 1u) ? (unsigned int)(filter->region[2] - filter->region[0]) : 0u;
    filter->height = (unsigned int)(filter->region[3] - filter->region[1]);
    filter->width = (filter->height == 0u) ? 0u : filter->width;
    filter->units = target->to_pixels;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = filter->box, .src = box, .bytes = EMBED_SIZEOF(filter->box));
    if (filter->units_in_box == 1u)
    {
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = target->to_pixels,
                   .then = (VectorTransform){.scale_x = box[2], .scale_y = box[3], .move_x = box[0], .move_y = box[1]},
                   .transform_out = &filter->units);
    }
    return REDDO2D_READ;
}

unsigned int svg_filter_subregion(const SvgFilter *filter, unsigned int node, const unsigned int *inputs,
                                  unsigned int count, int *box)
{
    unsigned int named = (count != 0u) ? 1u : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        named = (inputs[at] >= SVG_FILTER_NAMED) ? named : 0u;
    }
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        box[side] = filter->region[side];
        for (unsigned int at = 0u; (named == 1u) && (at < count); at += 1u)
        {
            const int other = filter->results[inputs[at]].box[side];
            box[side] = (at == 0u) ? other
                                   : ((side < 2u) ? ((other < box[side]) ? other : box[side])
                                                  : ((other > box[side]) ? other : box[side]));
        }
    }
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int given = svg_attribute(xml, node, "x").found | svg_attribute(xml, node, "y").found |
                               svg_attribute(xml, node, "width").found | svg_attribute(xml, node, "height").found;
    if (given == 0u)
    {
        return REDDO2D_READ;
    }
    // a value that the primitive leaves out comes from the region, in the units of the primitives
    const float *const region = filter->region_user;
    const float *const shapes = filter->box;
    const unsigned int in_box = filter->units_in_box;
    const float first[4] = {(in_box == 1u) ? ((region[0] - shapes[0]) / shapes[2]) : region[0],
                            (in_box == 1u) ? ((region[1] - shapes[1]) / shapes[3]) : region[1],
                            (in_box == 1u) ? (region[2] / shapes[2]) : region[2],
                            (in_box == 1u) ? (region[3] / shapes[3]) : region[3]};
    const float across = (in_box == 1u) ? 1.0f : filter->viewport_width;
    const float down = (in_box == 1u) ? 1.0f : filter->viewport_height;
    float rect[4];
    unsigned int answer = filter_length(filter, node, "x", across, first[0], &rect[0]);
    answer = (answer == REDDO2D_READ) ? filter_length(filter, node, "y", down, first[1], &rect[1]) : answer;
    answer = (answer == REDDO2D_READ) ? filter_length(filter, node, "width", across, first[2], &rect[2]) : answer;
    answer = (answer == REDDO2D_READ) ? filter_length(filter, node, "height", down, first[3], &rect[3]) : answer;
    filter_pixels_box(rect, filter->units, filter->region, box);
    return answer;
}
