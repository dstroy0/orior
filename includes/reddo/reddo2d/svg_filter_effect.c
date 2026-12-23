// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_effect.c: the primitives of a filter of SVG that work on one input.
//
// The primitive feGaussianBlur blurs through the compositor, with a sigma across and a sigma down. The primitive
// feOffset moves its input, and a part of a pixel mixes the four pixels round the place. The primitive feFlood fills
// with its color. The primitive feColorMatrix multiplies the colors without their alpha by a matrix of 4 by 5. The
// primitive feDropShadow blurs and moves the alpha of its input in its color, under the input.
//
// A length of a primitive is in the units of its primitiveUnits, and the transform of the filter takes it to pixels.
// A sigma below 0 changes nothing, as a sigma of 0 does
#include "../../arith/arith.h"
#include "../../compositor/compositor.h"
#include "../../platform/platform_pool.h"
#include "svg_filter_internal.h"

// a place moves past the region by no more than its side and one
#define EFFECT_PAST 1.0f

// the pixel x, y of `pixels` of the region, clear past its edges
EMBED_INLINE embed_u32 effect_pixel(const SvgFilter *filter, const embed_u32 *pixels, int x, int y)
{
    const int inside = (x >= 0) && (y >= 0) && (x < (int)filter->width) && (y < (int)filter->height);
    // a place inside the region is not negative
    return inside ? pixels[((size_t)(unsigned int)y * filter->width) + (unsigned int)x] : 0u;
}

// The pixels of a moved row whose places can lie past an edge, into `row`. `span` holds the first column, the one after
// the last, the whole step across, and the row of `from` under this one. `shares` holds the shares across and down
static void effect_moved_edge(const SvgFilter *filter, const embed_u32 *from, embed_u32 *row, const int *span,
                              const embed_u32 *shares)
{
    const int near_y = span[3];
    for (int x = span[0]; x < span[1]; x += 1)
    {
        const int near_x = x - span[2];
        const embed_u32 upper = svg_pixels_mixed(effect_pixel(filter, from, near_x, near_y),
                                                 effect_pixel(filter, from, near_x - 1, near_y), shares[0]);
        const embed_u32 lower = svg_pixels_mixed(effect_pixel(filter, from, near_x, near_y - 1),
                                                 effect_pixel(filter, from, near_x - 1, near_y - 1), shares[0]);
        row[x] = svg_pixels_mixed(upper, lower, shares[1]);
    }
}

// The pixels of `from` moved `across` and `down` pixels into `to`. A pixel at a place between pixels mixes the four
// round it by their shares
static void effect_moved(const SvgFilter *filter, const embed_u32 *from, embed_u32 *to, float across, float down)
{
    const float reach_x = (float)filter->width + EFFECT_PAST;
    const float reach_y = (float)filter->height + EFFECT_PAST;
    const float move_x = arith_min_f32(arith_max_f32(across, -reach_x), reach_x);
    const float move_y = arith_min_f32(arith_max_f32(down, -reach_y), reach_y);
    const float left = arith_floor_f32(move_x);
    const float top = arith_floor_f32(move_y);
    // a part of a pixel is a share from 0 to 256, and the move lies inside twice the region
    const embed_u32 share_x = (embed_u32)(((move_x - left) * 256.0f) + 0.5f);
    const embed_u32 share_y = (embed_u32)(((move_y - top) * 256.0f) + 0.5f);
    const int whole_x = (int)left;
    const int whole_y = (int)top;
    // the columns whose two pixels both lie inside the region need no test of an edge
    const int width = (int)filter->width;
    const int past_left = (whole_x >= 0) ? (whole_x + 1) : 0;
    const int inner_from = (past_left < width) ? past_left : width;
    const int past_right = (whole_x < 0) ? (whole_x + width) : width;
    const int inner_to = (past_right > inner_from) ? past_right : inner_from;
    for (int y = 0; y < (int)filter->height; y += 1)
    {
        const int near_y = y - whole_y;
        const int rows_inside = (near_y >= 1) && (near_y < (int)filter->height);
        // a row of the region is not negative
        embed_u32 *const row = to + ((size_t)(unsigned int)y * filter->width);
        const int first = rows_inside ? inner_from : width;
        const int end = rows_inside ? inner_to : width;
        effect_moved_edge(filter, from, row, (const int[4]){0, first, whole_x, near_y}, (const embed_u32[2]){share_x, share_y});
        effect_moved_edge(filter, from, row, (const int[4]){end, width, whole_x, near_y}, (const embed_u32[2]){share_x, share_y});
        if (first >= end)
        {
            continue;
        }
        // each place of the two rows here lies inside the region
        const embed_u32 *const near = from + ((size_t)(unsigned int)near_y * filter->width);
        const embed_u32 *const above = near - filter->width;
        for (int x = first; x < end; x += 1)
        {
            const int near_x = x - whole_x;
            const embed_u32 upper = svg_pixels_mixed(near[near_x], near[near_x - 1], share_x);
            const embed_u32 lower = svg_pixels_mixed(above[near_x], above[near_x - 1], share_x);
            row[x] = svg_pixels_mixed(upper, lower, share_y);
        }
    }
}

