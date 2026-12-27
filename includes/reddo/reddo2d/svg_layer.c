// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_layer.c: the layers of a paint of SVG. A layer is a clear cell of pixels over the stack of the paint, and the
// shapes of its run draw into it (svg_paint.c). When it closes, its filter applies (svg_filter.c), then its clip, then
// its mask, then the clip of its viewport. Then it goes over the layer under it at its opacity.
//
// A clip or a mask is a resource whose run paints apart into a cell of its own, inside the paint of the layer. The
// pixels of the layer then take the alpha of each pixel of a clip, and the luminance or the alpha of a mask. A clip or
// a mask of the resource itself applies to what it gives first. The units of a resource are the units of the element,
// or the box of its shapes for objectBoundingBox. A paint inside another counts its depth, and REDDO2D_SVG_USES bounds
// it
#include "../../base/arith/arith.h"
#include "../../graphics/compositor/compositor.h"
#include "../../platform/platform_pool.h"
#include "svg_paint_internal.h"

// a mask has a box of -10%, -10%, 120% and 120% of what it applies to, where it gives none
#define LAYER_MASK_EDGE -0.1f
#define LAYER_MASK_SIDE 1.2f

static unsigned int layer_clip_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url,
                                       embed_u32 *pixels);
static unsigned int layer_mask_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url,
                                       embed_u32 *pixels);

embed_u32 *svg_layer_cell(const SvgPaint *paint)
{
    const embed_word bytes = (embed_word)paint->width * paint->height * EMBED_SIZEOF(embed_u32);
    embed_u32 *const pixels = g_platform_guard->temporary_buf_alloc(bytes, paint->owner);
    if (pixels != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0, .bytes = bytes);
    }
    return pixels;
}

unsigned int svg_paint_layer_opened(SvgPaint *paint, unsigned int layer)
{
    if (paint->depth == REDDO2D_SVG_LAYERS)
    {
        return REDDO2D_RANGE;
    }
    embed_u32 *const pixels = svg_layer_cell(paint);
    if (pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    paint->depth += 1u;
    paint->stack[paint->depth] = pixels;
    paint->stack_layers[paint->depth] = layer;
    return REDDO2D_READ;
}

void svg_box_clipped(SvgPaint *paint, embed_u32 *pixels, const float *box, VectorTransform to_pixels)
{
    VectorOutline outline = svg_work_outline(paint->work, 0u);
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
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = to_pixels);
    int kept[4] = {0, 0, 0, 0};
    const unsigned int covered = svg_paint_cover_made(paint, &outline, VECTOR_NONZERO, kept);
    // The part that the paint writes lies inside its pixels, and the box of the cover lies inside that part. Thus no
    // place here is negative
    const unsigned int left = (unsigned int)paint->left;
    const unsigned int right = (unsigned int)paint->right;
    const unsigned int width = (covered == 1u) ? (unsigned int)kept[2] : 0u;
    const unsigned int first = (width != 0u) ? (unsigned int)kept[0] : right;
    const unsigned int top = (unsigned int)kept[1];
    const unsigned int bottom = top + (unsigned int)kept[3];
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        embed_u32 *const row = pixels + ((embed_word)y * paint->width);
        if ((width == 0u) || (y < top) || (y >= bottom))
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = row + left, .val = 0,
                       .bytes = (embed_word)(right - left) * EMBED_SIZEOF(embed_u32));
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row + left, .val = 0,
                   .bytes = (embed_word)(first - left) * EMBED_SIZEOF(embed_u32));
        const float *const shares = paint->cover + ((embed_word)(y - top) * width);
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            // a share of the cover is a byte
            row[first + x] = svg_pixel_scaled(row[first + x], (embed_u32)((shares[x] * 255.0f) + 0.5f));
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row + first + width, .val = 0,
                   .bytes = (embed_word)(right - first - width) * EMBED_SIZEOF(embed_u32));
    }
}

