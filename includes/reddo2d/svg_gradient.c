// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_gradient.c: the linear and radial gradients of SVG. A gradient takes each attribute and its stops from itself.
// Else it takes them from the gradient that its href names, along a chain of REDDO2D_SVG_USES at most. Its units are
// the box of the shape, or the units of the shape for userSpaceOnUse. Its transform goes after those units.
//
// The stops make a table of SVG_GRADIENT_COLORS colors, multiplied by their alpha, which a pixel reads at its place. A
// radial gradient is the cone of circles from the focus circle fx, fy, fr to the circle cx, cy, r, as SVG 2 gives it.
// A pixel takes the largest place along the cone whose circle holds it
#include "../arith/arith.h"
#include "svg_internal.h"

// A chain of gradients: each element, the first the one that the url names, and how many
typedef struct
{
    unsigned int nodes[REDDO2D_SVG_USES];
    unsigned int count;
    unsigned int radial;
} GradientChain;

// the attribute `name` of the first gradient of the chain that has it
static SvgAttribute gradient_attribute(const Reddo2dXml *xml, const GradientChain *chain, const char *name)
{
    for (unsigned int at = 0u; at < chain->count; at += 1u)
    {
        const SvgAttribute attribute = svg_attribute(xml, chain->nodes[at], name);
        if (attribute.found == 1u)
        {
            return attribute;
        }
    }
    return (SvgAttribute){.value = {.at = 0u, .length = 0u}, .found = 0u};
}