// The pixels blurred in place by the sigmas across and down, in the units of the primitives, with the plane `work` as
// the work. The answer is REDDO2D_READ, or REDDO2D_RANGE past the widest box of the compositor
static unsigned int effect_blurred(const SvgFilter *filter, embed_u32 *pixels, const float *sigmas, embed_u32 *work)
{
    const VectorTransform *const units = &filter->units;
    const float across = sigmas[0] * arith_hypot_f32(units->scale_x, units->skew_y);
    const float down = sigmas[1] * arith_hypot_f32(units->skew_x, units->scale_y);
    if ((sigmas[0] < 0.0f) || (sigmas[1] < 0.0f) || ((across <= 0.0f) && (down <= 0.0f)))
    {
        return REDDO2D_READ;
    }
    const int blurred = EMBED_CALL(compositor_blur, CompositorBlurCfg, .pixels = pixels, .width = filter->width,
                                   .height = filter->height, .stride = filter->width, .work = work,
                                   .work_bytes = filter->plane_bytes, .sigma = across, .sigma_down = down, .apart = 1u);
    return (blurred == 1) ? REDDO2D_READ : REDDO2D_RANGE;
}

// The sigmas of the attribute stdDeviation of the primitive, one number for both, into `sigmas`. The answer is the
// answer of the read
static unsigned int effect_sigmas(const SvgPrimitive *primitive, float *sigmas)
{
    unsigned int count = 0u;
    const unsigned int answer = svg_primitive_numbers(primitive, "stdDeviation", sigmas, 2u, &count);
    sigmas[1] = (count == 1u) ? sigmas[0] : sigmas[1];
    return answer;
}

// The move of the attributes dx and dy of the primitive, `first` for each where it gives none, in pixels into `move`.
// The answer is the answer of the read
static unsigned int effect_move_read(const SvgPrimitive *primitive, float first, float *move)
{
    float along[2] = {first, first};
    unsigned int count = 0u;
    unsigned int answer = svg_primitive_numbers(primitive, "dx", &along[0], 1u, &count);
    answer = (answer == REDDO2D_READ) ? svg_primitive_numbers(primitive, "dy", &along[1], 1u, &count) : answer;
    const VectorTransform *const units = &primitive->filter->units;
    move[0] = (units->scale_x * along[0]) + (units->skew_x * along[1]);
    move[1] = (units->skew_y * along[0]) + (units->scale_y * along[1]);
    return answer;
}

// the flood color of the style at its flood opacity, multiplied by its alpha, in the colors of the primitive
static embed_u32 effect_flood_color(const SvgPrimitive *primitive)
{
    const Reddo2dSvgStyle *const style = primitive->style;
    const embed_u32 color =
        (style->flood_color.kind == REDDO2D_SVG_PAINT_CURRENT) ? style->color : style->flood_color.color;
    const float opacity = arith_min_f32(arith_max_f32(style->flood_opacity, 0.0f), 1.0f);
    // the alpha of the color is a byte, and the opacity lies from 0 to 1
    const embed_u32 alpha = (embed_u32)(((float)(color >> 24u) * opacity) + 0.5f);
    embed_u32 made = svg_premultiplied((color & 0x00ffffffu) | (alpha << 24u));
    if (primitive->linear == 1u)
    {
        svg_filter_colors_moved(&made, &made, 1u, 1u);
    }
    return made;
}

