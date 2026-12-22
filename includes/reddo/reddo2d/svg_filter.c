// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter.c: the filters of SVG. A layer with a filter goes through it before its clip and its mask. The region of
// the filter is its x, y, width and height, in the box of the shapes for objectBoundingBox, the default. The
// primitives go in the order of the file, each into a result of the region.
//
// A primitive takes its inputs from `in` and `in2`: SourceGraphic, SourceAlpha, or the name of a result before it.
// Without a name, or with a name that no result has, it takes the result before it. The first takes SourceGraphic.
// BackgroundImage, BackgroundAlpha, FillPaint and StrokePaint are clear.
//
// The subregion of a primitive is its x, y, width and height in the units of its primitiveUnits. Without them it is
// the union of the subregions of its inputs, or the region where an input is a source. The last result is what the
// layer then holds.
//
// A filter with no primitive, or a region with no size, hides the layer. A url that names no filter applies nothing
#include "../../arith/arith.h"
#include "../../compositor/compositor.h"
#include "../../platform/platform_pool.h"
#include "svg_filter_internal.h"

// a primitive: its name, the count of its inputs, and its work. feMerge takes its inputs from its children
typedef struct
{
    const char *name;
    unsigned int inputs;
    unsigned int (*work)(const SvgPrimitive *primitive);
} FilterRow;

#define FILTER_ROWS 8u
static const FilterRow s_primitives[FILTER_ROWS] = {
    {"feBlend", 2u, svg_filter_blended},
    {"feColorMatrix", 1u, svg_filter_matrixed},
    {"feComposite", 2u, svg_filter_composited},
    {"feDropShadow", 1u, svg_filter_shadowed},
    {"feFlood", 0u, svg_filter_flooded},
    {"feGaussianBlur", 1u, svg_filter_blurred},
    {"feMerge", 0u, NULL},
    {"feOffset", 1u, svg_filter_moved},
};

unsigned int svg_primitive_numbers(const SvgPrimitive *primitive, const char *name, float *numbers, unsigned int room,
                                   unsigned int *count)
{
    const Reddo2dXml *const xml = primitive->filter->paint->document->xml;
    const SvgAttribute attribute = svg_attribute(xml, primitive->node, name);
    *count = 0u;
    const unsigned int answer =
        (attribute.found == 1u)
            ? EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = xml->text, .piece = attribute.value,
                         .numbers_out = numbers, .numbers_room = room, .count_out = count)
            : REDDO2D_READ;
    return (answer == REDDO2D_TABLE_FULL) ? REDDO2D_WORD_COUNT : answer;
}

// a clear cell of the pixels of the region, NULL where the pool has none
static embed_u32 *filter_cell(const SvgFilter *filter)
{
    const size_t bytes = svg_filter_pixels(filter) * sizeof(embed_u32);
    embed_u32 *const pixels = g_platform_guard->temporary_buf_alloc(bytes, filter->paint->owner);
    if (pixels != NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0, .bytes = bytes);
    }
    return pixels;
}

embed_u32 *svg_filter_work(SvgFilter *filter)
{
    if (filter->work == NULL)
    {
        const CompositorBlurCfg size = {.width = filter->width, .height = filter->height};
        filter->work_bytes = compositor_blur_bytes(&size);
        // the work of a blur of the region fits in the memory that the pool gives
        filter->work = g_platform_guard->temporary_buf_alloc((size_t)filter->work_bytes, filter->paint->owner);
    }
    return filter->work;
}

