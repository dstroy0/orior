// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_pattern.c: the patterns of SVG. A pattern takes each attribute from itself, or else from the pattern that its
// href names, along a chain of REDDO2D_SVG_USES at most. Its children come from the first pattern of the chain that has
// any. Its tile is the box x, y, width and height, in the box of the shape or in the units of the shape. The tiles
// repeat across the plane, and patternTransform moves them all.
//
// The children of the tile draw in its units. A viewBox maps into the tile, or else the box of the shape gives the
// units for objectBoundingBox. The tile paints once into a cell at the pixels of the paint, through a paint inside the
// paint of the shape (svg_paint.c). Each pixel that the shape covers then takes the pixel of the tile under its middle
#include "../../platform/platform_pool.h"
#include "svg_paint_internal.h"

// A chain of patterns: each element, the first the one that the url names, and how many
typedef struct
{
    unsigned int nodes[REDDO2D_SVG_USES];
    unsigned int count;
} PatternChain;

// the attribute `name` of the first pattern of the chain that has it
static SvgAttribute pattern_attribute(const Reddo2dXml *xml, const PatternChain *chain, const char *name)
{
    for (unsigned int at = 0u; at < chain->count; at += 1u)
    {
        const SvgAttribute attribute = svg_attribute(xml, chain->nodes[at], name);
        if (attribute.found == 1u)
        {
            return attribute;
        }
    }
    return (SvgAttribute){.value = {.at = 0u, .length = 0u}, .found = 0u};
}

// The chain from the pattern that the url names, along each href to a pattern. The answer is REDDO2D_READ,
// REDDO2D_NAME_UNKNOWN where the url names no pattern, or REDDO2D_RANGE for a chain past its bound
static unsigned int pattern_chain_found(const SvgPatternCtx *args, PatternChain *chain)
{
    const Reddo2dSvgDocument *const document = args->paint->document;
    const Reddo2dXml *const xml = document->xml;
    unsigned int node = svg_id_found(document->ids, document->ids_count, xml->text + args->url.at, args->url.length);
    chain->count = 0u;
    while ((node != REDDO2D_NONE) && svg_is(xml->text, xml->nodes[node].name, "pattern"))
    {
        if (chain->count == REDDO2D_SVG_USES)
        {
            return REDDO2D_RANGE;
        }
        chain->nodes[chain->count] = node;
        chain->count += 1u;
        node = svg_href_next(document, node);
    }
    return (chain->count == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
}

// the resource of the first pattern of the chain with an element inside it, REDDO2D_NONE for none
static unsigned int pattern_content(const Reddo2dSvgDocument *document, const PatternChain *chain)
{
    const Reddo2dXml *const xml = document->xml;
    for (unsigned int link = 0u; link < chain->count; link += 1u)
    {
        const unsigned int pattern = chain->nodes[link];
        for (unsigned int child = pattern + 1u; child < xml->nodes[pattern].end; child = xml->nodes[child].end)
        {
            if (xml->nodes[child].kind == REDDO2D_XML_ELEMENT)
            {
                return svg_resource_of(document, pattern, REDDO2D_SVG_PATTERN);
            }
        }
    }
    return REDDO2D_NONE;
}

// The tile, x, y, width and height into `tile`, in the units of the shape. A tile in the box of the shape reads each
// number as a share of the box. The answer is the answer of the read
static unsigned int pattern_tile_read(const SvgPatternCtx *args, const PatternChain *chain, unsigned int in_box,
                                      float *tile)
{
    static const char *const s_names[4] = {"x", "y", "width", "height"};
    const Reddo2dSvgShape *const shape = args->shape;
    const Reddo2dXml *const xml = args->paint->document->xml;
    const float references[4] = {shape->viewport_width, shape->viewport_height, shape->viewport_width,
                                 shape->viewport_height};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (at < 4u) && (answer == REDDO2D_READ); at += 1u)
    {
        const Reddo2dXmlPiece value = svg_trimmed(xml->text, pattern_attribute(xml, chain, s_names[at]).value);
        tile[at] = 0.0f;
        answer = (value.length != 0u) ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = xml->text,
                                                   .piece = value, .reference = (in_box == 1u) ? 1.0f : references[at],
                                                   .font_size = shape->style.font_size, .length_out = &tile[at])
                                      : answer;
    }
    const float *const box = args->box;
    if (in_box == 1u)
    {
        tile[0] = box[0] + (tile[0] * box[2]);
        tile[1] = box[1] + (tile[1] * box[3]);
        tile[2] *= box[2];
        tile[3] *= box[3];
    }
    return answer;
}

// The map of the units of the children into the tile, `width` by `height`, into `content`. `drawn` takes 0 for a
// viewBox of no size. The answer is REDDO2D_READ, or the refusal of a value
static unsigned int pattern_content_mapped(const SvgPatternCtx *args, const PatternChain *chain, float width,
                                           float height, VectorTransform *content, unsigned int *drawn)
{
    const Reddo2dXml *const xml = args->paint->document->xml;
    const SvgAttribute view_box = pattern_attribute(xml, chain, "viewBox");
    unsigned int content_in_box = 0u;
    unsigned int answer =
        svg_units_read(xml->text, pattern_attribute(xml, chain, "patternContentUnits").value, 0u, &content_in_box);
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    unsigned int count = 0u;
    answer = ((answer == REDDO2D_READ) && (view_box.found == 1u))
                 ? EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = xml->text, .piece = view_box.value,
                              .numbers_out = box, .numbers_room = 4u, .count_out = &count)
                 : answer;
    answer = ((answer == REDDO2D_TABLE_FULL) || ((view_box.found == 1u) && (answer == REDDO2D_READ) && (count != 4u)))
                 ? REDDO2D_WORD_COUNT
                 : answer;
    *drawn = ((count != 4u) || ((box[2] > 0.0f) && (box[3] > 0.0f))) ? 1u : 0u;
    *content = ((content_in_box == 1u) && (count != 4u))
                   ? (VectorTransform){.scale_x = args->box[2], .scale_y = args->box[3]}
                   : SVG_IDENTITY;
    return ((answer == REDDO2D_READ) && (count == 4u) && (*drawn == 1u))
               ? svg_view_box_mapped(xml->text, pattern_attribute(xml, chain, "preserveAspectRatio").value, width,
                                     height, box, content)
               : answer;
}

