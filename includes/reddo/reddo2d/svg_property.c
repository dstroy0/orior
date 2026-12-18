// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_property.c: the reads of the values of a property that take more than one read of svg_value.c. They are the
// dashes of a stroke, the size and the weight of a font, and a url. The cascade calls them for their rows of the
// table of properties (svg_style.c)
#include "svg_internal.h"

// the bytes between two dashes
#define PROPERTY_BETWEEN " \t\r\n,"

// The sizes of the font that CSS names, in pixels at a medium of 16
#define PROPERTY_FONT_WORDS 7u
static const char *const s_font_words[PROPERTY_FONT_WORDS] = {"xx-small", "x-small", "small",   "medium",
                                                              "large",    "x-large", "xx-large"};
static const float s_font_pixels[PROPERTY_FONT_WORDS] = {9.0f, 10.0f, 13.0f, 16.0f, 18.0f, 24.0f, 32.0f};

unsigned int svg_length_read(const SvgPropertyCfg *args)
{
    return EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = args->text, .piece = args->value,
                      .reference = args->reference, .font_size = args->font_size, .length_out = args->length_out);
}

unsigned int svg_dashes_set(const SvgPropertyCfg *args)
{
    const SvgStyleCtx *const set = args->set;
    const char *const text = set->xml->text;
    Reddo2dSvgStyle *const style = set->style;
    const Reddo2dXmlPiece value = args->value;
    if (svg_is(text, value, "none"))
    {
        style->dash_count = 0u;
        return REDDO2D_READ;
    }
    float dashes[VECTOR_DASHES];
    unsigned int count = 0u;
    float sum = 0.0f;
    const unsigned int end = value.at + value.length;
    unsigned int at = value.at;
    while (at < end)
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at,
                                       .other = PROPERTY_BETWEEN);
        const unsigned int length = (at < end)
                                        ? (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                                   .cap = end - at, .other = PROPERTY_BETWEEN)
                                        : 0u;
        if (length == 0u)
        {
            break;
        }
        float dash = 0.0f;
        const unsigned int answer =
            EMBED_CALL(svg_length_read, SvgPropertyCfg, .text = text, .value = {.at = at, .length = length},
                       .reference = set->reference, .font_size = style->font_size, .length_out = &dash);
        if ((answer != REDDO2D_READ) || (dash < 0.0f))
        {
            return (answer != REDDO2D_READ) ? answer : REDDO2D_NUMBER;
        }
        if (count == (VECTOR_DASHES / 2u))
        {
            return REDDO2D_RANGE;
        }
        dashes[count] = dash;
        sum += dash;
        count += 1u;
        at += length;
    }
    // an odd count goes twice, as SVG takes it, and a sum of 0 is no dash
    const unsigned int twice = ((count % 2u) == 1u) ? 2u : 1u;
    for (unsigned int dash = 0u; dash < (count * twice); dash += 1u)
    {
        style->dashes[dash] = dashes[dash % count];
    }
    style->dash_count = (sum > 0.0f) ? (count * twice) : 0u;
    return REDDO2D_READ;
}

unsigned int svg_font_size_set(const SvgPropertyCfg *args)
{
    const SvgStyleCtx *const set = args->set;
    const char *const text = set->xml->text;
    const float parent = set->parent->font_size;
    for (unsigned int at = 0u; at < PROPERTY_FONT_WORDS; at += 1u)
    {
        if (svg_is(text, args->value, s_font_words[at]))
        {
            set->style->font_size = s_font_pixels[at];
            return REDDO2D_READ;
        }
    }
    const int smaller = svg_is(text, args->value, "smaller");
    if (smaller || svg_is(text, args->value, "larger"))
    {
        set->style->font_size = smaller ? (parent / 1.2f) : (parent * 1.2f);
        return REDDO2D_READ;
    }
    return EMBED_CALL(svg_length_read, SvgPropertyCfg, .text = text, .value = args->value, .reference = parent,
                      .font_size = parent, .length_out = &set->style->font_size);
}

unsigned int svg_weight_set(const SvgPropertyCfg *args)
{
    const SvgStyleCtx *const set = args->set;
    const char *const text = set->xml->text;
    const Reddo2dXmlPiece value = args->value;
    const unsigned int parent = set->parent->font_weight;
    // bolder and lighter take the steps of CSS from the weight of the parent
    const unsigned int bolder = (parent < 350u) ? 400u : ((parent < 550u) ? 700u : 900u);
    const unsigned int lighter = (parent < 550u) ? 100u : ((parent < 750u) ? 400u : 700u);
    unsigned int weight = svg_is(text, value, "normal")    ? 400u
                          : svg_is(text, value, "bold")    ? 700u
                          : svg_is(text, value, "bolder")  ? bolder
                          : svg_is(text, value, "lighter") ? lighter
                                                           : 0u;
    if (weight == 0u)
    {
        float number = 0.0f;
        unsigned int count = 0u;
        const unsigned int answer = EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = text, .piece = value,
                                               .numbers_out = &number, .numbers_room = 1u, .count_out = &count);
        if ((answer != REDDO2D_READ) || (count != 1u) || (number < 1.0f) || (number > 1000.0f))
        {
            return (answer == REDDO2D_READ) ? REDDO2D_RANGE : REDDO2D_UNKNOWN;
        }
        // the weight lies from 1 to 1000
        weight = (unsigned int)number;
    }
    set->style->font_weight = weight;
    return REDDO2D_READ;
}

unsigned int svg_url_read(const SvgPropertyCfg *args)
{
    Reddo2dSvgPaint paint;
    const unsigned int answer = EMBED_CALL(reddo2d_svg_paint, Reddo2dSvgValueCfg, .text = args->text,
                                           .piece = args->value, .paint_out = &paint);
    if ((answer != REDDO2D_READ) || ((paint.kind != REDDO2D_SVG_PAINT_URL) && (paint.kind != REDDO2D_SVG_PAINT_NONE)))
    {
        return REDDO2D_UNKNOWN;
    }
    *args->url_out = (paint.kind == REDDO2D_SVG_PAINT_URL) ? paint.url : (Reddo2dXmlPiece){.at = 0u, .length = 0u};
    return REDDO2D_READ;
}