// the row of the primitive whose name is the piece, by a binary search, NULL where none has it
static const FilterRow *filter_row_found(const char *text, Reddo2dXmlPiece name)
{
    unsigned int low = 0u;
    unsigned int high = FILTER_ROWS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = svg_order(s_primitives[middle].name, text, name);
        if (order == 0)
        {
            return &s_primitives[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

// The place of the result that the attribute `name` of the element `node` names. A source of SVG has its own place.
// Without a name, or with a name that no result has, the place is that of the result before, or of SourceGraphic
static unsigned int filter_input_found(const SvgFilter *filter, unsigned int node, const char *name)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const char *const text = xml->text;
    const Reddo2dXmlPiece value = svg_trimmed(text, svg_attribute(xml, node, name).value);
    if (svg_is(text, value, "SourceGraphic"))
    {
        return SVG_FILTER_SOURCE;
    }
    if (svg_is(text, value, "SourceAlpha"))
    {
        return SVG_FILTER_ALPHA;
    }
    if (svg_is(text, value, "BackgroundImage") || svg_is(text, value, "BackgroundAlpha") ||
        svg_is(text, value, "FillPaint") || svg_is(text, value, "StrokePaint"))
    {
        return SVG_FILTER_CLEAR;
    }
    for (unsigned int at = filter->count; (value.length != 0u) && (at > SVG_FILTER_NAMED); at -= 1u)
    {
        const Reddo2dXmlPiece other = filter->results[at - 1u].name;
        if ((other.length == value.length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + other.at,
                                                          .other = text + value.at, .bytes = value.length) == 0))
        {
            return at - 1u;
        }
    }
    return (filter->count > SVG_FILTER_NAMED) ? (filter->count - 1u) : SVG_FILTER_SOURCE;
}

// The pixels of the result at `at` in the colors of `linear`. A result in other colors goes through the spare cell
// `spare`. SourceAlpha and the clear input take a cell at their first use. The answer is NULL where the pool has none
static const embed_u32 *filter_input(SvgFilter *filter, unsigned int at, unsigned int linear, unsigned int spare)
{
    SvgFilterResult *const result = &filter->results[at];
    const size_t count = svg_filter_pixels(filter);
    if (result->pixels == NULL)
    {
        result->pixels = filter_cell(filter);
        const embed_u32 *const source = filter->results[SVG_FILTER_SOURCE].pixels;
        for (size_t place = 0u; (at == SVG_FILTER_ALPHA) && (result->pixels != NULL) && (place < count); place += 1u)
        {
            result->pixels[place] = source[place] & 0xff000000u;
        }
    }
    // black and clear have the same bytes in both colors
    if ((result->pixels == NULL) || (result->linear == linear) || (at == SVG_FILTER_ALPHA) || (at == SVG_FILTER_CLEAR))
    {
        return result->pixels;
    }
    filter->spare[spare] = (filter->spare[spare] == NULL) ? filter_cell(filter) : filter->spare[spare];
    if (filter->spare[spare] != NULL)
    {
        svg_filter_colors_moved(result->pixels, filter->spare[spare], count, linear);
    }
    return filter->spare[spare];
}

// the place `place` of the paint in the pixels of the region that starts at `start`, inside 0 to `side`
EMBED_INLINE size_t filter_place(int place, int start, unsigned int side)
{
    // a place after the first bound is not negative
    const unsigned int inside = (place > start) ? (unsigned int)(place - start) : 0u;
    return (inside < side) ? inside : side;
}

// each pixel of `pixels` outside the box of the pixels of the paint made clear
static void filter_boxed(const SvgFilter *filter, embed_u32 *pixels, const int *box)
{
    const size_t left = filter_place(box[0], filter->region[0], filter->width);
    const size_t right = filter_place(box[2], filter->region[0], filter->width);
    const size_t top = filter_place(box[1], filter->region[1], filter->height);
    const size_t bottom = filter_place(box[3], filter->region[1], filter->height);
    for (size_t y = 0u; y < filter->height; y += 1u)
    {
        embed_u32 *const row = pixels + (y * filter->width);
        const size_t kept = ((y >= top) && (y < bottom) && (left < right)) ? left : filter->width;
        const size_t after = (kept < filter->width) ? right : filter->width;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .val = 0, .bytes = kept * sizeof(embed_u32));
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row + after, .val = 0,
                   .bytes = (filter->width - after) * sizeof(embed_u32));
    }
}