// The tile of `resource` painted into a cell of `width` by `height` pixels through `transform`, into the pattern. The
// answer is REDDO2D_READ, REDDO2D_RANGE past REDDO2D_SVG_USES, REDDO2D_NO_CELL, or the refusal of a paint inside
static unsigned int pattern_tile_painted(const SvgPatternCtx *args, const Reddo2dSvgResource *resource,
                                         unsigned int width, unsigned int height, VectorTransform transform)
{
    const SvgPaint *const paint = args->paint;
    if (paint->nesting >= REDDO2D_SVG_USES)
    {
        return REDDO2D_RANGE;
    }
    SvgPaint inner;
    svg_paint_nested(paint, &inner);
    // the sides of the tile are inside the sides of the paint, which an int holds
    inner.width = width;
    inner.height = height;
    inner.left = 0;
    inner.top = 0;
    inner.right = (int)width;
    inner.bottom = (int)height;
    inner.transform = transform;
    inner.first_shape = resource->first_shape;
    inner.end_shape = resource->first_shape + resource->shapes;
    inner.first_layer = resource->first_layer;
    inner.stack[0] = svg_layer_cell(&inner);
    if (inner.stack[0] == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int answer = svg_paint_run(&inner);
    if (answer != REDDO2D_READ)
    {
        g_platform_guard->buf_release(inner.stack[0], paint->owner);
        return answer;
    }
    args->pattern->tile = inner.stack[0];
    args->pattern->width = width;
    args->pattern->height = height;
    return REDDO2D_READ;
}

unsigned int svg_pattern_made(const SvgPatternCtx *args)
{
    SvgPattern *const pattern = args->pattern;
    const Reddo2dSvgDocument *const document = args->paint->document;
    const Reddo2dXml *const xml = document->xml;
    pattern->tile = EMBED_NULL;
    pattern->smooth = 0u;
    PatternChain chain;
    unsigned int in_box = 1u;
    unsigned int answer = pattern_chain_found(args, &chain);
    answer = (answer == REDDO2D_READ)
                 ? svg_units_read(xml->text, pattern_attribute(xml, &chain, "patternUnits").value, 1u, &in_box)
                 : answer;
    float tile[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    answer = (answer == REDDO2D_READ) ? pattern_tile_read(args, &chain, in_box, tile) : answer;
    VectorTransform own = SVG_IDENTITY;
    const SvgAttribute transform = pattern_attribute(xml, &chain, "patternTransform");
    answer = ((answer == REDDO2D_READ) && (transform.found == 1u))
                 ? EMBED_CALL(reddo2d_svg_transform, Reddo2dSvgValueCfg, .text = xml->text, .piece = transform.value,
                              .transform_out = &own)
                 : answer;
    VectorTransform content = SVG_IDENTITY;
    unsigned int drawn = 0u;
    answer =
        (answer == REDDO2D_READ) ? pattern_content_mapped(args, &chain, tile[2], tile[3], &content, &drawn) : answer;
    const unsigned int resource = pattern_content(document, &chain);
    if ((answer != REDDO2D_READ) || (drawn == 0u) || (tile[2] <= 0.0f) || (tile[3] <= 0.0f) ||
        (resource == REDDO2D_NONE))
    {
        return answer;
    }
    // the tile goes from its place through patternTransform, then to the pixels of the paint
    VectorTransform placed = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = own,
               .then = (VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f, .move_x = tile[0], .move_y = tile[1]},
               .transform_out = &placed);
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = args->to_pixels, .then = placed,
               .transform_out = &placed);
    const float determinant = (placed.scale_x * placed.scale_y) - (placed.skew_x * placed.skew_y);
    const float scale = (float)arith_root((double)((determinant < 0.0f) ? -determinant : determinant));
    // the tile takes a pixel at least, and the pixels of the paint at most on each side
    const float wide = arith_min_f32(arith_max_f32(arith_ceil_f32(tile[2] * scale), 1.0f), (float)args->paint->width);
    const float high = arith_min_f32(arith_max_f32(arith_ceil_f32(tile[3] * scale), 1.0f), (float)args->paint->height);
    const VectorTransform tile_pixels = {.scale_x = wide / tile[2], .scale_y = high / tile[3]};
    VectorTransform into = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = tile_pixels, .then = content,
               .transform_out = &into);
    // the sides of the tile are whole, from 1 to the sides of the paint
    answer = pattern_tile_painted(args, &document->resources[resource], (unsigned int)wide, (unsigned int)high, into);
    VectorTransform outward = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = placed,
               .then = (VectorTransform){.scale_x = tile[2] / wide, .scale_y = tile[3] / high},
               .transform_out = &outward);
    if ((answer == REDDO2D_READ) && (svg_inverted(&outward, &pattern->inverse) == 0u))
    {
        g_platform_guard->buf_release(pattern->tile, args->paint->owner);
        pattern->tile = EMBED_NULL;
    }
    return answer;
}
