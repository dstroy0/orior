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
// A filter with no primitive, or a region with no size, hides the layer. A url that names no filter applies nothing.
//
// The filter knows the last reader of each result before the first primitive works. The plane of a result serves again
// after that reader. A last reader takes its input in other colors in place, and a blur works in the plane of its
// input. The source is the pixels of the layer, with the rows of the region together at their start
#include "../../base/arith/arith.h"
#include "../../graphics/compositor/compositor.h"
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
    {"feMerge", 0u, EMBED_NULL},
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

embed_u32 *svg_filter_plane(SvgFilter *filter)
{
    unsigned int at = 0u;
    while ((at < filter->planes_count) && (filter->used[at] != 0u))
    {
        at += 1u;
    }
    if (at == SVG_FILTER_PLANES)
    {
        return EMBED_NULL;
    }
    if (at == filter->planes_count)
    {
        filter->planes[at] = g_platform_guard->temporary_buf_alloc(svg_filter_pixels(filter) * EMBED_SIZEOF(embed_u32),
                                                                   filter->paint->owner);
        if (filter->planes[at] == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        filter->planes_count += 1u;
    }
    filter->used[at] = 1u;
    return filter->planes[at];
}

embed_u32 *svg_filter_work(SvgFilter *filter)
{
    if (filter->work == EMBED_NULL)
    {
        const CompositorBlurCfg size = {.width = filter->width, .height = filter->height};
        filter->work_bytes = compositor_blur_bytes(&size);
        // the work of a blur is smaller than the region and two lines, which a size holds
        filter->work = g_platform_guard->temporary_buf_alloc((embed_word)filter->work_bytes, filter->paint->owner);
    }
    return filter->work;
}

void svg_filter_plane_left(SvgFilter *filter, const embed_u32 *pixels)
{
    for (unsigned int at = 0u; at < filter->planes_count; at += 1u)
    {
        filter->used[at] = (filter->planes[at] == pixels) ? 0u : filter->used[at];
    }
}

// a clear plane of the filter, EMBED_NULL where the pool has none
static embed_u32 *filter_plane_clear(SvgFilter *filter)
{
    embed_u32 *const pixels = svg_filter_plane(filter);
    if (pixels != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0,
                   .bytes = svg_filter_pixels(filter) * EMBED_SIZEOF(embed_u32));
    }
    return pixels;
}

// the row of the primitive whose name is the piece, by a binary search, EMBED_NULL where none has it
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
    return EMBED_NULL;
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

// The pixels of the result at `at` in the colors of `linear`. A result in other colors takes them in place for its last
// reader. For another reader they go through a spare plane into `spare`. SourceAlpha and the clear input take a plane
// at their first use. The answer is EMBED_NULL where the pool has none
static embed_u32 *filter_input(SvgFilter *filter, unsigned int at, unsigned int linear, embed_u32 **spare)
{
    SvgFilterResult *const result = &filter->results[at];
    const embed_word count = svg_filter_pixels(filter);
    if (result->pixels == EMBED_NULL)
    {
        result->pixels = filter_plane_clear(filter);
        const embed_u32 *const source = filter->results[SVG_FILTER_SOURCE].pixels;
        for (embed_word place = 0u; (at == SVG_FILTER_ALPHA) && (result->pixels != EMBED_NULL) && (place < count);
             place += 1u)
        {
            result->pixels[place] = source[place] & 0xff000000u;
        }
    }
    // black and clear have the same bytes in both colors
    if ((result->pixels == EMBED_NULL) || (result->linear == linear) || (at == SVG_FILTER_ALPHA) ||
        (at == SVG_FILTER_CLEAR))
    {
        return result->pixels;
    }
    if (result->last == filter->count)
    {
        svg_filter_colors_moved(result->pixels, result->pixels, count, linear);
        result->linear = linear;
        return result->pixels;
    }
    *spare = svg_filter_plane(filter);
    if (*spare != EMBED_NULL)
    {
        svg_filter_colors_moved(result->pixels, *spare, count, linear);
    }
    return *spare;
}

// the place `place` of the paint in the pixels of the region that starts at `start`, inside 0 to `side`
EMBED_INLINE embed_word filter_place(int place, int start, unsigned int side)
{
    // a place after the first bound is not negative
    const unsigned int inside = (place > start) ? (unsigned int)(place - start) : 0u;
    return (inside < side) ? inside : side;
}