unsigned int svg_filter_blurred(const SvgPrimitive *primitive)
{
    SvgFilter *const filter = primitive->filter;
    embed_u32 *const work = svg_filter_plane(filter);
    if (work == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the result can be the plane of the input
    if (primitive->out != primitive->in)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = primitive->out, .src = primitive->in,
                   .bytes = svg_filter_pixels(filter) * sizeof(embed_u32));
    }
    float sigmas[2] = {0.0f, 0.0f};
    unsigned int answer = effect_sigmas(primitive, sigmas);
    answer = (answer == REDDO2D_READ) ? effect_blurred(filter, primitive->out, sigmas, work) : answer;
    svg_filter_plane_left(filter, work);
    return answer;
}

unsigned int svg_filter_moved(const SvgPrimitive *primitive)
{
    float move[2];
    const unsigned int answer = effect_move_read(primitive, 0.0f, move);
    if (answer == REDDO2D_READ)
    {
        effect_moved(primitive->filter, primitive->in, primitive->out, move[0], move[1]);
    }
    return answer;
}

unsigned int svg_filter_flooded(const SvgPrimitive *primitive)
{
    const embed_u32 color = effect_flood_color(primitive);
    const size_t count = svg_filter_pixels(primitive->filter);
    for (size_t at = 0u; at < count; at += 1u)
    {
        primitive->out[at] = color;
    }
    return REDDO2D_READ;
}

// The matrix of the primitive, 4 rows of 5, from its type and its values, into `matrix`. The answer is REDDO2D_READ,
// or REDDO2D_UNKNOWN for a type that SVG does not hold. It is REDDO2D_WORD_COUNT for a wrong count of values, or the
// answer of the read
static unsigned int effect_matrix_read(const SvgPrimitive *primitive, float *matrix)
{
    const Reddo2dXml *const xml = primitive->filter->paint->document->xml;
    const Reddo2dXmlPiece type = svg_trimmed(xml->text, svg_attribute(xml, primitive->node, "type").value);
    float values[20];
    unsigned int count = 0u;
    const unsigned int answer = svg_primitive_numbers(primitive, "values", values, 20u, &count);
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        matrix[at] = ((at % 6u) == 0u) ? 1.0f : 0.0f;
    }
    if ((answer != REDDO2D_READ) || (type.length == 0u) || svg_is(xml->text, type, "matrix"))
    {
        const unsigned int whole = (count == 0u) || (count == 20u);
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (count == 20u) && (at < 20u); at += 1u)
        {
            matrix[at] = values[at];
        }
        return (answer != REDDO2D_READ) ? answer : ((whole == 1u) ? REDDO2D_READ : REDDO2D_WORD_COUNT);
    }
    if (svg_is(xml->text, type, "luminanceToAlpha"))
    {
        static const float s_luminance[20] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,    0.0f,    0.0f,    0.0f, 0.0f,
                                              0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2125f, 0.7154f, 0.0721f, 0.0f, 0.0f};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = matrix, .src = s_luminance, .bytes = sizeof(s_luminance));
        return (count == 0u) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    }
    const int saturate = svg_is(xml->text, type, "saturate");
    const int turn = svg_is(xml->text, type, "hueRotate");
    if ((!saturate && !turn) || (count > 1u))
    {
        return (!saturate && !turn) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT;
    }
    // the weights of red, green and blue in the light of a color, as SVG gives the two matrices
    if (saturate)
    {
        const float share = (count == 1u) ? values[0] : 1.0f;
        const float rows[9] = {0.213f + (0.787f * share), 0.715f - (0.715f * share), 0.072f - (0.072f * share),
                               0.213f - (0.213f * share), 0.715f + (0.285f * share), 0.072f - (0.072f * share),
                               0.213f - (0.213f * share), 0.715f - (0.715f * share), 0.072f + (0.928f * share)};
        for (unsigned int at = 0u; at < 9u; at += 1u)
        {
            matrix[((at / 3u) * 5u) + (at % 3u)] = rows[at];
        }
        return REDDO2D_READ;
    }
    const float angle = ((count == 1u) ? values[0] : 0.0f) * 3.14159265358979f / 180.0f;
    const float cosine = arith_cos_f32(angle);
    const float sine = arith_sin_f32(angle);
    const float rows[9] = {0.213f + (cosine * 0.787f) - (sine * 0.213f), 0.715f - (cosine * 0.715f) - (sine * 0.715f),
                           0.072f - (cosine * 0.072f) + (sine * 0.928f), 0.213f - (cosine * 0.213f) + (sine * 0.143f),
                           0.715f + (cosine * 0.285f) + (sine * 0.140f), 0.072f - (cosine * 0.072f) - (sine * 0.283f),
                           0.213f - (cosine * 0.213f) - (sine * 0.787f), 0.715f - (cosine * 0.715f) + (sine * 0.715f),
                           0.072f + (cosine * 0.928f) + (sine * 0.072f)};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        matrix[((at / 3u) * 5u) + (at % 3u)] = rows[at];
    }
    return REDDO2D_READ;
}

