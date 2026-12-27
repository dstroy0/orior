// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_paint.c: the paint of the shapes of an SVG document into a raster. Each shape gives its outline in its units
// (svg_outline.c), and the outline of its stroke from that (vector_stroke.c). A transform moves both into the pixels
// of the raster, and a fill gives the cover of each. Each row of a cover takes the color of its paint times the cover.
// The compositor puts the row over the layer under it (compositor.c).
//
// Each pixel of a layer holds its color times its alpha, in a cell of the temporary tier. The paint starts on a clear
// layer, and a layer of the document opens a clear layer over it (svg_layer.c). At the end the first layer goes over
// the raster, and a pixel that no shape covers keeps its value. A clip paints each shape of its run in white at its
// clip rule, with no stroke
#include "../../base/arith/arith.h"
#include "../../graphics/compositor/compositor.h"
#include "../../graphics/raster/raster_smooth.h"
#include "../../platform/platform_pool.h"
#include "svg_paint_internal.h"

// a source of the tile of a pattern, past the kinds of a gradient
#define PAINT_PATTERN 4u

// A source of color: none, one color multiplied by its alpha, a gradient or a pattern. Then the share of its alpha, 0
// to 1
typedef struct
{
    unsigned int kind;
    embed_u32 color;
    const SvgGradient *gradient;
    SvgPattern pattern;
    float alpha;
} PaintSource;

// The box from `left`, `top` to `right`, `bottom` joined to the box that the paint reached, where a caller asks for it.
// A right of 0 is no box yet
static void paint_reached(const SvgPaint *paint, unsigned int left, unsigned int top, unsigned int right,
                          unsigned int bottom)
{
    unsigned int *const reach = paint->reach;
    if (reach == EMBED_NULL)
    {
        return;
    }
    const int first = reach[2] == 0u;
    reach[0] = (first || (left < reach[0])) ? left : reach[0];
    reach[1] = (first || (top < reach[1])) ? top : reach[1];
    reach[2] = (right > reach[2]) ? right : reach[2];
    reach[3] = (bottom > reach[3]) ? bottom : reach[3];
}

unsigned int svg_paint_cover_made(SvgPaint *paint, VectorOutline *outline, unsigned int rule, int *box)
{
    float bounds[4];
    svg_outline_box(outline, bounds);
    const float left = arith_max_f32(arith_floor_f32(bounds[0]), (float)paint->left);
    const float top = arith_max_f32(arith_floor_f32(bounds[1]), (float)paint->top);
    const float right = arith_min_f32(arith_ceil_f32(bounds[0] + bounds[2]), (float)paint->right);
    const float bottom = arith_min_f32(arith_ceil_f32(bounds[1] + bounds[3]), (float)paint->bottom);
    if ((outline->points_count < 3u) || (right <= left) || (bottom <= top))
    {
        return 0u;
    }
    // the box lies inside the pixels of the paint, whose sides an int holds
    box[0] = (int)left;
    box[1] = (int)top;
    box[2] = (int)right - box[0];
    box[3] = (int)bottom - box[1];
    for (unsigned int at = 0u; at < outline->points_count; at += 1u)
    {
        outline->points[at].x -= left;
        outline->points[at].y -= top;
    }
    // the sides of the box are above 0
    const unsigned int width = (unsigned int)box[2];
    const unsigned int height = (unsigned int)box[3];
    paint_reached(paint, (unsigned int)box[0], (unsigned int)box[1], (unsigned int)box[0] + width,
                  (unsigned int)box[1] + height);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = paint->cover, .val = 0,
               .bytes = (embed_word)width * height * EMBED_SIZEOF(float));
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = outline, .rule = rule, .cover = paint->cover,
               .width = width, .height = height, .counts = paint->counts, .work = paint->work->fill,
               .scratch = paint->work->scratch);
    return 1u;
}

// the byte of a share of a cover from 0 to 1
EMBED_INLINE embed_u32 paint_share(float cover, float alpha)
{
    return (embed_u32)((cover * alpha * 255.0f) + 0.5f);
}

