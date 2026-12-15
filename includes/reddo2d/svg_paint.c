// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_paint.c: the paint of the shapes of an SVG document into a raster. Each shape gives its outline in its units
// (svg_outline.c), and the outline of its stroke from that (vector_stroke.c). A transform moves both into the pixels
// of the raster, and a fill gives the cover of each. Each row of a cover takes the color of its paint times the cover.
// The compositor puts the row over the layer under it (compositor.c).
//
// Each pixel of a layer holds its color times its alpha, in a cell of the temporary tier. The paint starts on a clear
// layer, and a layer of the document opens a clear layer over it. A layer goes down at its opacity, through the cover
// of its viewport where that clips. At the end the first layer goes over the raster, and a pixel that no shape covers
// keeps its value
#include "../arith/arith.h"
#include "../compositor/compositor.h"
#include "../platform/platform_pool.h"
#include "svg_internal.h"

// The room of the outlines of one shape, of the crossings of a fill, and of a gradient, in one cell
typedef struct
{
    VectorPoint points[REDDO2D_SVG_POINTS];
    unsigned int ends[REDDO2D_SVG_CONTOURS];
    unsigned char closed[REDDO2D_SVG_CONTOURS];
    VectorPoint stroke_points[REDDO2D_SVG_STROKE_POINTS];
    unsigned int stroke_ends[REDDO2D_SVG_CONTOURS];
    unsigned char stroke_closed[REDDO2D_SVG_CONTOURS];
    VectorCrossing crossings[REDDO2D_SVG_STROKE_POINTS];
    VectorCrossing scratch[REDDO2D_SVG_STROKE_POINTS];
    SvgGradient gradient;
} PaintWork;

// A source of color: none, one color multiplied by its alpha, or a gradient. Then the share of its alpha, 0 to 1
typedef struct
{
    unsigned int kind;
    embed_u32 color;
    const SvgGradient *gradient;
    float alpha;
} PaintSource;

// A paint: the call and its document, the room of one shape, the cover of the raster, and a row and its counts. Then
// the size of the raster, the part of it that the paint writes, and the stack of layers with their records
typedef struct
{
    const Reddo2dSvgPaintCfg *args;
    const Reddo2dSvgDocument *document;
    PaintWork *work;
    float *cover;
    embed_u32 *row;
    unsigned char *counts;
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    int right;
    int bottom;
    embed_u32 *stack[REDDO2D_SVG_LAYERS + 1u];
    unsigned int stack_layers[REDDO2D_SVG_LAYERS + 1u];
    unsigned int depth;
} PaintCtx;

// the outline of the shape and the outline of its stroke, each over the room of the work
static VectorOutline paint_outline(PaintWork *work, unsigned int stroke)
{
    return (stroke == 1u) ? (VectorOutline){.points = work->stroke_points,
                                            .points_room = REDDO2D_SVG_STROKE_POINTS,
                                            .ends = work->stroke_ends,
                                            .closed = work->stroke_closed,
                                            .contours_room = REDDO2D_SVG_CONTOURS}
                          : (VectorOutline){.points = work->points,
                                            .points_room = REDDO2D_SVG_POINTS,
                                            .ends = work->ends,
                                            .closed = work->closed,
                                            .contours_room = REDDO2D_SVG_CONTOURS};
}

// The cover of `outline`, in the pixels of the raster, by `rule`, into the cover of the paint at its box. The box goes
// into `box`, left, top, width and height, inside the part that the paint writes. The answer is 0 for an empty box
static unsigned int paint_cover_made(PaintCtx *paint, VectorOutline *outline, unsigned int rule, int *box)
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
    // the box lies inside the raster, whose sides an int holds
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = paint->cover, .val = 0, .bytes = (size_t)width * height * sizeof(float));
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = outline, .rule = rule, .cover = paint->cover,
               .width = width, .height = height, .counts = paint->counts, .crossings = paint->work->crossings,
               .scratch = paint->work->scratch);
    return 1u;
}