// The inputs of each feMergeNode of the feMerge `node` put over `out` in order. The answer is REDDO2D_READ,
// REDDO2D_NO_CELL, or REDDO2D_TABLE_FULL past REDDO2D_SVG_PRIMITIVES inputs
static unsigned int filter_merged(SvgFilter *filter, unsigned int node, SvgPrimitive *primitive, unsigned int *inputs,
                                  unsigned int *count)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    *count = 0u;
    for (unsigned int child = node + 1u; child < xml->nodes[node].end; child = xml->nodes[child].end)
    {
        if ((xml->nodes[child].kind != REDDO2D_XML_ELEMENT) ||
            !svg_is(xml->text, xml->nodes[child].name, "feMergeNode"))
        {
            continue;
        }
        if (*count == REDDO2D_SVG_PRIMITIVES)
        {
            return REDDO2D_TABLE_FULL;
        }
        inputs[*count] = filter_input_found(filter, child, "in");
        const embed_u32 *const in = filter_input(filter, inputs[*count], primitive->linear, 0u);
        if (in == NULL)
        {
            return REDDO2D_NO_CELL;
        }
        // the count of the pixels of a region is far inside the range of the count of a blend
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = primitive->out, .source = in,
                   .count = (embed_u32)svg_filter_pixels(filter));
        *count += 1u;
    }
    return REDDO2D_READ;
}

// The primitive `node` of the kind of `row` into a new result. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the
// refusal of the primitive
static unsigned int filter_primitive_run(SvgFilter *filter, unsigned int node, const FilterRow *row)
{
    const Reddo2dSvgDocument *const document = filter->paint->document;
    const Reddo2dXml *const xml = document->xml;
    Reddo2dSvgStyle style;
    SvgStyleCtx set = {.xml = xml,
                       .rules = document->rules,
                       .rules_count = document->rules_count,
                       .node = node,
                       .style = &style,
                       .parent = &filter->resource->style,
                       .reference = 1.0f};
    unsigned int answer = svg_element_styled(&set);
    SvgPrimitive primitive = {.filter = filter, .node = node, .style = &style, .linear = style.filters_srgb ^ 1u};
    primitive.out = (answer == REDDO2D_READ) ? filter_cell(filter) : NULL;
    if (primitive.out == NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    SvgFilterResult *const result = &filter->results[filter->count];
    *result = (SvgFilterResult){.pixels = primitive.out,
                                .name = svg_trimmed(xml->text, svg_attribute(xml, node, "result").value),
                                .linear = primitive.linear};
    unsigned int inputs[REDDO2D_SVG_PRIMITIVES] = {SVG_FILTER_SOURCE, SVG_FILTER_SOURCE};
    unsigned int count = row->inputs;
    // the result counts only after its work, as an input names the results before it
    if (row->work == NULL)
    {
        answer = filter_merged(filter, node, &primitive, inputs, &count);
    }
    else
    {
        inputs[0] = filter_input_found(filter, node, "in");
        inputs[1] = filter_input_found(filter, node, "in2");
        // an offset moves its input in the colors that the input has
        const unsigned int moved = row->work == &svg_filter_moved;
        primitive.linear = (moved == 1u) ? filter->results[inputs[0]].linear : primitive.linear;
        result->linear = primitive.linear;
        primitive.in = (count >= 1u) ? filter_input(filter, inputs[0], primitive.linear, 0u) : NULL;
        primitive.in2 = (count >= 2u) ? filter_input(filter, inputs[1], primitive.linear, 1u) : NULL;
        const unsigned int missing =
            ((count >= 1u) && (primitive.in == NULL)) || ((count >= 2u) && (primitive.in2 == NULL));
        answer = (missing == 1u) ? REDDO2D_NO_CELL : row->work(&primitive);
    }
    filter->count += 1u;
    answer = (answer == REDDO2D_READ) ? svg_filter_subregion(filter, node, inputs, count, result->box) : answer;
    if (answer == REDDO2D_READ)
    {
        filter_boxed(filter, primitive.out, result->box);
    }
    return answer;
}

// each cell that the filter took given back
static void filter_released(SvgFilter *filter)
{
    const CellOwner *const owner = filter->paint->owner;
    for (unsigned int at = 0u; at < filter->count; at += 1u)
    {
        if (filter->results[at].pixels != NULL)
        {
            g_platform_guard->buf_release(filter->results[at].pixels, owner);
        }
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (filter->spare[at] != NULL)
        {
            g_platform_guard->buf_release(filter->spare[at], owner);
        }
    }
    if (filter->work != NULL)
    {
        g_platform_guard->buf_release(filter->work, owner);
    }
}

// The primitives of the filter, each in turn. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a primitive that the
// paint does not hold. It is REDDO2D_TABLE_FULL past REDDO2D_SVG_PRIMITIVES, or the refusal of a primitive
static unsigned int filter_primitives_run(SvgFilter *filter)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int node = filter->resource->node;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int child = node + 1u; (answer == REDDO2D_READ) && (child < xml->nodes[node].end);
         child = xml->nodes[child].end)
    {
        const Reddo2dXmlPiece name = xml->nodes[child].name;
        // the name of a primitive begins with fe, and other elements, as desc and title are, go by
        const unsigned int primitive =
            (xml->nodes[child].kind == REDDO2D_XML_ELEMENT) && (name.length > 2u) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = xml->text + name.at, .other = "fe", .bytes = 2u) == 0);
        if (primitive == 0u)
        {
            continue;
        }
        const FilterRow *const row = filter_row_found(xml->text, name);
        answer = (row == NULL)                           ? REDDO2D_UNKNOWN
                 : (filter->count == SVG_FILTER_RESULTS) ? REDDO2D_TABLE_FULL
                                                         : filter_primitive_run(filter, child, row);
    }
    return answer;
}