// The columns with cover of the row `cover` of `width` columns, into `span`: the first, and the one after the last. A
// part that turns leaves much of its box clear, and the row paints none of that
EMBED_INLINE void paint_span(const float *cover, unsigned int width, unsigned int *span)
{
    // a cover of 0 is four clear bytes
    const embed_word bytes = (embed_word)width * EMBED_SIZEOF(float);
    const embed_word clear = EMBED_CALL(memor.run, MemoriaCfg, .src = cover, .bytes = bytes, .val = 0u);
    const embed_word clear_end =
        (clear == bytes) ? 0u : EMBED_CALL(memor.run_last, MemoriaCfg, .src = cover, .bytes = bytes, .val = 0u);
    // a row holds fewer columns than an unsigned int counts
    span[0] = (unsigned int)(clear / EMBED_SIZEOF(float));
    span[1] = width - (unsigned int)(clear_end / EMBED_SIZEOF(float));
}

// The pixels of an image at the columns `span` of the row of the box at `x`, `y`, into the row of the paint. Each goes
// times the share of its cover. The parts of the transform that a row does not change stay out of the loop
static void paint_image_row(SvgPaint *paint, const PaintSource *source, const float *cover, const unsigned int *span,
                            unsigned int x, unsigned int y)
{
    const SvgPattern pattern = source->pattern;
    const VectorTransform inverse = pattern.inverse;
    const float alpha = source->alpha;
    const float pixel_y = (float)y + 0.5f;
    const float row_x = inverse.skew_x * pixel_y;
    const float row_y = inverse.scale_y * pixel_y;
    embed_u32 *const row = paint->row;
    const Raster tile = {.width = pattern.width, .height = pattern.height, .pixels = pattern.tile};
    for (unsigned int across = span[0]; (across < span[1]) && (pattern.smoothing == 0u); across += 1u)
    {
        const float pixel_x = (float)(x + across) + 0.5f;
        const float tile_x = (inverse.scale_x * pixel_x) + row_x + inverse.move_x;
        const float tile_y = (inverse.skew_y * pixel_x) + row_y + inverse.move_y;
        row[across] = svg_lanes_packed(
            svg_lanes_scaled(svg_tile_mixed(&pattern, tile_x, tile_y), paint_share(cover[across], alpha)));
    }
    for (unsigned int across = span[0]; (across < span[1]) && (pattern.smoothing != 0u); across += 1u)
    {
        const float pixel_x = (float)(x + across) + 0.5f;
        // the place lies on the tile or a step past it, as for the mix above
        const float tile_x = (inverse.scale_x * pixel_x) + row_x + inverse.move_x;
        const float tile_y = (inverse.skew_y * pixel_x) + row_y + inverse.move_y;
        const float kept_x = arith_min_f32(arith_max_f32(tile_x, -1.0f), (float)pattern.width + 1.0f);
        const float kept_y = arith_min_f32(arith_max_f32(tile_y, -1.0f), (float)pattern.height + 1.0f);
        row[across] = svg_pixel_scaled(raster_smooth(&tile, kept_x, kept_y, 1, pattern.smoothing),
                                       paint_share(cover[across], alpha));
    }
}

// the cover of `outline` painted by `source` over the layer at the top of the stack
static void paint_covered(SvgPaint *paint, VectorOutline *outline, unsigned int rule, const PaintSource *source)
{
    int box[4];
    if ((source->kind == SVG_GRADIENT_NONE) || (svg_paint_cover_made(paint, outline, rule, box) == 0u))
    {
        return;
    }
    embed_u32 *const layer = paint->stack[paint->depth];
    // the box lies inside the pixels of the paint: its places are not negative
    const unsigned int width = (unsigned int)box[2];
    for (unsigned int down = 0u; down < (unsigned int)box[3]; down += 1u)
    {
        const unsigned int y = (unsigned int)box[1] + down;
        const float *const covers = paint->cover + ((embed_word)down * width);
        unsigned int span[2];
        paint_span(covers, width, span);
        const int image = (source->kind == PAINT_PATTERN) && (source->pattern.smooth == 1u);
        if (image)
        {
            // the box lies inside the pixels of the paint: its places are not negative
            paint_image_row(paint, source, covers, span, (unsigned int)box[0], y);
        }
        for (unsigned int across = span[0]; (across < span[1]) && !image; across += 1u)
        {
            const float cover = covers[across];
            // a share of a cover from 0 to 1 is a byte from 0 to 255
            const embed_u32 share = paint_share(cover, source->alpha);
            const float x = (float)((unsigned int)box[0] + across);
            const embed_u32 color = ((share == 0u) || (source->kind == SVG_GRADIENT_SOLID)) ? source->color
                                    : (source->kind == PAINT_PATTERN)
                                        ? svg_pattern_color(&source->pattern, x, (float)y)
                                        : svg_gradient_color(source->gradient, x, (float)y);
            paint->row[across] = (share == 0u) ? 0u : svg_pixel_scaled(color, share);
        }
        EMBED_CALL(compositor_over, CompositorOverCfg,
                   .target = layer + ((embed_word)y * paint->width) + (unsigned int)box[0] + span[0],
                   .source = paint->row + span[0], .count = (span[1] > span[0]) ? (span[1] - span[0]) : 0u);
    }
}

