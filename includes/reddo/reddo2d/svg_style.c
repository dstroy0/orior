// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_style.c: the cascade of the style of SVG. A property is a row of a table in the order of the names, which a
// binary search finds (chain.c). A row holds the kind of its value, whether it inherits, and the place and size of its
// field in the style. Thus one call sets each property, and `inherit` copies the field of the parent.
//
// The nodes come in the order of the file, and a parent comes before each child. A node starts from the style of its
// parent, with each property that does not inherit at its first value. It takes its presentation attributes, then
// the rules of the sheet in their order, then its `style` attribute. The reads of the dashes, the font and a url are
// in svg_property.c
#include "svg_internal.h"
#include <stddef.h>

// the kinds of the value of a property
#define STYLE_PAINT 0u
#define STYLE_STOP 1u
#define STYLE_COLOR 2u
#define STYLE_OPACITY 3u
#define STYLE_LENGTH 4u
#define STYLE_NUMBER 5u
#define STYLE_WORD 6u
#define STYLE_URL 7u
#define STYLE_DASHES 8u
#define STYLE_FAMILY 9u
#define STYLE_FONT_SIZE 10u
#define STYLE_WEIGHT 11u
#define STYLE_DISPLAY 12u
#define STYLE_MARKER 13u

// a word of a property and its code
typedef struct
{
    const char *word;
    unsigned int code;
} StyleWord;

#define STYLE_WORDS(words_) (words_), (unsigned int)(sizeof(words_) / sizeof((words_)[0]))
static const StyleWord s_caps[] = {
    {"butt", VECTOR_CAP_BUTT}, {"round", VECTOR_CAP_ROUND}, {"square", VECTOR_CAP_SQUARE}};
static const StyleWord s_joins[] = {
    {"miter", VECTOR_JOIN_MITER}, {"round", VECTOR_JOIN_ROUND}, {"bevel", VECTOR_JOIN_BEVEL}};
static const StyleWord s_rules[] = {{"nonzero", VECTOR_NONZERO}, {"evenodd", VECTOR_EVENODD}};
static const StyleWord s_visible[] = {{"visible", 1u}, {"hidden", 0u}, {"collapse", 0u}};
static const StyleWord s_overflow[] = {{"visible", 0u}, {"auto", 0u}, {"hidden", 1u}, {"scroll", 1u}};
static const StyleWord s_mask_types[] = {{"luminance", 0u}, {"alpha", 1u}};
static const StyleWord s_filter_spaces[] = {{"auto", 0u}, {"sRGB", 1u}, {"linearRGB", 0u}};
static const StyleWord s_renderings[] = {
    {"auto", 0u},          {"smooth", 0u},    {"high-quality", 0u}, {"optimizeQuality", 0u},
    {"optimizeSpeed", 1u}, {"pixelated", 1u}, {"crisp-edges", 1u}};
static const StyleWord s_anchors[] = {
    {"start", REDDO2D_SVG_ANCHOR_START}, {"middle", REDDO2D_SVG_ANCHOR_MIDDLE}, {"end", REDDO2D_SVG_ANCHOR_END}};
static const StyleWord s_italic[] = {{"normal", 0u}, {"italic", 1u}, {"oblique", 1u}};

// A property: its name, the kind of its value, whether it inherits, the place and size of its field, and its words
typedef struct
{
    const char *name;
    unsigned int kind;
    unsigned int inherits;
    size_t offset;
    size_t size;
    const StyleWord *words;
    unsigned int word_count;
} StyleProperty;