// each pixel of `pixels` outside the box of the pixels of the paint made clear
static void filter_boxed(const SvgFilter *filter, embed_u32 *pixels, const int *box)
{
    const embed_word left = filter_place(box[0], filter->region[0], filter->width);
    const embed_word right = filter_place(box[2], filter->region[0], filter->width);
    const embed_word top = filter_place(box[1], filter->region[1], filter->height);
    const embed_word bottom = filter_place(box[3], filter->region[1], filter->height);
    for (embed_word y = 0u; y < filter->height; y += 1u)
    {
        embed_u32 *const row = pixels + (y * filter->width);
        const embed_word kept = ((y >= top) && (y < bottom) && (left < right)) ? left : filter->width;
        const embed_word after = (kept < filter->width) ? right : filter->width;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .val = 0, .bytes = kept * EMBED_SIZEOF(embed_u32));
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row + after, .val = 0,
                   .bytes = (filter->width - after) * EMBED_SIZEOF(embed_u32));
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
        embed_u32 *spare = EMBED_NULL;
        const embed_u32 *const in = filter_input(filter, inputs[*count], primitive->linear, &spare);
        if (in == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        // the count of the pixels of a region is far inside the range of the count of a blend
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = primitive->out, .source = in,
                   .count = (embed_u32)svg_filter_pixels(filter));
        svg_filter_plane_left(filter, spare);
        *count += 1u;
    }
    return REDDO2D_READ;
}

// each plane of a result that no result reads after the one at work
static void filter_results_left(SvgFilter *filter)
{
    for (unsigned int at = 0u; at <= filter->count; at += 1u)
    {
        SvgFilterResult *const result = &filter->results[at];
        if ((result->pixels != EMBED_NULL) && (result->last <= filter->count))
        {
            svg_filter_plane_left(filter, result->pixels);
            result->pixels = EMBED_NULL;
        }
    }
}

// The inputs of the primitive that is no feMerge, and its work. The inputs at `inputs` are those of `in` and
// `in2`. A blur works in the plane of its input where no result reads that input again. The answer is REDDO2D_READ,
// REDDO2D_NO_CELL, or the refusal of the primitive
static unsigned int filter_worked(SvgFilter *filter, const FilterRow *row, SvgPrimitive *primitive,
                                  const unsigned int *inputs)
{
    SvgFilterResult *const first = &filter->results[inputs[0]];
    embed_u32 *spares[2] = {EMBED_NULL, EMBED_NULL};
    embed_u32 *const in =
        (row->inputs >= 1u) ? filter_input(filter, inputs[0], primitive->linear, &spares[0]) : EMBED_NULL;
    embed_u32 *const in2 =
        (row->inputs >= 2u) ? filter_input(filter, inputs[1], primitive->linear, &spares[1]) : EMBED_NULL;
    if (((row->inputs >= 1u) && (in == EMBED_NULL)) || ((row->inputs >= 2u) && (in2 == EMBED_NULL)))
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int blurs = row->work == &svg_filter_blurred;
    const unsigned int own = (blurs == 1u) && ((spares[0] != EMBED_NULL) || (first->last == filter->count));
    primitive->in = in;
    primitive->in2 = in2;
    primitive->out = (own == 1u) ? in : svg_filter_plane(filter);
    if (primitive->out == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the plane of the input goes from its holder to the result
    first->pixels = ((own == 1u) && (spares[0] == EMBED_NULL)) ? EMBED_NULL : first->pixels;
    spares[0] = (own == 1u) ? EMBED_NULL : spares[0];
    filter->results[filter->count].pixels = primitive->out;
    const unsigned int answer = row->work(primitive);
    svg_filter_plane_left(filter, spares[0]);
    svg_filter_plane_left(filter, spares[1]);
    return answer;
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
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    SvgFilterResult *const result = &filter->results[filter->count];
    unsigned int inputs[REDDO2D_SVG_PRIMITIVES] = {SVG_FILTER_SOURCE, SVG_FILTER_SOURCE};
    unsigned int count = row->inputs;
    // the result counts only after its work, as an input names the results before it
    if (row->work == EMBED_NULL)
    {
        primitive.out = filter_plane_clear(filter);
        result->pixels = primitive.out;
        answer =
            (primitive.out != EMBED_NULL) ? filter_merged(filter, node, &primitive, inputs, &count) : REDDO2D_NO_CELL;
    }
    else
    {
        inputs[0] = filter_input_found(filter, node, "in");
        inputs[1] = filter_input_found(filter, node, "in2");
        // an offset moves its input in the colors that the input has
        const unsigned int moved = row->work == &svg_filter_moved;
        primitive.linear = (moved == 1u) ? filter->results[inputs[0]].linear : primitive.linear;
        answer = filter_worked(filter, row, &primitive, inputs);
    }
    result->linear = primitive.linear;
    filter_results_left(filter);
    filter->count += 1u;
    answer = (answer == REDDO2D_READ) ? svg_filter_subregion(filter, node, inputs, count, result->box) : answer;
    if (answer == REDDO2D_READ)
    {
        filter_boxed(filter, result->pixels, result->box);
    }
    return answer;
}

// each cell that the filter took given back
static void filter_released(SvgFilter *filter)
{
    for (unsigned int at = 0u; at < filter->planes_count; at += 1u)
    {
        g_platform_guard->buf_release(filter->planes[at], filter->paint->owner);
    }
    if (filter->work != EMBED_NULL)
    {
        g_platform_guard->buf_release(filter->work, filter->paint->owner);
    }
}

// The first primitive of the filter from the node `child` on, or the end of the filter. The name of a primitive begins
// with fe, and other elements, as desc and title are, go by
static unsigned int filter_primitive_from(const SvgFilter *filter, unsigned int child)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int end = xml->nodes[filter->resource->node].end;
    unsigned int at = child;
    while ((at < end) && ((xml->nodes[at].kind != REDDO2D_XML_ELEMENT) || (xml->nodes[at].name.length <= 2u) ||
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = xml->text + xml->nodes[at].name.at, .other = "fe",
                                      .bytes = 2u) != 0)))
    {
        at = xml->nodes[at].end;
    }
    return at;
}