// The source of the paint `paint_read` of the shape. A url takes its gradient or its pattern, or the paint after it
// where it names neither. The tile of a pattern is a cell that the caller gives back. The answer is REDDO2D_READ, or
// the refusal of the gradient or the pattern
static unsigned int paint_source_made(SvgPaint *paint, const Reddo2dSvgShape *shape, const Reddo2dSvgPaint *paint_read,
                                      const float *box, VectorTransform to_pixels, PaintSource *source)
{
    unsigned int kind = paint_read->kind;
    source->kind = SVG_GRADIENT_SOLID;
    if (kind == REDDO2D_SVG_PAINT_URL)
    {
        SvgGradientCtx made = {.document = paint->document,
                               .shape = shape,
                               .url = paint_read->url,
                               .box = box,
                               .to_pixels = to_pixels,
                               .gradient = &paint->work->gradient};
        unsigned int answer = svg_gradient_made(&made);
        if (answer == REDDO2D_READ)
        {
            source->kind = paint->work->gradient.kind;
            source->color = paint->work->gradient.colors[0];
            source->gradient = &paint->work->gradient;
            return REDDO2D_READ;
        }
        const SvgPatternCtx tiled = {.paint = paint,
                                     .shape = shape,
                                     .url = paint_read->url,
                                     .box = box,
                                     .to_pixels = to_pixels,
                                     .pattern = &source->pattern};
        answer = (answer == REDDO2D_NAME_UNKNOWN) ? svg_pattern_made(&tiled) : answer;
        if (answer == REDDO2D_READ)
        {
            source->kind = (source->pattern.tile != EMBED_NULL) ? PAINT_PATTERN : SVG_GRADIENT_NONE;
            return REDDO2D_READ;
        }
        if (answer != REDDO2D_NAME_UNKNOWN)
        {
            return answer;
        }
        kind = paint_read->fallback;
    }
    source->kind = (kind == REDDO2D_SVG_PAINT_NONE) ? SVG_GRADIENT_NONE : SVG_GRADIENT_SOLID;
    source->color = svg_premultiplied((kind == REDDO2D_SVG_PAINT_CURRENT) ? shape->style.color : paint_read->color);
    return REDDO2D_READ;
}

// The paint of the fill of the shape by `source`, or of its stroke where `stroke` is 1, through `to_pixels` at `pixels`
// pixels a unit. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL for an outline past its room
static unsigned int paint_part(SvgPaint *paint, const Reddo2dSvgShape *shape, unsigned int stroke,
                               const PaintSource *source, VectorTransform to_pixels, float pixels)
{
    const Reddo2dSvgStyle *const style = &shape->style;
    VectorOutline outline = svg_work_outline(paint->work, 0u);
    VectorOutline line = svg_work_outline(paint->work, 1u);
    const SvgOutlineCtx made = {
        .document = paint->document, .shape = shape, .outline = &outline, .pixels = pixels, .text = &paint->text};
    unsigned int answer = svg_outline_made(&made);
    if ((answer == REDDO2D_READ) && (stroke == 1u))
    {
        const unsigned int stroked =
            EMBED_CALL(vector_outline.stroke, VectorCfg, .outline_read = &outline, .outline = &line,
                       .line_width = style->stroke_width, .cap = style->cap, .join = style->join,
                       .miter_limit = style->miter_limit, .dashes = style->dashes, .dash_count = style->dash_count,
                       .dash_offset = style->dash_offset, .pixels = pixels);
        answer = (stroked == VECTOR_FULL) ? REDDO2D_TABLE_FULL : REDDO2D_READ;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    VectorOutline *const drawn = (stroke == 1u) ? &line : &outline;
    const unsigned int rule =
        (stroke == 1u) ? VECTOR_NONZERO : ((paint->clip == 1u) ? style->clip_rule : style->fill_rule);
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = drawn, .transform = to_pixels);
    paint_covered(paint, drawn, rule, source);
    return REDDO2D_READ;
}