// The chain from the element that the url names, along each href. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN
// where the url names no gradient, or REDDO2D_RANGE for a chain past its bound
static unsigned int gradient_chain_found(const SvgGradientCtx *args, GradientChain *chain)
{
    const Reddo2dSvgDocument *const document = args->document;
    const Reddo2dXml *const xml = document->xml;
    unsigned int node = svg_id_found(document->ids, document->ids_count, xml->text + args->url.at, args->url.length);
    chain->count = 0u;
    while (node != REDDO2D_NONE)
    {
        const int linear = svg_is(xml->text, xml->nodes[node].name, "linearGradient");
        const int radial = svg_is(xml->text, xml->nodes[node].name, "radialGradient");
        if (!linear && !radial)
        {
            return (chain->count == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
        }
        if (chain->count == REDDO2D_SVG_USES)
        {
            return REDDO2D_RANGE;
        }
        chain->radial = (chain->count == 0u) ? (radial ? 1u : 0u) : chain->radial;
        chain->nodes[chain->count] = node;
        chain->count += 1u;
        const SvgAttribute plain = svg_attribute(xml, node, "href");
        const SvgAttribute href = (plain.found == 1u) ? plain : svg_attribute(xml, node, "xlink:href");
        const Reddo2dXmlPiece value = svg_trimmed(xml->text, href.value);
        node = ((value.length > 1u) && (xml->text[value.at] == '#'))
                   ? svg_id_found(document->ids, document->ids_count, xml->text + value.at + 1u, value.length - 1u)
                   : REDDO2D_NONE;
    }
    return (chain->count == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
}

// The stops of the first gradient of the chain that has any, into `offsets` and `colors`, colors multiplied by their
// alpha. An offset takes the offset before it at least. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL past
// REDDO2D_SVG_STOPS, or the refusal of a value
static unsigned int gradient_stops_read(SvgGradientCtx *args, const GradientChain *chain, float *offsets,
                                        embed_u32 *colors, unsigned int *count)
{
    const Reddo2dSvgDocument *const document = args->document;
    const Reddo2dXml *const xml = document->xml;
    *count = 0u;
    for (unsigned int link = 0u; (link < chain->count) && (*count == 0u); link += 1u)
    {
        const unsigned int gradient = chain->nodes[link];
        Reddo2dSvgStyle outer;
        Reddo2dSvgStyle stop;
        SvgStyleCtx set = {.xml = xml,
                           .rules = document->rules,
                           .rules_count = document->rules_count,
                           .node = gradient,
                           .style = &outer,
                           .parent = &g_svg_style_first,
                           .reference = 1.0f};
        unsigned int answer = svg_element_styled(&set);
        for (unsigned int node = gradient + 1u; (answer == REDDO2D_READ) && (node < xml->nodes[gradient].end);
             node = xml->nodes[node].end)
        {
            if ((xml->nodes[node].kind != REDDO2D_XML_ELEMENT) || !svg_is(xml->text, xml->nodes[node].name, "stop"))
            {
                continue;
            }
            if (*count == REDDO2D_SVG_STOPS)
            {
                args->refused_at = xml->nodes[node].at;
                return REDDO2D_TABLE_FULL;
            }
            set = (SvgStyleCtx){.xml = xml,
                                .rules = document->rules,
                                .rules_count = document->rules_count,
                                .node = node,
                                .style = &stop,
                                .parent = &outer,
                                .reference = 1.0f};
            answer = svg_element_styled(&set);
            args->refused_at = set.refused_at;
            const Reddo2dXmlPiece value = svg_trimmed(xml->text, svg_attribute(xml, node, "offset").value);
            float offset = 0.0f;
            args->refused_at = (value.length != 0u) ? value.at : args->refused_at;
            answer = ((answer == REDDO2D_READ) && (value.length != 0u))
                         ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = xml->text, .piece = value,
                                      .reference = 1.0f, .font_size = stop.font_size, .length_out = &offset)
                         : answer;
            offset = arith_min_f32(arith_max_f32(offset, 0.0f), 1.0f);
            offset = (*count != 0u) ? arith_max_f32(offset, offsets[*count - 1u]) : offset;
            const embed_u32 color =
                (stop.stop_color.kind == REDDO2D_SVG_PAINT_CURRENT) ? stop.color : stop.stop_color.color;
            // the alpha of the stop is a byte, and its opacity lies from 0 to 1
            const embed_u32 alpha = (embed_u32)(((float)(color >> 24u) * stop.stop_opacity) + 0.5f);
            offsets[*count] = offset;
            colors[*count] = svg_premultiplied((color & 0x00ffffffu) | (alpha << 24u));
            *count += 1u;
        }
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

// the table of colors of the gradient from its stops, each color a mix of the two stops round its place
static void gradient_colors_put(SvgGradient *gradient, const float *offsets, const embed_u32 *colors,
                                unsigned int count)
{
    unsigned int stop = 0u;
    for (unsigned int at = 0u; at < SVG_GRADIENT_COLORS; at += 1u)
    {
        const float place = (float)at / (float)(SVG_GRADIENT_COLORS - 1u);
        while (((stop + 1u) < count) && (offsets[stop + 1u] < place))
        {
            stop += 1u;
        }
        const unsigned int next = ((stop + 1u) < count) ? (stop + 1u) : stop;
        const float span = offsets[next] - offsets[stop];
        const float share = (span > 0.0f) ? arith_min_f32(arith_max_f32((place - offsets[stop]) / span, 0.0f), 1.0f)
                                          : ((place > offsets[stop]) ? 1.0f : 0.0f);
        // a share from 0 to 1 is a byte from 0 to 255
        const embed_u32 later = (embed_u32)((share * 255.0f) + 0.5f);
        embed_u32 mixed = 0u;
        for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
        {
            const embed_u32 sum =
                (((colors[stop] >> shift) & 0xffu) * (255u - later)) + (((colors[next] >> shift) & 0xffu) * later);
            // a mix of two bytes by shares that sum to 255 is a byte again
            mixed |= ((sum + 127u) / 255u) << shift;
        }
        gradient->colors[at] = (place <= offsets[0]) ? colors[0] : mixed;
    }
}

// The numbers of the gradient in its units: x1, y1, x2 and y2, or cx, cy, r, fx, fy and fr. A % of the box is a share
// of 1, and a % of userSpaceOnUse is of the viewport round the shape. The answer is the answer of a read
static unsigned int gradient_numbers_read(SvgGradientCtx *args, const GradientChain *chain, unsigned int user)
{
    static const char *const s_linear[4] = {"x1", "y1", "x2", "y2"};
    static const char *const s_radial[6] = {"cx", "cy", "r", "fx", "fy", "fr"};
    static const float s_linear_first[4] = {0.0f, 0.0f, 1.0f, 0.0f};
    static const float s_radial_first[6] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f};
    const Reddo2dSvgShape *const shape = args->shape;
    const float width = shape->viewport_width;
    const float height = shape->viewport_height;
    const float diagonal = (float)arith_root((double)((width * width) + (height * height)) / 2.0);
    const float references[6] = {width, height, diagonal, width, height, diagonal};
    const float linear_references[4] = {width, height, width, height};
    const unsigned int count = (chain->radial == 1u) ? 6u : 4u;
    float *const numbers = args->gradient->numbers;
    unsigned int answer = REDDO2D_READ;
    unsigned int given[6] = {0u, 0u, 0u, 0u, 0u, 0u};
    for (unsigned int at = 0u; (at < count) && (answer == REDDO2D_READ); at += 1u)
    {
        const char *const name = (chain->radial == 1u) ? s_radial[at] : s_linear[at];
        const float first = (chain->radial == 1u) ? s_radial_first[at] : s_linear_first[at];
        const float reference = (user == 0u) ? 1.0f : ((chain->radial == 1u) ? references[at] : linear_references[at]);
        const SvgAttribute attribute = gradient_attribute(args->document->xml, chain, name);
        numbers[at] = first * reference;
        given[at] = attribute.found;
        args->refused_at = attribute.value.at;
        answer =
            (attribute.found == 1u)
                ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = args->document->xml->text,
                             .piece = svg_trimmed(args->document->xml->text, attribute.value), .reference = reference,
                             .font_size = shape->style.font_size, .length_out = &numbers[at])
                : answer;
    }
    // a focus that the gradient does not give lies at its center
    numbers[3] = ((chain->radial == 1u) && (given[3] == 0u)) ? numbers[0] : numbers[3];
    numbers[4] = ((chain->radial == 1u) && (given[4] == 0u)) ? numbers[1] : numbers[4];
    return answer;
}

// the inverse of `transform`, 0 where it has no inverse
static unsigned int gradient_inverted(const VectorTransform *transform, VectorTransform *inverse)
{
    const float determinant = (transform->scale_x * transform->scale_y) - (transform->skew_x * transform->skew_y);
    if ((determinant < 1e-12f) && (determinant > -1e-12f))
    {
        return 0u;
    }
    const float scale_x = transform->scale_y / determinant;
    const float skew_y = -transform->skew_y / determinant;
    const float skew_x = -transform->skew_x / determinant;
    const float scale_y = transform->scale_x / determinant;
    *inverse = (VectorTransform){.scale_x = scale_x,
                                 .skew_y = skew_y,
                                 .skew_x = skew_x,
                                 .scale_y = scale_y,
                                 .move_x = -((scale_x * transform->move_x) + (skew_x * transform->move_y)),
                                 .move_y = -((skew_y * transform->move_x) + (scale_y * transform->move_y))};
    return 1u;
}

// The units, the spread and the transform of the gradient. The answer is REDDO2D_READ, REDDO2D_UNKNOWN for a word that
// SVG does not hold, or the answer of the transform
static unsigned int gradient_frame_read(SvgGradientCtx *args, const GradientChain *chain, unsigned int *user,
                                        VectorTransform *own)
{
    const Reddo2dXml *const xml = args->document->xml;
    const SvgAttribute units = gradient_attribute(xml, chain, "gradientUnits");
    const SvgAttribute spread = gradient_attribute(xml, chain, "spreadMethod");
    const SvgAttribute transform = gradient_attribute(xml, chain, "gradientTransform");
    const Reddo2dXmlPiece unit_word = svg_trimmed(xml->text, units.value);
    const Reddo2dXmlPiece spread_word = svg_trimmed(xml->text, spread.value);
    *user = svg_is(xml->text, unit_word, "userSpaceOnUse") ? 1u : 0u;
    args->gradient->spread = svg_is(xml->text, spread_word, "reflect")  ? SVG_SPREAD_REFLECT
                             : svg_is(xml->text, spread_word, "repeat") ? SVG_SPREAD_REPEAT
                                                                        : SVG_SPREAD_PAD;
    const int unit_known = (units.found == 0u) || (*user == 1u) || svg_is(xml->text, unit_word, "objectBoundingBox");
    const int spread_known =
        (spread.found == 0u) || svg_is(xml->text, spread_word, "pad") || (args->gradient->spread != SVG_SPREAD_PAD);
    args->refused_at = unit_known ? spread.value.at : units.value.at;
    if (!unit_known || !spread_known)
    {
        return REDDO2D_UNKNOWN;
    }
    *own = SVG_IDENTITY;
    args->refused_at = transform.value.at;
    return (transform.found == 1u) ? EMBED_CALL(reddo2d_svg_transform, Reddo2dSvgValueCfg, .text = xml->text,
                                                .piece = transform.value, .transform_out = own)
                                   : REDDO2D_READ;
}

unsigned int svg_gradient_made(SvgGradientCtx *args)
{
    SvgGradient *const gradient = args->gradient;
    GradientChain chain;
    gradient->kind = SVG_GRADIENT_NONE;
    unsigned int answer = gradient_chain_found(args, &chain);
    unsigned int user = 0u;
    VectorTransform own = SVG_IDENTITY;
    float offsets[REDDO2D_SVG_STOPS];
    embed_u32 colors[REDDO2D_SVG_STOPS];
    unsigned int count = 0u;
    answer = (answer == REDDO2D_READ) ? gradient_frame_read(args, &chain, &user, &own) : answer;
    answer = (answer == REDDO2D_READ) ? gradient_numbers_read(args, &chain, user) : answer;
    answer = (answer == REDDO2D_READ) ? gradient_stops_read(args, &chain, offsets, colors, &count) : answer;
    const float *const box = args->box;
    if ((answer != REDDO2D_READ) || (count == 0u) || ((user == 0u) && ((box[2] <= 0.0f) || (box[3] <= 0.0f))))
    {
        return answer;
    }
    gradient_colors_put(gradient, offsets, colors, count);
    const float *const numbers = gradient->numbers;
    const int flat =
        (chain.radial == 1u) ? (numbers[2] <= 0.0f) : ((numbers[0] == numbers[2]) && (numbers[1] == numbers[3]));
    gradient->kind =
        (count == 1u) || flat ? SVG_GRADIENT_SOLID : ((chain.radial == 1u) ? SVG_GRADIENT_RADIAL : SVG_GRADIENT_LINEAR);
    // one color, or a gradient of no size, paints the color of its last stop
    gradient->colors[0] = (gradient->kind == SVG_GRADIENT_SOLID) ? colors[count - 1u] : gradient->colors[0];
    const VectorTransform units =
        (user == 1u) ? SVG_IDENTITY
                     : (VectorTransform){.scale_x = box[2], .scale_y = box[3], .move_x = box[0], .move_y = box[1]};
    VectorTransform whole = SVG_IDENTITY;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = args->to_pixels, .then = units,
               .transform_out = &whole);
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = whole, .then = own, .transform_out = &whole);
    gradient->kind = (gradient_inverted(&whole, &gradient->inverse) == 1u) ? gradient->kind : SVG_GRADIENT_NONE;
    return REDDO2D_READ;
}