// The box of the shapes of `layer` in the units of its element, x, y, width and height into `box`. It is all 0 where
// no shape of the layer has an outline
static void layer_box(SvgPaint *paint, const Reddo2dSvgLayer *layer, float *box)
{
    VectorTransform inverse = SVG_IDENTITY;
    float least[2] = {0.0f, 0.0f};
    float most[2] = {0.0f, 0.0f};
    unsigned int found = 0u;
    const unsigned int whole = svg_inverted(&layer->transform, &inverse);
    for (unsigned int at = layer->first_shape; (whole == 1u) && (at < (layer->first_shape + layer->shapes)); at += 1u)
    {
        const Reddo2dSvgShape *const shape = &paint->document->shapes[at];
        VectorOutline outline = svg_work_outline(paint->work, 0u);
        const SvgOutlineCtx made = {
            .document = paint->document, .shape = shape, .outline = &outline, .pixels = 1.0f, .text = &paint->text};
        (void)svg_outline_made(&made);
        VectorTransform into = SVG_IDENTITY;
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = inverse, .then = shape->transform,
                   .transform_out = &into);
        EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = into);
        float part[4];
        svg_outline_box(&outline, part);
        if (outline.points_count == 0u)
        {
            continue;
        }
        least[0] = (found == 1u) ? arith_min_f32(least[0], part[0]) : part[0];
        least[1] = (found == 1u) ? arith_min_f32(least[1], part[1]) : part[1];
        most[0] = (found == 1u) ? arith_max_f32(most[0], part[0] + part[2]) : (part[0] + part[2]);
        most[1] = (found == 1u) ? arith_max_f32(most[1], part[1] + part[3]) : (part[1] + part[3]);
        found = 1u;
    }
    box[0] = least[0];
    box[1] = least[1];
    box[2] = most[0] - least[0];
    box[3] = most[1] - least[1];
}

// The luminance of a pixel, 0 to 255. The weights of red, green and blue in the luminance of sRGB, in 256ths, sum to
// 256
EMBED_INLINE embed_u32 layer_luminance(embed_u32 pixel)
{
    return ((54u * ((pixel >> 16u) & 0xffu)) + (183u * ((pixel >> 8u) & 0xffu)) + (19u * (pixel & 0xffu)) + 128u) >> 8u;
}

// Each pixel of `pixels` times a share from the pixel of `shares` at its place. The share is the luminance of the pixel
// where `luminance` is 1, else its alpha. The luminance of a pixel of `shares` is its luminance times its alpha, as
// each holds its color times its alpha
static void layer_masked(const SvgPaint *paint, embed_u32 *pixels, const embed_u32 *shares, unsigned int luminance)
{
    // the part that the paint writes lies inside its pixels: its places are not negative
    const unsigned int width = (unsigned int)(paint->right - paint->left);
    const unsigned int lit = (luminance == 1u) ? width : 0u;
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        const embed_word start = ((embed_word)y * paint->width) + (unsigned int)paint->left;
        embed_u32 *const row = pixels + start;
        const embed_u32 *const share = shares + start;
        for (unsigned int x = 0u; x < lit; x += 1u)
        {
            row[x] = svg_pixel_scaled(row[x], layer_luminance(share[x]));
        }
        for (unsigned int x = lit; x < width; x += 1u)
        {
            row[x] = svg_pixel_scaled(row[x], share[x] >> 24u);
        }
    }
}

// Whether the attribute `name` of the element `node` asks for the box of the target, into `in_box`, `first` for none.
// The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a word that units do not hold
static unsigned int layer_units(const Reddo2dXml *xml, unsigned int node, const char *name, unsigned int first,
                                unsigned int *in_box)
{
    return svg_units_read(xml->text, svg_attribute(xml, node, name).value, first, in_box);
}

// the transform that maps the units of a box, 0 to 1 on each side, into the box x, y, width and height
static VectorTransform layer_box_map(const float *box)
{
    return (VectorTransform){.scale_x = box[2], .scale_y = box[3], .move_x = box[0], .move_y = box[1]};
}