// The image of the shape painted at its opacity, the box where it lies filled from its tile. The answer is
// REDDO2D_READ, or the refusal of the image
static unsigned int paint_image(SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels, float pixels)
{
    PaintSource source = {.kind = PAINT_PATTERN, .alpha = shape->style.opacity};
    float box[4];
    unsigned int answer = svg_image_made(paint, shape, to_pixels, &source.pattern, box);
    if ((answer != REDDO2D_READ) || (source.pattern.tile == EMBED_NULL))
    {
        return answer;
    }
    Reddo2dSvgShape filled = *shape;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = filled.numbers, .src = box, .bytes = EMBED_SIZEOF(box));
    filled.style.fill_rule = VECTOR_NONZERO;
    answer = paint_part(paint, &filled, 0u, &source, to_pixels, pixels);
    g_platform_guard->buf_release(source.pattern.tile, paint->owner);
    return answer;
}

// The shape `at` painted: its fill, then its stroke, each from its source. An image fills its box from its tile, and a
// clip takes no image. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL for an outline past its room, or the refusal of a
// value of a gradient or of an image
static unsigned int paint_shape(SvgPaint *paint, unsigned int at)
{
    const Reddo2dSvgShape *const shape = &paint->document->shapes[at];
    const Reddo2dSvgStyle *const style = &shape->style;
    if ((style->visible == 0u) || ((shape->kind == REDDO2D_SVG_IMAGE) && (paint->clip == 1u)))
    {
        return REDDO2D_READ;
    }
    VectorTransform to_pixels = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = paint->transform, .then = shape->transform,
               .transform_out = &to_pixels);
    const float determinant = (to_pixels.scale_x * to_pixels.scale_y) - (to_pixels.skew_x * to_pixels.skew_y);
    const float pixels = (float)arith_root((double)((determinant < 0.0f) ? -determinant : determinant));
    if (shape->kind == REDDO2D_SVG_IMAGE)
    {
        return paint_image(paint, shape, to_pixels, pixels);
    }
    const unsigned int clip = paint->clip;
    const unsigned int parts[2] = {
        (((clip == 1u) || (style->fill.kind != REDDO2D_SVG_PAINT_NONE)) && (shape->kind != REDDO2D_SVG_LINE)) ? 1u : 0u,
        ((clip == 0u) && (style->stroke.kind != REDDO2D_SVG_PAINT_NONE) && (style->stroke_width > 0.0f)) ? 1u : 0u};
    const unsigned int urls =
        (style->fill.kind == REDDO2D_SVG_PAINT_URL) || (style->stroke.kind == REDDO2D_SVG_PAINT_URL);
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    unsigned int answer = REDDO2D_READ;
    if ((urls == 1u) && (clip == 0u))
    {
        // a url takes the box of the fill of the shape in its units
        VectorOutline outline = svg_work_outline(paint->work, 0u);
        const SvgOutlineCtx made = {
            .document = paint->document, .shape = shape, .outline = &outline, .pixels = pixels, .text = &paint->text};
        answer = svg_outline_made(&made);
        svg_outline_box(&outline, box);
    }
    for (unsigned int part = 0u; (part < 2u) && (answer == REDDO2D_READ); part += 1u)
    {
        PaintSource source = {.kind = SVG_GRADIENT_SOLID, .color = 0xffffffffu, .alpha = 1.0f};
        if ((parts[part] == 0u) || (clip == 1u))
        {
            answer = (parts[part] == 1u) ? paint_part(paint, shape, part, &source, to_pixels, pixels) : answer;
            continue;
        }
        // the source comes before the outline, as the tile of a pattern paints through the work of the paint
        answer = paint_source_made(paint, shape, (part == 1u) ? &style->stroke : &style->fill, box, to_pixels, &source);
        source.alpha = ((part == 1u) ? style->stroke_opacity : style->fill_opacity) * style->opacity;
        answer = (answer == REDDO2D_READ) ? paint_part(paint, shape, part, &source, to_pixels, pixels) : answer;
        if (source.kind == PAINT_PATTERN)
        {
            g_platform_guard->buf_release(source.pattern.tile, paint->owner);
        }
    }
    // the markers paint after the fill and the stroke, and a clip and a text take none of them
    return ((answer == REDDO2D_READ) && (clip == 0u) && (shape->kind != REDDO2D_SVG_TEXT))
               ? svg_markers_painted(paint, shape, to_pixels)
               : answer;
}