// The next result reads the result at `at`. The first read of SourceAlpha reads the source too
static void filter_reads(SvgFilter *filter, unsigned int at)
{
    if ((at == SVG_FILTER_ALPHA) && (filter->results[at].last == 0u))
    {
        filter->results[SVG_FILTER_SOURCE].last = filter->count;
    }
    filter->results[at].last = filter->count;
}

// The name and the last reader of each result, before the first primitive works. The layer reads the last result. The
// walk ends at the first primitive that the paint refuses, and the primitives then give that refusal
static void filter_planned(SvgFilter *filter)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int node = filter->resource->node;
    unsigned int child = filter_primitive_from(filter, node + 1u);
    while ((child < xml->nodes[node].end) && (filter->count < SVG_FILTER_RESULTS))
    {
        const FilterRow *const row = filter_row_found(xml->text, xml->nodes[child].name);
        if (row == EMBED_NULL)
        {
            break;
        }
        for (unsigned int at = child + 1u; (row->work == EMBED_NULL) && (at < xml->nodes[child].end);
             at = xml->nodes[at].end)
        {
            if ((xml->nodes[at].kind == REDDO2D_XML_ELEMENT) && svg_is(xml->text, xml->nodes[at].name, "feMergeNode"))
            {
                filter_reads(filter, filter_input_found(filter, at, "in"));
            }
        }
        if (row->inputs >= 1u)
        {
            filter_reads(filter, filter_input_found(filter, child, "in"));
        }
        if (row->inputs >= 2u)
        {
            filter_reads(filter, filter_input_found(filter, child, "in2"));
        }
        filter->results[filter->count].name = svg_trimmed(xml->text, svg_attribute(xml, child, "result").value);
        filter->count += 1u;
        child = filter_primitive_from(filter, xml->nodes[child].end);
    }
    filter->results[filter->count - 1u].last = SVG_FILTER_RESULTS;
    filter->count = SVG_FILTER_NAMED;
}