unsigned int svg_filter_matrixed(const SvgPrimitive *primitive)
{
    float matrix[20];
    const unsigned int answer = effect_matrix_read(primitive, matrix);
    const size_t count = svg_filter_pixels(primitive->filter);
    for (size_t at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const embed_u32 pixel = primitive->in[at];
        const float alpha = (float)(pixel >> 24u) / 255.0f;
        // the colors without their alpha, from 0 to 1: red, green, blue, and the alpha
        float bare[4] = {0.0f, 0.0f, 0.0f, alpha};
        for (unsigned int channel = 0u; (alpha > 0.0f) && (channel < 3u); channel += 1u)
        {
            const float color = (float)((pixel >> (16u - (8u * channel))) & 0xffu) / 255.0f;
            bare[channel] = arith_min_f32(color / alpha, 1.0f);
        }
        float made[4];
        for (unsigned int row = 0u; row < 4u; row += 1u)
        {
            const float *const weights = &matrix[row * 5u];
            const float sum = (weights[0] * bare[0]) + (weights[1] * bare[1]) + (weights[2] * bare[2]) +
                              (weights[3] * bare[3]) + weights[4];
            made[row] = arith_min_f32(arith_max_f32(sum, 0.0f), 1.0f);
        }
        // each channel of the result is a byte, multiplied by the alpha
        embed_u32 result = (embed_u32)((made[3] * 255.0f) + 0.5f) << 24u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            result |= (embed_u32)((made[channel] * made[3] * 255.0f) + 0.5f) << (16u - (8u * channel));
        }
        primitive->out[at] = result;
    }
    return answer;
}

unsigned int svg_filter_shadowed(const SvgPrimitive *primitive)
{
    SvgFilter *const filter = primitive->filter;
    float sigmas[2] = {2.0f, 2.0f};
    float move[2];
    unsigned int answer = effect_sigmas(primitive, sigmas);
    answer = (answer == REDDO2D_READ) ? effect_move_read(primitive, 2.0f, move) : answer;
    embed_u32 *const shade = (answer == REDDO2D_READ) ? svg_filter_plane(filter) : NULL;
    if (shade == NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    const embed_u32 color = effect_flood_color(primitive);
    const size_t count = svg_filter_pixels(filter);
    for (size_t at = 0u; at < count; at += 1u)
    {
        shade[at] = svg_pixel_scaled(color, primitive->in[at] >> 24u);
    }
    // the result has no pixels before the move of the shadow, and its plane is the work of the blur
    answer = effect_blurred(filter, shade, sigmas, primitive->out);
    if (answer == REDDO2D_READ)
    {
        effect_moved(filter, shade, primitive->out, move[0], move[1]);
        // the count of the pixels of a region is far inside the range of the count of a blend
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = primitive->out, .source = primitive->in,
                   .count = (embed_u32)count);
    }
    svg_filter_plane_left(filter, shade);
    return answer;
}