unsigned int svg_paint_run(SvgPaint *paint)
{
    const Reddo2dSvgDocument *const document = paint->document;
    unsigned int layer = paint->first_layer;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = paint->first_shape; (at < paint->end_shape) && (answer == REDDO2D_READ); at += 1u)
    {
        while ((answer == REDDO2D_READ) && (paint->depth > 0u) &&
               (at >= (document->layers[paint->stack_layers[paint->depth]].first_shape +
                       document->layers[paint->stack_layers[paint->depth]].shapes)))
        {
            answer = svg_paint_layer_closed(paint);
        }
        // a layer that begins before the run, or ends past it, belongs to what holds the run and does not open
        while ((answer == REDDO2D_READ) && (layer < document->layers_count) &&
               (document->layers[layer].first_shape <= at))
        {
            const Reddo2dSvgLayer *const open = &document->layers[layer];
            const unsigned int inside = (open->first_shape == at) && (open->shapes != 0u) &&
                                        ((open->first_shape + open->shapes) <= paint->end_shape);
            answer = (inside == 1u) ? svg_paint_layer_opened(paint, layer) : REDDO2D_READ;
            // a filter of a layer can reach past the box of its shapes
            if (inside == 1u)
            {
                // the part that the paint writes lies inside the raster: its places are not negative
                paint_reached(paint, (unsigned int)paint->left, (unsigned int)paint->top, (unsigned int)paint->right,
                              (unsigned int)paint->bottom);
            }
            paint->refused_shape = at;
            layer += 1u;
        }
        if (answer == REDDO2D_READ)
        {
            answer = paint_shape(paint, at);
            paint->refused_shape = at;
        }
    }
    while (paint->depth > 0u)
    {
        if (answer == REDDO2D_READ)
        {
            answer = svg_paint_layer_closed(paint);
            continue;
        }
        g_platform_guard->buf_release(paint->stack[paint->depth], paint->owner);
        paint->depth -= 1u;
    }
    return answer;
}

void svg_paint_nested(const SvgPaint *outer, SvgPaint *inner)
{
    *inner = *outer;
    inner->nesting = outer->nesting + 1u;
    inner->depth = 0u;
    inner->stack[0] = EMBED_NULL;
    inner->stack_layers[0] = REDDO2D_NONE;
    inner->clip = 0u;
    // the pixels of an inner paint are not those of the raster
    inner->reach = EMBED_NULL;
}