// The primitives of the filter, each in turn. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a primitive that the
// paint does not hold. It is REDDO2D_TABLE_FULL past REDDO2D_SVG_PRIMITIVES, or the refusal of a primitive
static unsigned int filter_primitives_run(SvgFilter *filter)
{
    const Reddo2dXml *const xml = filter->paint->document->xml;
    const unsigned int node = filter->resource->node;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int child = filter_primitive_from(filter, node + 1u);
         (answer == REDDO2D_READ) && (child < xml->nodes[node].end);
         child = filter_primitive_from(filter, xml->nodes[child].end))
    {
        const FilterRow *const row = filter_row_found(xml->text, xml->nodes[child].name);
        answer = (row == EMBED_NULL)                     ? REDDO2D_UNKNOWN
                 : (filter->count == SVG_FILTER_RESULTS) ? REDDO2D_TABLE_FULL
                                                         : filter_primitive_run(filter, child, row);
    }
    return answer;
}

// The rows of the region at `from` put at their places in the pixels of the layer, and each other pixel clear. The rows
// can lie together at the start of the layer. No row goes down, and thus the last row goes first
static void filter_layer_put(const SvgFilter *filter, const embed_u32 *from, embed_u32 *pixels)
{
    const embed_word width = filter->paint->width;
    // the region lies inside the paint: its places are not negative
    const embed_word left = (unsigned int)filter->region[0];
    const embed_word top = (unsigned int)filter->region[1];
    const embed_word right = left + filter->width;
    for (embed_word row = filter->height; row > 0u; row -= 1u)
    {
        embed_u32 *const to = pixels + ((top + row - 1u) * width);
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = to + left, .src = from + ((row - 1u) * filter->width),
                   .bytes = (embed_word)filter->width * EMBED_SIZEOF(embed_u32));
        EMBED_CALL(memor.set, MemoriaCfg, .dst = to + right, .val = 0,
                   .bytes = (width - right) * EMBED_SIZEOF(embed_u32));
    }
    // the left of a row can hold rows that still move, and it goes clear after them
    for (embed_word row = 0u; row < filter->height; row += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels + ((top + row) * width), .val = 0,
                   .bytes = left * EMBED_SIZEOF(embed_u32));
    }
    const embed_word bottom = top + filter->height;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0, .bytes = top * width * EMBED_SIZEOF(embed_u32));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels + (bottom * width), .val = 0,
               .bytes = (filter->paint->height - bottom) * width * EMBED_SIZEOF(embed_u32));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &filter, .val = 0, .bytes = EMBED_SIZEOF(filter));
    filter.paint = paint;
    filter.resource = &document->resources[found];
    filter.viewport_width = target->viewport_width;
    filter.viewport_height = target->viewport_height;
    unsigned int answer = svg_filter_region_read(&filter, target);
    const unsigned int sourced = (answer == REDDO2D_READ) && (filter.width != 0u);
    filter.results[SVG_FILTER_SOURCE].pixels = (sourced == 1u) ? pixels : EMBED_NULL;
    filter.count = SVG_FILTER_NAMED;
    for (unsigned int at = 0u; at < SVG_FILTER_NAMED; at += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = filter.results[at].box, .src = filter.region,
                   .bytes = EMBED_SIZEOF(filter.region));
    }
    for (unsigned int y = 0u; (sourced == 1u) && (y < filter.height); y += 1u)
    {
        // The region lies inside the paint: its places are not negative. No row goes up, and thus the first goes first
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = pixels + ((embed_word)y * filter.width),
                   .src = pixels + (((embed_word)filter.region[1] + y) * paint->width) + (unsigned int)filter.region[0],
                   .bytes = (embed_word)filter.width * EMBED_SIZEOF(embed_u32));
    }
    if (sourced == 1u)
    {
        filter_planned(&filter);
        answer = filter_primitives_run(&filter);
    }
    const SvgFilterResult *const last = &filter.results[filter.count - 1u];
    if ((answer != REDDO2D_READ) || (sourced == 0u) || (filter.count == SVG_FILTER_NAMED))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0,
                   .bytes = (embed_word)paint->width * paint->height * EMBED_SIZEOF(embed_u32));
    }
    else
    {
        if (last->linear == 1u)
        {
            svg_filter_colors_moved(last->pixels, last->pixels, svg_filter_pixels(&filter), 0u);
        }
        filter_layer_put(&filter, last->pixels, pixels);
        // a region that turns covers part of the box of its pixels
        if ((target->to_pixels.skew_x != 0.0f) || (target->to_pixels.skew_y != 0.0f))
        {
            svg_box_clipped(paint, pixels, filter.region_user, target->to_pixels);
        }
    }
    filter_released(&filter);
    return answer;
}