#define STYLE_FIELD(member_) offsetof(Reddo2dSvgStyle, member_), sizeof(((Reddo2dSvgStyle *)0)->member_)
#define STYLE_PROPERTIES 36u
static const StyleProperty s_properties[STYLE_PROPERTIES] = {
    {"clip-path", STYLE_URL, 0u, STYLE_FIELD(clip_path), NULL, 0u},
    {"clip-rule", STYLE_WORD, 1u, STYLE_FIELD(clip_rule), STYLE_WORDS(s_rules)},
    {"color", STYLE_COLOR, 1u, STYLE_FIELD(color), NULL, 0u},
    {"color-interpolation-filters", STYLE_WORD, 1u, STYLE_FIELD(filters_srgb), STYLE_WORDS(s_filter_spaces)},
    {"display", STYLE_DISPLAY, 0u, STYLE_FIELD(shown), NULL, 0u},
    {"fill", STYLE_PAINT, 1u, STYLE_FIELD(fill), NULL, 0u},
    {"fill-opacity", STYLE_OPACITY, 1u, STYLE_FIELD(fill_opacity), NULL, 0u},
    {"fill-rule", STYLE_WORD, 1u, STYLE_FIELD(fill_rule), STYLE_WORDS(s_rules)},
    {"filter", STYLE_URL, 0u, STYLE_FIELD(filter), NULL, 0u},
    {"flood-color", STYLE_STOP, 0u, STYLE_FIELD(flood_color), NULL, 0u},
    {"flood-opacity", STYLE_OPACITY, 0u, STYLE_FIELD(flood_opacity), NULL, 0u},
    {"font-family", STYLE_FAMILY, 1u, STYLE_FIELD(font_family), NULL, 0u},
    {"font-size", STYLE_FONT_SIZE, 1u, STYLE_FIELD(font_size), NULL, 0u},
    {"font-style", STYLE_WORD, 1u, STYLE_FIELD(font_italic), STYLE_WORDS(s_italic)},
    {"font-weight", STYLE_WEIGHT, 1u, STYLE_FIELD(font_weight), NULL, 0u},
    {"image-rendering", STYLE_WORD, 1u, STYLE_FIELD(image_pixelated), STYLE_WORDS(s_renderings)},
    {"marker", STYLE_MARKER, 1u, STYLE_FIELD(marker_start), NULL, 0u},
    {"marker-end", STYLE_URL, 1u, STYLE_FIELD(marker_end), NULL, 0u},
    {"marker-mid", STYLE_URL, 1u, STYLE_FIELD(marker_mid), NULL, 0u},
    {"marker-start", STYLE_URL, 1u, STYLE_FIELD(marker_start), NULL, 0u},
    {"mask", STYLE_URL, 0u, STYLE_FIELD(mask), NULL, 0u},
    {"mask-type", STYLE_WORD, 0u, STYLE_FIELD(mask_alpha), STYLE_WORDS(s_mask_types)},
    {"opacity", STYLE_OPACITY, 0u, STYLE_FIELD(opacity), NULL, 0u},
    {"overflow", STYLE_WORD, 0u, STYLE_FIELD(overflow_hidden), STYLE_WORDS(s_overflow)},
    {"stop-color", STYLE_STOP, 0u, STYLE_FIELD(stop_color), NULL, 0u},
    {"stop-opacity", STYLE_OPACITY, 0u, STYLE_FIELD(stop_opacity), NULL, 0u},
    {"stroke", STYLE_PAINT, 1u, STYLE_FIELD(stroke), NULL, 0u},
    {"stroke-dasharray", STYLE_DASHES, 1u, STYLE_FIELD(dashes), NULL, 0u},
    {"stroke-dashoffset", STYLE_LENGTH, 1u, STYLE_FIELD(dash_offset), NULL, 0u},
    {"stroke-linecap", STYLE_WORD, 1u, STYLE_FIELD(cap), STYLE_WORDS(s_caps)},
    {"stroke-linejoin", STYLE_WORD, 1u, STYLE_FIELD(join), STYLE_WORDS(s_joins)},
    {"stroke-miterlimit", STYLE_NUMBER, 1u, STYLE_FIELD(miter_limit), NULL, 0u},
    {"stroke-opacity", STYLE_OPACITY, 1u, STYLE_FIELD(stroke_opacity), NULL, 0u},
    {"stroke-width", STYLE_LENGTH, 1u, STYLE_FIELD(stroke_width), NULL, 0u},
    {"text-anchor", STYLE_WORD, 1u, STYLE_FIELD(text_anchor), STYLE_WORDS(s_anchors)},
    {"visibility", STYLE_WORD, 1u, STYLE_FIELD(visible), STYLE_WORDS(s_visible)},
};