// The first layer of the paint put over the raster. A raster of straight pixels takes each pixel that the layer
// covers multiplied by its alpha and back. A raster of `premultiplied` pixels takes the layer over it as it is
static void paint_raster_put(const SvgPaint *paint, Raster *raster, unsigned int premultiplied)
{
    const embed_u32 *const pixels = paint->stack[0];
    // the part that the paint writes lies inside the raster: its places are not negative
    const unsigned int width = (unsigned int)(paint->right - paint->left);
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        const embed_word start = ((embed_word)y * raster->width) + (unsigned int)paint->left;
        if (premultiplied != 0u)
        {
            EMBED_CALL(compositor_over, CompositorOverCfg, .target = raster->pixels + start, .source = pixels + start,
                       .count = width);
            continue;
        }
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            paint->row[x] = svg_premultiplied(raster->pixels[start + x]);
        }
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = paint->row, .source = pixels + start, .count = width);
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const embed_u32 had = paint->row[x];
            const embed_u32 alpha = had >> 24u;
            // a pixel that the paint does not cover keeps its value, and a clear pixel has no channel to divide
            if (((pixels[start + x] >> 24u) == 0u) || (alpha == 0u))
            {
                continue;
            }
            embed_u32 straight = had & 0xff000000u;
            for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
            {
                const embed_u32 channel = ((((had >> shift) & 0xffu) * 255u) + (alpha / 2u)) / alpha;
                straight |= ((channel > 255u) ? 255u : channel) << shift;
            }
            raster->pixels[start + x] = straight;
        }
    }
}

// The box of `outline` joined to the box from `least` to `most`, x and y of each. `found` is 0 before the first one
static void paint_box_joined(const VectorOutline *outline, float *least, float *most, unsigned int *found)
{
    if (outline->points_count == 0u)
    {
        return;
    }
    float part[4];
    svg_outline_box(outline, part);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float from = part[axis];
        const float to = part[axis] + part[axis + 2u];
        least[axis] = (*found != 0u) ? arith_min_f32(least[axis], from) : from;
        most[axis] = (*found != 0u) ? arith_max_f32(most[axis], to) : to;
    }
    *found = 1u;
}

unsigned int reddo2d_svg_boxed(const Reddo2dSvgPaintCfg *args)
{
    const Reddo2dSvgDocument *const document = args->document_read;
    float least[2] = {0.0f, 0.0f};
    float most[2] = {0.0f, 0.0f};
    unsigned int found = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->box_out, .val = 0, .bytes = 4u * EMBED_SIZEOF(float));
    void *const cell = g_platform_guard->temporary_buf_alloc((embed_word)svg_work_bytes(document), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    SvgPaintWork *const work = svg_work_laid(document, cell);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = args->first_shape; (answer == REDDO2D_READ) && (at < (args->first_shape + args->shapes));
         at += 1u)
    {
        const Reddo2dSvgShape *const shape = &document->shapes[at];
        const Reddo2dSvgStyle *const style = &shape->style;
        if ((style->visible == 0u) || (shape->kind == REDDO2D_SVG_TEXT))
        {
            continue;
        }
        VectorOutline outline = svg_work_outline(work, 0u);
        VectorOutline line = svg_work_outline(work, 1u);
        const SvgOutlineCtx made = {.document = document, .shape = shape, .outline = &outline, .pixels = 1.0f};
        answer = svg_outline_made(&made);
        const int image = shape->kind == REDDO2D_SVG_IMAGE;
        const int stroked = !image && (style->stroke.kind != REDDO2D_SVG_PAINT_NONE) && (style->stroke_width > 0.0f);
        if ((answer == REDDO2D_READ) && stroked)
        {
            const unsigned int whole =
                EMBED_CALL(vector_outline.stroke, VectorCfg, .outline_read = &outline, .outline = &line,
                           .line_width = style->stroke_width, .cap = style->cap, .join = style->join,
                           .miter_limit = style->miter_limit, .dashes = style->dashes, .dash_count = style->dash_count,
                           .dash_offset = style->dash_offset, .pixels = 1.0f);
            answer = (whole == VECTOR_FULL) ? REDDO2D_TABLE_FULL : REDDO2D_READ;
        }
        VectorTransform into = SVG_IDENTITY;
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = args->transform, .then = shape->transform,
                   .transform_out = &into);
        const int filled = image || ((style->fill.kind != REDDO2D_SVG_PAINT_NONE) && (shape->kind != REDDO2D_SVG_LINE));
        if ((answer == REDDO2D_READ) && filled)
        {
            EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = into);
            paint_box_joined(&outline, least, most, &found);
        }
        if ((answer == REDDO2D_READ) && stroked)
        {
            EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &line, .transform = into);
            paint_box_joined(&line, least, most, &found);
        }
    }
    g_platform_guard->buf_release(cell, args->owner);
    if (answer == REDDO2D_READ)
    {
        args->box_out[0] = least[0];
        args->box_out[1] = least[1];
        args->box_out[2] = most[0] - least[0];
        args->box_out[3] = most[1] - least[1];
    }
    return answer;
}