// The run of `resource` painted apart through `content` after the units of the target, with its own clip and mask.
// Where `region` is not EMBED_NULL, it clips to that box in the units of the target. Then each pixel of `pixels` takes
// its share of what the run gives. The answer is REDDO2D_READ, REDDO2D_RANGE past REDDO2D_SVG_USES, REDDO2D_NO_CELL, or
// the refusal of a paint inside
static unsigned int layer_resource_applied(const SvgPaint *paint, const SvgTarget *target,
                                           const Reddo2dSvgResource *resource, VectorTransform content,
                                           const float *region, embed_u32 *pixels)
{
    if (paint->nesting >= REDDO2D_SVG_USES)
    {
        return REDDO2D_RANGE;
    }
    SvgPaint inner;
    svg_paint_nested(paint, &inner);
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = target->to_pixels, .then = content,
               .transform_out = &inner.transform);
    inner.first_shape = resource->first_shape;
    inner.end_shape = resource->first_shape + resource->shapes;
    inner.first_layer = resource->first_layer;
    inner.clip = (resource->kind == REDDO2D_SVG_CLIP) ? 1u : 0u;
    inner.stack[0] = svg_layer_cell(&inner);
    if (inner.stack[0] == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const Reddo2dSvgStyle *const style = &resource->style;
    unsigned int answer = svg_paint_run(&inner);
    answer = ((answer == REDDO2D_READ) && (style->clip_path.length != 0u))
                 ? layer_clip_applied(&inner, target, style->clip_path, inner.stack[0])
                 : answer;
    answer = ((answer == REDDO2D_READ) && (resource->kind == REDDO2D_SVG_MASK) && (style->mask.length != 0u))
                 ? layer_mask_applied(&inner, target, style->mask, inner.stack[0])
                 : answer;
    if ((answer == REDDO2D_READ) && (region != EMBED_NULL))
    {
        svg_box_clipped(&inner, inner.stack[0], region, target->to_pixels);
    }
    if (answer == REDDO2D_READ)
    {
        const unsigned int luminance = ((resource->kind == REDDO2D_SVG_MASK) && (style->mask_alpha == 0u)) ? 1u : 0u;
        layer_masked(paint, pixels, inner.stack[0], luminance);
    }
    g_platform_guard->buf_release(inner.stack[0], paint->owner);
    return answer;
}

// The clip that the url names applied to `pixels`. A url that names no clip applies nothing. The answer is the answer
// of the paint of the clip, or REDDO2D_UNKNOWN for a word of its units that SVG does not hold
static unsigned int layer_clip_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url, embed_u32 *pixels)
{
    const Reddo2dSvgDocument *const document = paint->document;
    const unsigned int found = svg_resource_found(document, url, REDDO2D_SVG_CLIP);
    if (found == REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    const Reddo2dSvgResource *const resource = &document->resources[found];
    const Reddo2dXml *const xml = document->xml;
    unsigned int in_box = 0u;
    unsigned int answer = layer_units(xml, resource->node, "clipPathUnits", 0u, &in_box);
    VectorTransform content = SVG_IDENTITY;
    const SvgAttribute transform = svg_attribute(xml, resource->node, "transform");
    answer = ((answer == REDDO2D_READ) && (transform.found == 1u))
                 ? EMBED_CALL(reddo2d_svg_transform, Reddo2dSvgValueCfg, .text = xml->text, .piece = transform.value,
                              .transform_out = &content)
                 : answer;
    if ((answer != REDDO2D_READ) || ((in_box == 1u) && ((target->box[2] <= 0.0f) || (target->box[3] <= 0.0f))))
    {
        // a clip in the units of an empty box clips all
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0,
                   .bytes = (embed_word)paint->width * paint->height * EMBED_SIZEOF(embed_u32));
        return answer;
    }
    // the transform of the clip goes outside the units of its box
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = content,
               .then = (in_box == 1u) ? layer_box_map(target->box) : SVG_IDENTITY, .transform_out = &content);
    return layer_resource_applied(paint, target, resource, content, EMBED_NULL, pixels);
}

// The length `name` of the element `node` into `length`, of `reference` for a %, or `first` where the element gives
// none. The answer is the answer of the read
static unsigned int layer_length(const Reddo2dSvgResource *resource, const Reddo2dXml *xml, const char *name,
                                 float reference, float first, float *length)
{
    const Reddo2dXmlPiece value = svg_trimmed(xml->text, svg_attribute(xml, resource->node, name).value);
    *length = first;
    return (value.length != 0u)
               ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = xml->text, .piece = value,
                            .reference = reference, .font_size = resource->style.font_size, .length_out = length)
               : REDDO2D_READ;
}

