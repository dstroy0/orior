// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_blend.c: the primitives of a filter of SVG that work on two inputs, `in` over `in2`.
//
// The primitive feComposite puts them together by an operator of Porter and Duff, by lighter, or by arithmetic. The
// primitive feBlend mixes them by a blend mode of the compositing of the W3C. Each mode mixes the colors without their
// alpha where both pixels have alpha. It keeps each pixel where the other has none
#include "../../arith/arith.h"
#include "../../compositor/compositor.h"
#include "svg_filter_internal.h"

// the operators of feComposite
#define BLEND_OVER 0u
#define BLEND_IN 1u
#define BLEND_OUT 2u
#define BLEND_ATOP 3u
#define BLEND_XOR 4u
#define BLEND_LIGHTER 5u
#define BLEND_ARITHMETIC 6u

// the blend modes of feBlend, in the order of the compositing of the W3C
#define BLEND_NORMAL 0u
#define BLEND_MULTIPLY 1u
#define BLEND_SCREEN 2u
#define BLEND_OVERLAY 3u
#define BLEND_DARKEN 4u
#define BLEND_LIGHTEN 5u
#define BLEND_DODGE 6u
#define BLEND_BURN 7u
#define BLEND_HARD 8u
#define BLEND_SOFT 9u
#define BLEND_DIFFERENCE 10u
#define BLEND_EXCLUSION 11u
#define BLEND_HUE 12u
#define BLEND_SATURATION 13u
#define BLEND_COLOR 14u
#define BLEND_LUMINOSITY 15u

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

#define BLEND_MODES 16u
static const BlendWord s_modes[BLEND_MODES] = {
    {"color", BLEND_COLOR},           {"color-burn", BLEND_BURN},
    {"color-dodge", BLEND_DODGE},     {"darken", BLEND_DARKEN},
    {"difference", BLEND_DIFFERENCE}, {"exclusion", BLEND_EXCLUSION},
    {"hard-light", BLEND_HARD},       {"hue", BLEND_HUE},
    {"lighten", BLEND_LIGHTEN},       {"luminosity", BLEND_LUMINOSITY},
    {"multiply", BLEND_MULTIPLY},     {"normal", BLEND_NORMAL},
    {"overlay", BLEND_OVERLAY},       {"saturation", BLEND_SATURATION},
    {"screen", BLEND_SCREEN},         {"soft-light", BLEND_SOFT},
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
    const size_t count = svg_filter_pixels(primitive->filter);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (code == BLEND_OVER)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = primitive->out, .src = primitive->in2,
                   .bytes = count * sizeof(embed_u32));
        // the count of the pixels of a region is far inside the range of the count of a blend
        EMBED_CALL(gui_compositor_over, GuiCompositorOverCfg, .target = primitive->out, .source = primitive->in,
                   .count = (embed_u32)count);
        return REDDO2D_READ;
    }
    for (size_t at = 0u; at < count; at += 1u)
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

// the light of a color, red, green and blue, as the compositing of the W3C weighs it
EMBED_INLINE float blend_light(const float *color)
{
    return (0.3f * color[0]) + (0.59f * color[1]) + (0.11f * color[2]);
}

// the color moved to the light `light`, with each channel brought back inside 0 to 1 round its light
static void blend_light_set(float *color, float light)
{
    const float step = light - blend_light(color);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] += step;
    }
    const float own = blend_light(color);
    const float least = arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
    const float most = arith_max_f32(arith_max_f32(color[0], color[1]), color[2]);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] = (least < 0.0f) ? (own + (((color[at] - own) * own) / (own - least))) : color[at];
        color[at] = (most > 1.0f) ? (own + (((color[at] - own) * (1.0f - own)) / (most - own))) : color[at];
    }
}

// the color with the saturation `saturation`: its least channel 0, its most `saturation`, and its middle in step
static void blend_saturation_set(float *color, float saturation)
{
    const float least = arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
    const float most = arith_max_f32(arith_max_f32(color[0], color[1]), color[2]);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] = (most > least) ? (((color[at] - least) * saturation) / (most - least)) : 0.0f;
    }
}

// the saturation of a color: its most channel less its least
EMBED_INLINE float blend_saturation(const float *color)
{
    return arith_max_f32(arith_max_f32(color[0], color[1]), color[2]) -
           arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
}

// the mix of one channel of a mode that mixes each channel alone, `under` the backdrop and `over` the source
static float blend_channel(unsigned int mode, float under, float over)
{
    const float doubled = 2.0f * over;
    const float hard = (over <= 0.5f) ? (under * doubled) : (under + (doubled - 1.0f) - (under * (doubled - 1.0f)));
    const float dark = (under <= 0.25f) ? ((((16.0f * under) - 12.0f) * under) + 4.0f) * under : arith_root_f32(under);
    switch (mode)
    {
    case BLEND_MULTIPLY:
        return under * over;
    case BLEND_SCREEN:
        return under + over - (under * over);
    case BLEND_OVERLAY:
        return (under <= 0.5f) ? (over * 2.0f * under)
                               : (over + ((2.0f * under) - 1.0f) - (over * ((2.0f * under) - 1.0f)));
    case BLEND_DARKEN:
        return arith_min_f32(under, over);
    case BLEND_LIGHTEN:
        return arith_max_f32(under, over);
    case BLEND_DODGE:
        return (under <= 0.0f) ? 0.0f : ((over >= 1.0f) ? 1.0f : arith_min_f32(1.0f, under / (1.0f - over)));
    case BLEND_BURN:
        return (under >= 1.0f) ? 1.0f : ((over <= 0.0f) ? 0.0f : (1.0f - arith_min_f32(1.0f, (1.0f - under) / over)));
    case BLEND_HARD:
        return hard;
    case BLEND_SOFT:
        return (over <= 0.5f) ? (under - ((1.0f - doubled) * under * (1.0f - under)))
                              : (under + ((doubled - 1.0f) * (dark - under)));
    case BLEND_DIFFERENCE:
        return (under > over) ? (under - over) : (over - under);
    case BLEND_EXCLUSION:
        return under + over - (2.0f * under * over);
    default:
        return over;
    }
}

// the mix of the colors `under`, the backdrop, and `over`, the source, by `mode`, into `made`
static void blend_mixed(unsigned int mode, const float *under, const float *over, float *made)
{
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        made[at] = (mode < BLEND_HUE) ? blend_channel(mode, under[at], over[at]) : over[at];
    }
    if ((mode == BLEND_HUE) || (mode == BLEND_SATURATION))
    {
        made[0] = (mode == BLEND_HUE) ? over[0] : under[0];
        made[1] = (mode == BLEND_HUE) ? over[1] : under[1];
        made[2] = (mode == BLEND_HUE) ? over[2] : under[2];
        blend_saturation_set(made, blend_saturation((mode == BLEND_HUE) ? under : over));
    }
    if (mode == BLEND_LUMINOSITY)
    {
        made[0] = under[0];
        made[1] = under[1];
        made[2] = under[2];
    }
    if (mode >= BLEND_HUE)
    {
        blend_light_set(made, blend_light((mode == BLEND_LUMINOSITY) ? over : under));
    }
}

unsigned int svg_filter_blended(const SvgPrimitive *primitive)
{
    unsigned int mode = BLEND_NORMAL;
    const unsigned int answer = blend_word_read(primitive, "mode", s_modes, BLEND_MODES, BLEND_NORMAL, &mode);
    const size_t count = svg_filter_pixels(primitive->filter);
    for (size_t at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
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
        blend_mixed(mode, under, over, mixed);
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