// The place along a radial gradient of the point x, y in its units into `place`: the largest root whose radius is 0 at
// least. The answer is 1, or 0 where no circle of the cone holds the point
static unsigned int gradient_cone_place(const float *numbers, float x, float y, float *place)
{
    const float center_x = numbers[0] - numbers[3];
    const float center_y = numbers[1] - numbers[4];
    const float radius = numbers[2] - numbers[5];
    const float point_x = x - numbers[3];
    const float point_y = y - numbers[4];
    const float square = (center_x * center_x) + (center_y * center_y) - (radius * radius);
    const float half = (point_x * center_x) + (point_y * center_y) + (numbers[5] * radius);
    const float rest = (point_x * point_x) + (point_y * point_y) - (numbers[5] * numbers[5]);
    if ((square < 1e-9f) && (square > -1e-9f))
    {
        *place = (half != 0.0f) ? (rest / (2.0f * half)) : 0.0f;
        return ((half != 0.0f) && ((numbers[5] + (*place * radius)) >= 0.0f)) ? 1u : 0u;
    }
    const float discriminant = (half * half) - (square * rest);
    if (discriminant < 0.0f)
    {
        return 0u;
    }
    const float root = (float)arith_root((double)discriminant);
    const float larger = (half + ((square > 0.0f) ? root : -root)) / square;
    const float smaller = (half - ((square > 0.0f) ? root : -root)) / square;
    *place = ((numbers[5] + (larger * radius)) >= 0.0f) ? larger : smaller;
    return ((numbers[5] + (*place * radius)) >= 0.0f) ? 1u : 0u;
}