// The mask that the url names applied to `pixels`, inside its box. A url that names no mask applies nothing. The answer
// is the answer of the paint of the mask, or the refusal of a value of its box or its units
static unsigned int layer_mask_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url, embed_u32 *pixels)
{
    const Reddo2dSvgDocument *const document = paint->document;
    const unsigned int found = svg_resource_found(document, url, REDDO2D_SVG_MASK);
    if (found == REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    const Reddo2dSvgResource *const resource = &document->resources[found];
    const Reddo2dXml *const xml = document->xml;
    unsigned int in_box = 1u;
    unsigned int content_in_box = 0u;
    unsigned int answer = layer_units(xml, resource->node, "maskUnits", 1u, &in_box);
    answer =
        (answer == REDDO2D_READ) ? layer_units(xml, resource->node, "maskContentUnits", 0u, &content_in_box) : answer;
    const float across = (in_box == 1u) ? 1.0f : target->viewport_width;
    const float down = (in_box == 1u) ? 1.0f : target->viewport_height;
    float region[4];
    answer = (answer == REDDO2D_READ) ? layer_length(resource, xml, "x", across, LAYER_MASK_EDGE * across, &region[0])
                                      : answer;
    answer =
        (answer == REDDO2D_READ) ? layer_length(resource, xml, "y", down, LAYER_MASK_EDGE * down, &region[1]) : answer;
    answer = (answer == REDDO2D_READ)
                 ? layer_length(resource, xml, "width", across, LAYER_MASK_SIDE * across, &region[2])
                 : answer;
    answer = (answer == REDDO2D_READ) ? layer_length(resource, xml, "height", down, LAYER_MASK_SIDE * down, &region[3])
                                      : answer;
    const unsigned int empty = (target->box[2] <= 0.0f) || (target->box[3] <= 0.0f);
    if ((answer != REDDO2D_READ) || ((empty == 1u) && ((in_box == 1u) || (content_in_box == 1u))))
    {
        // a mask in the units of an empty box hides all
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels, .val = 0,
                   .bytes = (embed_word)paint->width * paint->height * EMBED_SIZEOF(embed_u32));
        return answer;
    }
    const float *const box = target->box;
    if (in_box == 1u)
    {
        region[0] = box[0] + (region[0] * box[2]);
        region[1] = box[1] + (region[1] * box[3]);
        region[2] *= box[2];
        region[3] *= box[3];
    }
    const VectorTransform content = (content_in_box == 1u) ? layer_box_map(box) : SVG_IDENTITY;
    return layer_resource_applied(paint, target, resource, content, region, pixels);
}

void svg_layer_over(const SvgPaint *paint, const embed_u32 *pixels, embed_u32 *under, embed_u32 share)
{
    // the part that the paint writes lies inside its pixels: its places are not negative
    const unsigned int width = (unsigned int)(paint->right - paint->left);
    for (unsigned int y = (unsigned int)paint->top; y < (unsigned int)paint->bottom; y += 1u)
    {
        const embed_word start = ((embed_word)y * paint->width) + (unsigned int)paint->left;
        // a layer at its whole opacity goes over with no copy
        const unsigned int scaled = (share != 255u) ? width : 0u;
        for (unsigned int x = 0u; x < scaled; x += 1u)
        {
            paint->row[x] = svg_pixel_scaled(pixels[start + x], share);
        }
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = under + start,
                   .source = (share == 255u) ? (pixels + start) : paint->row, .count = width);
    }
}

unsigned int svg_paint_layer_closed(SvgPaint *paint)
{
    const Reddo2dSvgLayer *const layer = &paint->document->layers[paint->stack_layers[paint->depth]];
    embed_u32 *const pixels = paint->stack[paint->depth];
    embed_u32 *const under = paint->stack[paint->depth - 1u];
    unsigned int answer = REDDO2D_READ;
    if ((layer->filter.length != 0u) || (layer->clip_path.length != 0u) || (layer->mask.length != 0u))
    {
        SvgTarget target = {.viewport_width = layer->viewport_width, .viewport_height = layer->viewport_height};
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = paint->transform, .then = layer->transform,
                   .transform_out = &target.to_pixels);
        layer_box(paint, layer, target.box);
        answer = (layer->filter.length != 0u) ? svg_filter_applied(paint, &target, layer->filter, pixels) : answer;
        answer = ((answer == REDDO2D_READ) && (layer->clip_path.length != 0u))
                     ? layer_clip_applied(paint, &target, layer->clip_path, pixels)
                     : answer;
        answer = ((answer == REDDO2D_READ) && (layer->mask.length != 0u))
                     ? layer_mask_applied(paint, &target, layer->mask, pixels)
                     : answer;
    }
    if ((answer == REDDO2D_READ) && (layer->clips == 1u))
    {
        VectorTransform to_pixels = SVG_IDENTITY;
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = paint->transform, .then = layer->box_transform,
                   .transform_out = &to_pixels);
        svg_box_clipped(paint, pixels, layer->box, to_pixels);
    }
    if (answer == REDDO2D_READ)
    {
        // an opacity from 0 to 1 is a byte from 0 to 255
        svg_layer_over(paint, pixels, under,
                       (embed_u32)((arith_min_f32(arith_max_f32(layer->opacity, 0.0f), 1.0f) * 255.0f) + 0.5f));
    }
    paint->refused_shape = (answer == REDDO2D_READ) ? paint->refused_shape : layer->first_shape;
    g_platform_guard->buf_release(pixels, paint->owner);
    paint->depth -= 1u;
    return answer;
}