const Reddo2dSvgStyle g_svg_style_first = {
    .fill = {.kind = REDDO2D_SVG_PAINT_COLOR, .color = 0xff000000u},
    .stroke = {.kind = REDDO2D_SVG_PAINT_NONE},
    .stop_color = {.kind = REDDO2D_SVG_PAINT_COLOR, .color = 0xff000000u},
    .flood_color = {.kind = REDDO2D_SVG_PAINT_COLOR, .color = 0xff000000u},
    .color = 0xff000000u,
    .opacity = 1.0f,
    .fill_opacity = 1.0f,
    .stroke_opacity = 1.0f,
    .stop_opacity = 1.0f,
    .flood_opacity = 1.0f,
    .stroke_width = 1.0f,
    .miter_limit = 4.0f,
    .cap = VECTOR_CAP_BUTT,
    .join = VECTOR_JOIN_MITER,
    .fill_rule = VECTOR_NONZERO,
    .clip_rule = VECTOR_NONZERO,
    .shown = 1u,
    .visible = 1u,
    .font_size = 16.0f,
    .font_weight = 400u,
    .text_anchor = REDDO2D_SVG_ANCHOR_START,
};

// the property whose name is the piece, by a binary search, NULL where none has it
static const StyleProperty *style_property_found(const char *text, Reddo2dXmlPiece name)
{
    unsigned int low = 0u;
    unsigned int high = STYLE_PROPERTIES;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = svg_order(s_properties[middle].name, text, name);
        if (order == 0)
        {
            return &s_properties[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

// the `size` bytes at `value` put in the field of the style at `offset`
static void style_field_put(Reddo2dSvgStyle *style, size_t offset, const void *value, size_t size)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (unsigned char *)style + offset, .src = value, .bytes = size);
}

// The paint of the piece put on the style. A stop or flood color takes a color or currentColor alone. The answer is
// the answer of the read, or REDDO2D_UNKNOWN
static unsigned int style_paint_set(const SvgStyleCtx *set, const StyleProperty *property, Reddo2dXmlPiece value)
{
    Reddo2dSvgPaint paint;
    const unsigned int answer =
        EMBED_CALL(reddo2d_svg_paint, Reddo2dSvgValueCfg, .text = set->xml->text, .piece = value, .paint_out = &paint);
    const int stop_kind = (paint.kind == REDDO2D_SVG_PAINT_COLOR) || (paint.kind == REDDO2D_SVG_PAINT_CURRENT);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((property->kind == STYLE_STOP) && !stop_kind)
    {
        return REDDO2D_UNKNOWN;
    }
    style_field_put(set->style, property->offset, &paint, sizeof(paint));
    return REDDO2D_READ;
}

// The number of the piece put on the style. It is an opacity of 0 to 1 or of a %, a length at 0 or above, or a miter
// limit at 1 or above. The answer is the answer of the read, or REDDO2D_RANGE
static unsigned int style_number_set(const SvgStyleCtx *set, const StyleProperty *property, Reddo2dXmlPiece value)
{
    const int opacity = property->kind == STYLE_OPACITY;
    float number = 0.0f;
    const unsigned int answer = EMBED_CALL(svg_length_read, SvgPropertyCfg, .text = set->xml->text, .value = value,
                                           .reference = opacity ? 1.0f : set->reference,
                                           .font_size = set->style->font_size, .length_out = &number);
    const float least = (property->kind == STYLE_NUMBER) ? 1.0f : 0.0f;
    const int signed_length = property->offset == offsetof(Reddo2dSvgStyle, dash_offset);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (!opacity && !signed_length && (number < least))
    {
        return REDDO2D_RANGE;
    }
    number = opacity ? ((number < 0.0f) ? 0.0f : ((number > 1.0f) ? 1.0f : number)) : number;
    style_field_put(set->style, property->offset, &number, sizeof(number));
    return REDDO2D_READ;
}

// The word of the piece put on the style as its code. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
static unsigned int style_word_set(const SvgStyleCtx *set, const StyleProperty *property, Reddo2dXmlPiece value)
{
    unsigned int code = REDDO2D_NONE;
    for (unsigned int at = 0u; at < property->word_count; at += 1u)
    {
        code = svg_is(set->xml->text, value, property->words[at].word) ? property->words[at].code : code;
    }
    if (code == REDDO2D_NONE)
    {
        return REDDO2D_UNKNOWN;
    }
    style_field_put(set->style, property->offset, &code, sizeof(code));
    return REDDO2D_READ;
}

// The value of the piece put on the style as the property `property`. The answer is the answer of the read
static unsigned int style_property_set(const SvgStyleCtx *set, const StyleProperty *property, Reddo2dXmlPiece value)
{
    const char *const text = set->xml->text;
    Reddo2dSvgStyle *const style = set->style;
    const SvgPropertyCfg read = {.set = set, .text = text, .value = value};
    if (svg_is(text, value, "inherit"))
    {
        // the three markers lie one after another in the style
        const size_t bytes = (property->kind == STYLE_MARKER) ? (3u * sizeof(Reddo2dXmlPiece)) : property->size;
        style_field_put(style, property->offset, (const unsigned char *)set->parent + property->offset, bytes);
        style->dash_count = (property->kind == STYLE_DASHES) ? set->parent->dash_count : style->dash_count;
        return REDDO2D_READ;
    }
    switch (property->kind)
    {
    case STYLE_PAINT:
    case STYLE_STOP:
        return style_paint_set(set, property, value);
    case STYLE_COLOR:
        style->color = set->parent->color;
        return svg_is(text, value, "currentColor") ? REDDO2D_READ
                                                   : EMBED_CALL(reddo2d_svg_color, Reddo2dSvgValueCfg, .text = text,
                                                                .piece = value, .color_out = &style->color);
    case STYLE_OPACITY:
    case STYLE_LENGTH:
    case STYLE_NUMBER:
        return style_number_set(set, property, value);
    case STYLE_WORD:
        return style_word_set(set, property, value);
    case STYLE_URL:
        // the field of a url is a piece
        return EMBED_CALL(svg_url_read, SvgPropertyCfg, .text = text, .value = value,
                          .url_out = (Reddo2dXmlPiece *)(void *)((unsigned char *)style + property->offset));
    case STYLE_MARKER: {
        const unsigned int answer =
            EMBED_CALL(svg_url_read, SvgPropertyCfg, .text = text, .value = value, .url_out = &style->marker_start);
        style->marker_mid = style->marker_start;
        style->marker_end = style->marker_start;
        return answer;
    }
    case STYLE_DASHES:
        return svg_dashes_set(&read);
    case STYLE_FAMILY:
        style->font_family = value;
        return REDDO2D_READ;
    case STYLE_FONT_SIZE:
        return svg_font_size_set(&read);
    case STYLE_WEIGHT:
        return svg_weight_set(&read);
    default:
        style->shown = svg_is(text, value, "none") ? 0u : 1u;
        return REDDO2D_READ;
    }
}

// The value of the piece with the blanks and a mark of `!important` cut off its end
static Reddo2dXmlPiece style_value_trimmed(const char *text, Reddo2dXmlPiece value)
{
    const Reddo2dXmlPiece trimmed = svg_trimmed(text, value);
    const char *const mark =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text + trimmed.at, .cap = trimmed.length, .byte = '!');
    if (mark == NULL)
    {
        return trimmed;
    }
    // the mark lies inside the value
    const unsigned int mark_at = (unsigned int)(mark - text);
    const Reddo2dXmlPiece word = svg_trimmed(
        text, (Reddo2dXmlPiece){.at = mark_at + 1u, .length = (trimmed.at + trimmed.length) - mark_at - 1u});
    return svg_is(text, word, "important")
               ? svg_trimmed(text, (Reddo2dXmlPiece){.at = trimmed.at, .length = mark_at - trimmed.at})
               : trimmed;
}