// the cover of `outline` painted by `source` over the layer at the top of the stack
static void paint_covered(PaintCtx *paint, VectorOutline *outline, unsigned int rule, const PaintSource *source)
{
    int box[4];
    if ((source->kind == SVG_GRADIENT_NONE) || (paint_cover_made(paint, outline, rule, box) == 0u))
    {
        return;
    }
    embed_u32 *const layer = paint->stack[paint->depth];
    // the box lies inside the raster: its places are not negative
    const unsigned int width = (unsigned int)box[2];
    for (unsigned int down = 0u; down < (unsigned int)box[3]; down += 1u)
    {
        const unsigned int y = (unsigned int)box[1] + down;
        for (unsigned int across = 0u; across < width; across += 1u)
        {
            const float cover = paint->cover[(down * width) + across];
            // a share of a cover from 0 to 1 is a byte from 0 to 255
            const embed_u32 share = (embed_u32)((cover * source->alpha * 255.0f) + 0.5f);
            const embed_u32 color =
                ((share == 0u) || (source->kind == SVG_GRADIENT_SOLID))
                    ? source->color
                    : svg_gradient_color(source->gradient, (float)((unsigned int)box[0] + across), (float)y);
            paint->row[across] = (share == 0u) ? 0u : svg_pixel_scaled(color, share);
        }
        EMBED_CALL(gui_compositor_over, GuiCompositorOverCfg,
                   .target = layer + ((size_t)y * paint->width) + (unsigned int)box[0], .source = paint->row,
                   .count = width);
    }
}

// The source of the paint `paint_read` of the shape. A url takes its gradient, or the paint after it where it names
// none. The answer is REDDO2D_READ, or the refusal of a value of the gradient
static unsigned int paint_source_made(PaintCtx *paint, const Reddo2dSvgShape *shape, const Reddo2dSvgPaint *paint_read,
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
        const unsigned int answer = svg_gradient_made(&made);
        if (answer == REDDO2D_READ)
        {
            source->kind =
                (paint->work->gradient.kind == SVG_GRADIENT_SOLID) ? SVG_GRADIENT_SOLID : paint->work->gradient.kind;
            source->color = paint->work->gradient.colors[0];
            source->gradient = &paint->work->gradient;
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

// The shape `at` painted: its fill, then its stroke. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL for an outline past
// its room, or the refusal of a value of a gradient
static unsigned int paint_shape(PaintCtx *paint, unsigned int at)
{
    const Reddo2dSvgShape *const shape = &paint->document->shapes[at];
    const Reddo2dSvgStyle *const style = &shape->style;
    if ((shape->kind == REDDO2D_SVG_TEXT) || (shape->kind == REDDO2D_SVG_IMAGE) || (style->visible == 0u))
    {
        return REDDO2D_READ;
    }
    VectorTransform to_pixels = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = paint->args->transform, .then = shape->transform,
               .transform_out = &to_pixels);
    const float determinant = (to_pixels.scale_x * to_pixels.scale_y) - (to_pixels.skew_x * to_pixels.skew_y);
    const float pixels = (float)arith_root((double)((determinant < 0.0f) ? -determinant : determinant));
    VectorOutline outline = paint_outline(paint->work, 0u);
    VectorOutline stroke = paint_outline(paint->work, 1u);
    const SvgOutlineCtx made = {.document = paint->document, .shape = shape, .outline = &outline, .pixels = pixels};
    unsigned int answer = svg_outline_made(&made);
    float box[4];
    svg_outline_box(&outline, box);
    const unsigned int stroked =
        ((style->stroke.kind != REDDO2D_SVG_PAINT_NONE) && (style->stroke_width > 0.0f)) ? 1u : 0u;
    if ((answer == REDDO2D_READ) && (stroked == 1u))
    {
        const unsigned int line =
            EMBED_CALL(vector_outline.stroke, VectorCfg, .outline_read = &outline, .outline = &stroke,
                       .line_width = style->stroke_width, .cap = style->cap, .join = style->join,
                       .miter_limit = style->miter_limit, .dashes = style->dashes, .dash_count = style->dash_count,
                       .dash_offset = style->dash_offset, .pixels = pixels);
        answer = (line == VECTOR_FULL) ? REDDO2D_TABLE_FULL : REDDO2D_READ;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = to_pixels);
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &stroke, .transform = to_pixels);
    PaintSource source = {.kind = SVG_GRADIENT_NONE};
    if ((style->fill.kind != REDDO2D_SVG_PAINT_NONE) && (shape->kind != REDDO2D_SVG_LINE))
    {
        answer = paint_source_made(paint, shape, &style->fill, box, to_pixels, &source);
        source.alpha = style->fill_opacity * style->opacity;
        if (answer == REDDO2D_READ)
        {
            paint_covered(paint, &outline, style->fill_rule, &source);
        }
    }
    if ((answer == REDDO2D_READ) && (stroked == 1u))
    {
        answer = paint_source_made(paint, shape, &style->stroke, box, to_pixels, &source);
        source.alpha = style->stroke_opacity * style->opacity;
        if (answer == REDDO2D_READ)
        {
            paint_covered(paint, &stroke, VECTOR_NONZERO, &source);
        }
    }
    return answer;
}

