// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_blend.c: the primitives of a filter of SVG that work on two inputs, `in` over `in2`.
//
// The primitive feComposite puts them together by an operator of Porter and Duff, by lighter, or by arithmetic. The
// primitive feBlend mixes them by a blend mode of the compositing of the W3C (blend_mode.c). Each mode mixes the colors
// without their alpha where both pixels have alpha. It keeps each pixel where the other has none
#include "../../base/arith/arith.h"
#include "../../graphics/compositor/compositor.h"
#include "blend_mode.h"
#include "svg_filter_internal.h"

// the operators of feComposite
#define BLEND_OVER 0u
#define BLEND_IN 1u
#define BLEND_OUT 2u
#define BLEND_ATOP 3u
#define BLEND_XOR 4u
#define BLEND_LIGHTER 5u
#define BLEND_ARITHMETIC 6u

// a word of an attribute and its code
typedef struct
{
    const char *word;
    unsigned int code;
} BlendWord;

#define BLEND_OPERATORS 7u
static const BlendWord s_operators[BLEND_OPERATORS] = {
    {"arithmetic", BLEND_ARITHMETIC},
    {"atop", BLEND_ATOP},
    {"in", BLEND_IN},
    {"lighter", BLEND_LIGHTER},
    {"out", BLEND_OUT},
    {"over", BLEND_OVER},
    {"xor", BLEND_XOR},
};

#define BLEND_WORDS 16u
static const BlendWord s_modes[BLEND_WORDS] = {
    {"color", REDDO2D_BLEND_COLOR},           {"color-burn", REDDO2D_BLEND_BURN},
    {"color-dodge", REDDO2D_BLEND_DODGE},     {"darken", REDDO2D_BLEND_DARKEN},
    {"difference", REDDO2D_BLEND_DIFFERENCE}, {"exclusion", REDDO2D_BLEND_EXCLUSION},
    {"hard-light", REDDO2D_BLEND_HARD},       {"hue", REDDO2D_BLEND_HUE},
    {"lighten", REDDO2D_BLEND_LIGHTEN},       {"luminosity", REDDO2D_BLEND_LUMINOSITY},
    {"multiply", REDDO2D_BLEND_MULTIPLY},     {"normal", REDDO2D_BLEND_NORMAL},
    {"overlay", REDDO2D_BLEND_OVERLAY},       {"saturation", REDDO2D_BLEND_SATURATION},
    {"screen", REDDO2D_BLEND_SCREEN},         {"soft-light", REDDO2D_BLEND_SOFT},
};