// The property of the name `name` set to the value `value`, where it is a property. The answer is REDDO2D_READ, or a
// refusal of the value with `refused_at` at it
static unsigned int style_named_set(SvgStyleCtx *set, Reddo2dXmlPiece name, Reddo2dXmlPiece value)
{
    const StyleProperty *const property = style_property_found(set->xml->text, svg_trimmed(set->xml->text, name));
    if (property == NULL)
    {
        return REDDO2D_READ;
    }
    set->refused_at = value.at;
    return style_property_set(set, property, style_value_trimmed(set->xml->text, value));
}

// The declarations of the piece, a name and a value with a `:` between them and a `;` after each, put on the style
static unsigned int style_declarations_set(SvgStyleCtx *set, Reddo2dXmlPiece declarations)
{
    const char *const text = set->xml->text;
    const unsigned int end = declarations.at + declarations.length;
    unsigned int at = declarations.at;
    while (at < end)
    {
        const char *const semicolon =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = end - at, .byte = ';');
        // the `;` lies inside the declarations
        const unsigned int stop = (semicolon != NULL) ? (unsigned int)(semicolon - text) : end;
        const Reddo2dXmlPiece one = svg_trimmed(text, (Reddo2dXmlPiece){.at = at, .length = stop - at});
        const char *const colon =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + one.at, .cap = one.length, .byte = ':');
        if ((one.length != 0u) && (colon == NULL))
        {
            set->refused_at = one.at;
            return REDDO2D_UNKNOWN;
        }
        if (colon != NULL)
        {
            // the colon lies inside the declaration
            const unsigned int colon_at = (unsigned int)(colon - text);
            const unsigned int answer = style_named_set(
                set, (Reddo2dXmlPiece){.at = one.at, .length = colon_at - one.at},
                (Reddo2dXmlPiece){.at = colon_at + 1u, .length = (one.at + one.length) - colon_at - 1u});
            if (answer != REDDO2D_READ)
            {
                return answer;
            }
        }
        at = stop + 1u;
    }
    return REDDO2D_READ;
}