unsigned long long reddo2d_svg_room(const Reddo2dSvgDocument *document, unsigned int width, unsigned int height)
{
    // First comes the work, then the cover, a word for each pixel. Last come a row of words, and a byte for each of its
    // pixels
    return svg_work_bytes(document) + ((unsigned long long)width * height * EMBED_SIZEOF(float)) +
           ((unsigned long long)width * (EMBED_SIZEOF(embed_u32) + 1ULL));
}

unsigned int reddo2d_svg_painted(const Reddo2dSvgPaintCfg *args)
{
    Raster *const raster = args->raster;
    *args->shape_out = args->first_shape;
    if (args->reach_out != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->reach_out, .val = 0, .bytes = 4u * EMBED_SIZEOF(unsigned int));
    }
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    // the sides of a raster are far inside what an int holds
    SvgPaint paint = {.document = args->document_read,
                      .owner = args->owner,
                      .transform = args->transform,
                      .first_shape = args->first_shape,
                      .end_shape = args->first_shape + args->shapes,
                      .images = args->images,
                      .smoothing = args->smoothing,
                      .reach = args->reach_out,
                      .text = {.programs = args->programs,
                               .programs_count = args->programs_count,
                               .face = args->face,
                               .owner = args->owner},
                      .width = raster->width,
                      .height = raster->height,
                      .left = clipped ? ((clip.x > 0) ? clip.x : 0) : 0,
                      .top = clipped ? ((clip.y > 0) ? clip.y : 0) : 0,
                      .right = (int)raster->width,
                      .bottom = (int)raster->height,
                      .stack_layers = {REDDO2D_NONE}};
    paint.right = (clipped && ((clip.x + clip.width) < paint.right)) ? (clip.x + clip.width) : paint.right;
    paint.bottom = (clipped && ((clip.y + clip.height) < paint.bottom)) ? (clip.y + clip.height) : paint.bottom;
    if ((paint.right <= paint.left) || (paint.bottom <= paint.top) || (args->shapes == 0u))
    {
        return REDDO2D_READ;
    }
    const CellOwner *const owner = args->owner;
    const int roomed = args->room != EMBED_NULL;
    void *const room_cell =
        roomed ? EMBED_NULL
               : g_platform_guard->temporary_buf_alloc(
                     (embed_word)reddo2d_svg_room(args->document_read, raster->width, raster->height), owner);
    // Explicit cast takes the room of the caller, or the cell, as its bytes
    unsigned char *const room = (unsigned char *)(roomed ? args->room : room_cell);
    if (room == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    paint.work = svg_work_laid(args->document_read, room);
    // Explicit casts take the place after the work as the cover, and the place after the cover as the row
    paint.cover = (float *)(void *)(room + (embed_word)svg_work_bytes(args->document_read));
    paint.row = (embed_u32 *)(void *)(paint.cover + ((embed_word)raster->width * raster->height));
    paint.counts = (unsigned char *)(paint.row + raster->width);
    // The first layer is the ground of the paint, and the stack starts at it. A clear raster is its own ground, as a
    // paint over clear pixels is the paint itself
    embed_u32 *const layer_cell = roomed ? EMBED_NULL : svg_layer_cell(&paint);
    paint.stack[0] = roomed ? raster->pixels : layer_cell;
    unsigned int answer = (paint.stack[0] != EMBED_NULL) ? REDDO2D_READ : REDDO2D_NO_CELL;
    answer = (answer == REDDO2D_READ) ? svg_text_placed(&paint.text, paint.document, &paint.refused_shape) : answer;
    answer = (answer == REDDO2D_READ) ? svg_paint_run(&paint) : answer;
    *args->shape_out = (answer == REDDO2D_READ) ? args->first_shape : paint.refused_shape;
    if ((answer == REDDO2D_READ) && !roomed)
    {
        paint_raster_put(&paint, raster, args->premultiplied);
    }
    void *const cells[3] = {paint.text.places, layer_cell, room_cell};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], owner);
        }
    }
    return answer;
}