// a clear cell of the pixels of a layer, NULL where the pool has none
static embed_u32 *paint_cell_cleared(const PaintCtx *paint)
{
    const size_t bytes = (size_t)paint->width * paint->height * sizeof(embed_u32);
    embed_u32 *const pixels = g_platform_guard->temporary_buf_alloc(bytes, paint->args->owner);
    if (pixels != NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0, .bytes = bytes);
    }
    return pixels;
}

// The layer `layer` opened: a clear cell over the stack. The answer is REDDO2D_READ, REDDO2D_RANGE past
// REDDO2D_SVG_LAYERS, or REDDO2D_NO_CELL
static unsigned int paint_layer_opened(PaintCtx *paint, unsigned int layer)
{
    if (paint->depth == REDDO2D_SVG_LAYERS)
    {
        return REDDO2D_RANGE;
    }
    embed_u32 *const pixels = paint_cell_cleared(paint);
    if (pixels == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    paint->depth += 1u;
    paint->stack[paint->depth] = pixels;
    paint->stack_layers[paint->depth] = layer;
    return REDDO2D_READ;
}

// The layer at the top of the stack masked by the cover of its viewport, where the viewport clips. Each pixel outside
// the box takes 0
static void paint_viewport_clipped(PaintCtx *paint, const Reddo2dSvgLayer *layer)
{
    VectorOutline outline = paint_outline(paint->work, 0u);
    const float *const box = layer->box;
    const VectorPoint corners[5] = {{box[0], box[1]},
                                    {box[0] + box[2], box[1]},
                                    {box[0] + box[2], box[1] + box[3]},
                                    {box[0], box[1] + box[3]},
                                    {box[0], box[1]}};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        outline.points[at] = corners[at];
    }
    outline.points_count = 5u;
    outline.ends[0] = 5u;
    outline.closed[0] = 1u;
    outline.contours_count = 1u;
    VectorTransform to_pixels = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = paint->args->transform,
               .then = layer->box_transform, .transform_out = &to_pixels);
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = to_pixels);
    int kept[4] = {0, 0, 0, 0};
    const unsigned int covered = paint_cover_made(paint, &outline, VECTOR_NONZERO, kept);
    embed_u32 *const pixels = paint->stack[paint->depth];
    // the part that the paint writes lies inside the raster: its places are not negative
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        for (unsigned int x = (unsigned int)paint->left; x < (unsigned int)paint->right; x += 1u)
        {
            const int inside = (covered == 1u) && ((int)x >= kept[0]) && ((int)x < (kept[0] + kept[2])) &&
                               ((int)y >= kept[1]) && ((int)y < (kept[1] + kept[3]));
            // a place inside the box is a place of the cover, and a share of it is a byte
            const float share = inside ? paint->cover[(((int)y - kept[1]) * kept[2]) + ((int)x - kept[0])] : 0.0f;
            embed_u32 *const pixel = &pixels[((size_t)y * paint->width) + x];
            *pixel = svg_pixel_scaled(*pixel, (embed_u32)((share * 255.0f) + 0.5f));
        }
    }
}

// the layer at the top of the stack put over the layer under it at its opacity, and its cell given back
static void paint_layer_closed(PaintCtx *paint)
{
    const Reddo2dSvgLayer *const layer = &paint->document->layers[paint->stack_layers[paint->depth]];
    embed_u32 *const pixels = paint->stack[paint->depth];
    embed_u32 *const under = paint->stack[paint->depth - 1u];
    if (layer->clips == 1u)
    {
        paint_viewport_clipped(paint, layer);
    }
    // an opacity from 0 to 1 is a byte from 0 to 255
    const embed_u32 share = (embed_u32)((arith_min_f32(arith_max_f32(layer->opacity, 0.0f), 1.0f) * 255.0f) + 0.5f);
    // the part that the paint writes lies inside the raster: its places are not negative
    const unsigned int width = (unsigned int)(paint->right - paint->left);
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        const size_t start = ((size_t)y * paint->width) + (unsigned int)paint->left;
        for (unsigned int x = 0u; (x < width) && (share != 255u); x += 1u)
        {
            paint->row[x] = svg_pixel_scaled(pixels[start + x], share);
        }
        EMBED_CALL(gui_compositor_over, GuiCompositorOverCfg, .target = under + start,
                   .source = (share == 255u) ? (pixels + start) : paint->row, .count = width);
    }
    g_platform_guard->buf_release(pixels, paint->args->owner);
    paint->depth -= 1u;
}