// The code of the attribute `name` of the primitive among the `count` words of `words`, by a binary search, into
// `code`. `first` is the code where the primitive gives none. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
static unsigned int blend_word_read(const SvgPrimitive *primitive, const char *name, const BlendWord *words,
                                    unsigned int count, unsigned int first, unsigned int *code)
{
    const Reddo2dXml *const xml = primitive->filter->paint->document->xml;
    const Reddo2dXmlPiece value = svg_trimmed(xml->text, svg_attribute(xml, primitive->node, name).value);
    *code = first;
    unsigned int low = 0u;
    unsigned int high = count;
    while ((value.length != 0u) && (low < high))
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = svg_order(words[middle].word, xml->text, value);
        if (order == 0)
        {
            *code = words[middle].code;
            return REDDO2D_READ;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return (value.length == 0u) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The sum of two pixels on each channel, at 255 at most, in two lanes of 16 bits at once. A lane that passes 255 sets
// its bit 8, and that bit fills the lane
EMBED_INLINE embed_u32 blend_added(embed_u32 first, embed_u32 second)
{
    embed_u32 red_blue = (first & 0x00ff00ffu) + (second & 0x00ff00ffu);
    embed_u32 alpha_green = ((first >> 8u) & 0x00ff00ffu) + ((second >> 8u) & 0x00ff00ffu);
    red_blue |= ((red_blue >> 8u) & 0x00010001u) * 0xffu;
    alpha_green |= ((alpha_green >> 8u) & 0x00010001u) * 0xffu;
    return (red_blue & 0x00ff00ffu) | ((alpha_green & 0x00ff00ffu) << 8u);
}

// the pixel of the operator `code` of Porter and Duff for the pixel `top` over the pixel `bottom`
EMBED_INLINE embed_u32 blend_operated(unsigned int code, embed_u32 top, embed_u32 bottom)
{
    const embed_u32 top_alpha = top >> 24u;
    const embed_u32 bottom_alpha = bottom >> 24u;
    switch (code)
    {
    case BLEND_IN:
        return svg_pixel_scaled(top, bottom_alpha);
    case BLEND_OUT:
        return svg_pixel_scaled(top, 255u - bottom_alpha);
    case BLEND_ATOP:
        return blend_added(svg_pixel_scaled(top, bottom_alpha), svg_pixel_scaled(bottom, 255u - top_alpha));
    case BLEND_XOR:
        return blend_added(svg_pixel_scaled(top, 255u - bottom_alpha), svg_pixel_scaled(bottom, 255u - top_alpha));
    default:
        return blend_added(top, bottom);
    }
}

unsigned int svg_filter_composited(const SvgPrimitive *primitive)
{
    unsigned int code = BLEND_OVER;
    unsigned int answer = blend_word_read(primitive, "operator", s_operators, BLEND_OPERATORS, BLEND_OVER, &code);
    // the numbers k1, k2, k3 and k4 of arithmetic, 0 where the primitive gives none
    float weights[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    static const char *const s_weights[4] = {"k1", "k2", "k3", "k4"};
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (code == BLEND_ARITHMETIC) && (at < 4u); at += 1u)
    {
        unsigned int count = 0u;
        answer = svg_primitive_numbers(primitive, s_weights[at], &weights[at], 1u, &count);
    }
    const embed_word count = svg_filter_pixels(primitive->filter);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (code == BLEND_OVER)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = primitive->out, .src = primitive->in2,
                   .bytes = count * EMBED_SIZEOF(embed_u32));
        // the count of the pixels of a region is far inside the range of the count of a blend
        EMBED_CALL(compositor_over, CompositorOverCfg, .target = primitive->out, .source = primitive->in,
                   .count = (embed_u32)count);
        return REDDO2D_READ;
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_u32 top = primitive->in[at];
        const embed_u32 bottom = primitive->in2[at];
        if (code != BLEND_ARITHMETIC)
        {
            primitive->out[at] = blend_operated(code, top, bottom);
            continue;
        }
        float made[4];
        for (unsigned int channel = 0u; channel < 4u; channel += 1u)
        {
            const float first = (float)((top >> (channel * 8u)) & 0xffu) / 255.0f;
            const float second = (float)((bottom >> (channel * 8u)) & 0xffu) / 255.0f;
            const float sum = (weights[0] * first * second) + (weights[1] * first) + (weights[2] * second) + weights[3];
            made[channel] = arith_min_f32(arith_max_f32(sum, 0.0f), 1.0f);
        }
        // a color passes no alpha, as each holds its color times its alpha
        embed_u32 result = (embed_u32)((made[3] * 255.0f) + 0.5f) << 24u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            result |= (embed_u32)((arith_min_f32(made[channel], made[3]) * 255.0f) + 0.5f) << (channel * 8u);
        }
        primitive->out[at] = result;
    }
    return REDDO2D_READ;
}

unsigned int svg_filter_blended(const SvgPrimitive *primitive)
{
    unsigned int mode = REDDO2D_BLEND_NORMAL;
    const unsigned int answer = blend_word_read(primitive, "mode", s_modes, BLEND_WORDS, REDDO2D_BLEND_NORMAL, &mode);
    const embed_word count = svg_filter_pixels(primitive->filter);
    for (embed_word at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const embed_u32 top = primitive->in[at];
        const embed_u32 bottom = primitive->in2[at];
        const float over_alpha = (float)(top >> 24u) / 255.0f;
        const float under_alpha = (float)(bottom >> 24u) / 255.0f;
        // the colors without their alpha, red, green and blue, and the colors with it
        float over[3] = {0.0f, 0.0f, 0.0f};
        float under[3] = {0.0f, 0.0f, 0.0f};
        float over_whole[3];
        float under_whole[3];
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            const unsigned int shift = 16u - (8u * channel);
            over_whole[channel] = (float)((top >> shift) & 0xffu) / 255.0f;
            under_whole[channel] = (float)((bottom >> shift) & 0xffu) / 255.0f;
            over[channel] = (over_alpha > 0.0f) ? arith_min_f32(over_whole[channel] / over_alpha, 1.0f) : 0.0f;
            under[channel] = (under_alpha > 0.0f) ? arith_min_f32(under_whole[channel] / under_alpha, 1.0f) : 0.0f;
        }
        float mixed[3];
        EMBED_CALL(reddo2d_blend.mixed, Reddo2dBlendCfg, .mode = mode, .under = under, .over = over, .made = mixed);
        const float alpha = over_alpha + under_alpha - (over_alpha * under_alpha);
        // each channel of the result is a byte, and a color passes no alpha
        embed_u32 result = (embed_u32)((alpha * 255.0f) + 0.5f) << 24u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            const float color = (over_whole[channel] * (1.0f - under_alpha)) +
                                (under_whole[channel] * (1.0f - over_alpha)) +
                                (over_alpha * under_alpha * arith_min_f32(arith_max_f32(mixed[channel], 0.0f), 1.0f));
            result |= (embed_u32)((arith_min_f32(color, alpha) * 255.0f) + 0.5f) << (16u - (8u * channel));
        }
        primitive->out[at] = result;
    }
    return answer;
}