embed_u32 svg_gradient_color(const SvgGradient *gradient, float x, float y)
{
    if (gradient->kind == SVG_GRADIENT_SOLID)
    {
        return gradient->colors[0];
    }
    const VectorTransform *const inverse = &gradient->inverse;
    const float pixel_x = x + 0.5f;
    const float pixel_y = y + 0.5f;
    const float unit_x = (inverse->scale_x * pixel_x) + (inverse->skew_x * pixel_y) + inverse->move_x;
    const float unit_y = (inverse->skew_y * pixel_x) + (inverse->scale_y * pixel_y) + inverse->move_y;
    const float *const numbers = gradient->numbers;
    float place = 0.0f;
    if (gradient->kind == SVG_GRADIENT_LINEAR)
    {
        const float run_x = numbers[2] - numbers[0];
        const float run_y = numbers[3] - numbers[1];
        place =
            (((unit_x - numbers[0]) * run_x) + ((unit_y - numbers[1]) * run_y)) / ((run_x * run_x) + (run_y * run_y));
    }
    else
    {
        if (gradient_cone_place(numbers, unit_x, unit_y, &place) == 0u)
        {
            return 0u;
        }
    }
    const float whole = arith_floor_f32(place);
    const float part = place - whole;
    // reflect mirrors each odd run, and repeat takes the part of each run
    const int odd = ((int)whole & 1) != 0;
    place = (gradient->spread == SVG_SPREAD_REPEAT)    ? part
            : (gradient->spread == SVG_SPREAD_REFLECT) ? (odd ? (1.0f - part) : part)
                                                       : arith_min_f32(arith_max_f32(place, 0.0f), 1.0f);
    // a place from 0 to 1 is a color of the table
    return gradient->colors[(unsigned int)((place * (float)(SVG_GRADIENT_COLORS - 1u)) + 0.5f)];
}