// The shapes of the call painted, with each layer of the run opened at its first shape and closed past its last. A
// layer that begins before the run, or ends past it, belongs to what holds the run and does not open
static unsigned int paint_run(PaintCtx *paint)
{
    const Reddo2dSvgDocument *const document = paint->document;
    const unsigned int first = paint->args->first_shape;
    const unsigned int end = first + paint->args->shapes;
    unsigned int layer = 0u;
    for (unsigned int at = first; at < end; at += 1u)
    {
        while ((paint->depth > 0u) && (at >= (document->layers[paint->stack_layers[paint->depth]].first_shape +
                                              document->layers[paint->stack_layers[paint->depth]].shapes)))
        {
            paint_layer_closed(paint);
        }
        while ((layer < document->layers_count) && (document->layers[layer].first_shape <= at))
        {
            const Reddo2dSvgLayer *const open = &document->layers[layer];
            const unsigned int inside =
                (open->first_shape == at) && (open->shapes != 0u) && ((open->first_shape + open->shapes) <= end);
            const unsigned int answer = inside ? paint_layer_opened(paint, layer) : REDDO2D_READ;
            if (answer != REDDO2D_READ)
            {
                *paint->args->shape_out = at;
                return answer;
            }
            layer += 1u;
        }
        const unsigned int answer = paint_shape(paint, at);
        if (answer != REDDO2D_READ)
        {
            *paint->args->shape_out = at;
            return answer;
        }
    }
    return REDDO2D_READ;
}

// the first layer of the paint put over the raster, each pixel that it covers multiplied by its alpha and back
static void paint_raster_put(PaintCtx *paint)
{
    GuiRaster *const raster = paint->args->raster;
    const embed_u32 *const pixels = paint->stack[0];
    // the part that the paint writes lies inside the raster: its places are not negative
    const unsigned int width = (unsigned int)(paint->right - paint->left);
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        const size_t start = ((size_t)y * raster->width) + (unsigned int)paint->left;
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            paint->row[x] = svg_premultiplied(raster->pixels[start + x]);
        }
        EMBED_CALL(gui_compositor_over, GuiCompositorOverCfg, .target = paint->row, .source = pixels + start,
                   .count = width);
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

unsigned int reddo2d_svg_painted(const Reddo2dSvgPaintCfg *args)
{
    GuiRaster *const raster = args->raster;
    *args->shape_out = args->first_shape;
    const GuiRect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    // the sides of a raster are far inside what an int holds
    PaintCtx paint = {.args = args,
                      .document = args->document_read,
                      .width = raster->width,
                      .height = raster->height,
                      .left = clipped ? ((clip.x > 0) ? clip.x : 0) : 0,
                      .top = clipped ? ((clip.y > 0) ? clip.y : 0) : 0,
                      .right = (int)raster->width,
                      .bottom = (int)raster->height};
    paint.right = (clipped && ((clip.x + clip.width) < paint.right)) ? (clip.x + clip.width) : paint.right;
    paint.bottom = (clipped && ((clip.y + clip.height) < paint.bottom)) ? (clip.y + clip.height) : paint.bottom;
    if ((paint.right <= paint.left) || (paint.bottom <= paint.top) || (args->shapes == 0u))
    {
        return REDDO2D_READ;
    }
    const CellOwner *const owner = args->owner;
    paint.work = g_platform_guard->temporary_buf_alloc(sizeof(PaintWork), owner);
    paint.cover =
        (paint.work != NULL)
            ? g_platform_guard->temporary_buf_alloc((size_t)raster->width * raster->height * sizeof(float), owner)
            : NULL;
    paint.row = (paint.cover != NULL)
                    ? g_platform_guard->temporary_buf_alloc((size_t)raster->width * (sizeof(embed_u32) + 1u), owner)
                    : NULL;
    paint.counts = (paint.row != NULL) ? (unsigned char *)(paint.row + raster->width) : NULL;
    // the first layer is the ground of the paint, and the stack starts at it
    paint.stack[0] = (paint.row != NULL) ? paint_cell_cleared(&paint) : NULL;
    paint.stack_layers[0] = REDDO2D_NONE;
    unsigned int answer = (paint.stack[0] != NULL) ? paint_run(&paint) : REDDO2D_NO_CELL;
    while (paint.depth > 0u)
    {
        if (answer == REDDO2D_READ)
        {
            paint_layer_closed(&paint);
            continue;
        }
        g_platform_guard->buf_release(paint.stack[paint.depth], owner);
        paint.depth -= 1u;
    }
    if (answer == REDDO2D_READ)
    {
        paint_raster_put(&paint);
    }
    void *const cells[4] = {paint.stack[0], paint.row, paint.cover, paint.work};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], owner);
        }
    }
    return answer;
}