unsigned int svg_element_styled(SvgStyleCtx *set)
{
    const Reddo2dXml *const xml = set->xml;
    const Reddo2dXmlNode *const element = &xml->nodes[set->node];
    set->refused_at = element->at;
    *set->style = *set->parent;
    for (unsigned int at = 0u; at < STYLE_PROPERTIES; at += 1u)
    {
        if (!s_properties[at].inherits)
        {
            style_field_put(set->style, s_properties[at].offset,
                            (const unsigned char *)&g_svg_style_first + s_properties[at].offset, s_properties[at].size);
        }
    }
    set->style->overflow_hidden = set->overflow_hidden_first;
    unsigned int answer = REDDO2D_READ;
    const unsigned int attributes_end = element->first_attribute + element->attributes;
    for (unsigned int at = element->first_attribute; (answer == REDDO2D_READ) && (at < attributes_end); at += 1u)
    {
        answer = style_named_set(set, xml->attributes[at].name, xml->attributes[at].value);
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < set->rules_count); at += 1u)
    {
        answer = svg_rule_matches(xml, &set->rules[at], set->node)
                     ? style_declarations_set(set, set->rules[at].declarations)
                     : REDDO2D_READ;
    }
    const unsigned int style_attribute =
        EMBED_CALL(reddo2d_xml_attribute, Reddo2dXmlCfg, .xml_read = xml, .node = set->node, .name = "style");
    if ((answer == REDDO2D_READ) && (style_attribute != REDDO2D_NONE))
    {
        answer = style_declarations_set(set, xml->attributes[style_attribute].value);
    }
    return answer;
}

unsigned int reddo2d_svg_styled(const Reddo2dSvgStyleCfg *args)
{
    const Reddo2dXml *const xml = args->xml_read;
    for (unsigned int node = 0u; node < xml->nodes_count; node += 1u)
    {
        const unsigned int parent = xml->nodes[node].parent;
        SvgStyleCtx set = {.xml = xml,
                           .rules = args->rules_read,
                           .rules_count = args->rules_count,
                           .node = node,
                           .style = &args->styles[node],
                           .parent = (parent == REDDO2D_NONE) ? &g_svg_style_first : &args->styles[parent],
                           .reference = args->reference};
        if (xml->nodes[node].kind == REDDO2D_XML_TEXT)
        {
            *set.style = *set.parent;
            continue;
        }
        const unsigned int answer = svg_element_styled(&set);
        if (answer != REDDO2D_READ)
        {
            if (args->line_out != NULL)
            {
                *args->line_out = EMBED_CALL(reddo2d_xml_line, Reddo2dXmlCfg, .xml_read = xml, .at = set.refused_at);
            }
            return answer;
        }
    }
    return REDDO2D_READ;
}