unsigned int svg_filter_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url, embed_u32 *pixels)
{
    const Reddo2dSvgDocument *const document = paint->document;
    const unsigned int found = svg_resource_found(document, url, REDDO2D_SVG_FILTER);
    if (found == REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    SvgFilter filter;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &filter, .val = 0, .bytes = sizeof(filter));
    filter.paint = paint;
    filter.resource = &document->resources[found];
    filter.viewport_width = target->viewport_width;
    filter.viewport_height = target->viewport_height;
    unsigned int answer = svg_filter_region_read(&filter, target);
    SvgFilterResult *const source = &filter.results[SVG_FILTER_SOURCE];
    source->pixels = ((answer == REDDO2D_READ) && (filter.width != 0u)) ? filter_cell(&filter) : NULL;
    answer = ((answer == REDDO2D_READ) && (filter.width != 0u) && (source->pixels == NULL)) ? REDDO2D_NO_CELL : answer;
    filter.count = SVG_FILTER_NAMED;
    for (unsigned int at = 0u; at < SVG_FILTER_NAMED; at += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = filter.results[at].box, .src = filter.region,
                   .bytes = sizeof(filter.region));
    }
    for (unsigned int y = 0u; (source->pixels != NULL) && (y < filter.height); y += 1u)
    {
        // the region lies inside the paint: its places are not negative
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = source->pixels + ((size_t)y * filter.width),
                   .src = pixels + (((size_t)filter.region[1] + y) * paint->width) + (unsigned int)filter.region[0],
                   .bytes = (size_t)filter.width * sizeof(embed_u32));
    }
    answer = ((answer == REDDO2D_READ) && (source->pixels != NULL)) ? filter_primitives_run(&filter) : answer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0,
               .bytes = (size_t)paint->width * paint->height * sizeof(embed_u32));
    const SvgFilterResult *const last = &filter.results[filter.count - 1u];
    if ((answer == REDDO2D_READ) && (source->pixels != NULL) && (filter.count > SVG_FILTER_NAMED))
    {
        if (last->linear == 1u)
        {
            svg_filter_colors_moved(last->pixels, last->pixels, svg_filter_pixels(&filter), 0u);
        }
        for (unsigned int y = 0u; y < filter.height; y += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg,
                       .dst = pixels + (((size_t)filter.region[1] + y) * paint->width) + (unsigned int)filter.region[0],
                       .src = last->pixels + ((size_t)y * filter.width),
                       .bytes = (size_t)filter.width * sizeof(embed_u32));
        }
        // a region that turns covers part of the box of its pixels
        if ((target->to_pixels.skew_x != 0.0f) || (target->to_pixels.skew_y != 0.0f))
        {
            svg_box_clipped(paint, pixels, filter.region_user, target->to_pixels);
        }
    }
    filter_released(&filter);
    return answer;
}
