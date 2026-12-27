// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_value.c: the read of a list of numbers, a transform list and a length. A number reads through the string calls.
// It starts at the byte after the blanks and the comma before it. A transform function reads its numbers as a list,
// then goes after the transform of the functions before it.
//
// The units of a length are a table, each with its pixels, as CSS gives them at 96 pixels an inch
#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "svg.h"

// the bytes between two numbers of a list, and between two functions of a transform list
static const char s_between[] = " \t\r\n,";

// the turn of a degree in radians
#define SVG_RADIANS 0.017453292519943295

// the transform that moves no point
static const VectorTransform s_identity = {
    .scale_x = 1.0f, .skew_y = 0.0f, .skew_x = 0.0f, .scale_y = 1.0f, .move_x = 0.0f, .move_y = 0.0f};

// a unit of a length and its pixels. The em and the ex, 0 here, take the size of the font, and the % takes the
// reference
typedef struct
{
    const char *unit;
    float pixels;
} SvgUnit;
#define SVG_UNIT_EM 6u
#define SVG_UNIT_EX 7u
#define SVG_UNIT_PERCENT 8u
#define SVG_UNITS 9u
static const SvgUnit s_units[SVG_UNITS] = {{"px", 1.0f},          {"pt", 96.0f / 72.0f}, {"pc", 16.0f},
                                           {"mm", 96.0f / 25.4f}, {"cm", 96.0f / 2.54f}, {"in", 96.0f},
                                           {"em", 0.0f},          {"ex", 0.0f},          {"%", 0.0f}};

// the functions of a transform list, the least and the most numbers that each takes
typedef struct
{
    const char *name;
    unsigned int least;
    unsigned int most;
} SvgFunction;
#define SVG_MATRIX 0u
#define SVG_TRANSLATE 1u
#define SVG_SCALE 2u
#define SVG_ROTATE 3u
#define SVG_SKEW_X 4u
#define SVG_SKEW_Y 5u
#define SVG_FUNCTIONS 6u
static const SvgFunction s_functions[SVG_FUNCTIONS] = {{"matrix", 6u, 6u}, {"translate", 1u, 2u}, {"scale", 1u, 2u},
                                                       {"rotate", 1u, 3u}, {"skewX", 1u, 1u},     {"skewY", 1u, 1u}};

// The number at `at`, which ends before `end`, into `number`. The answer is the byte past it, `at` where no number
// starts there or the number runs past `end`
static unsigned int svg_number_read(const char *text, unsigned int at, unsigned int end, float *number)
{
    const char *after = EMBED_NULL;
    const double value = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = text + at, .end = &after);
    // the read ends inside the text
    const unsigned int stop = (unsigned int)(after - text);
    if ((stop == at) || (stop > end))
    {
        return at;
    }
    *number = (float)value;
    return stop;
}

unsigned int reddo2d_svg_numbers(const Reddo2dSvgValueCfg *args)
{
    const char *const text = args->text;
    const unsigned int end = args->piece.at + args->piece.length;
    unsigned int at = args->piece.at;
    unsigned int count = 0u;
    for (;;)
    {
        at += (at < end) ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at,
                                                    .other = s_between)
                         : 0u;
        if (at >= end)
        {
            break;
        }
        float number = 0.0f;
        const unsigned int stop = svg_number_read(text, at, end, &number);
        if (stop == at)
        {
            return REDDO2D_NUMBER;
        }
        if (count == args->numbers_room)
        {
            return REDDO2D_TABLE_FULL;
        }
        args->numbers_out[count] = number;
        count += 1u;
        at = stop;
    }
    *args->count_out = count;
    return REDDO2D_READ;
}

void reddo2d_svg_multiplied(const Reddo2dSvgValueCfg *args)
{
    const VectorTransform one = args->first;
    const VectorTransform other = args->then;
    *args->transform_out = (VectorTransform){
        .scale_x = (one.scale_x * other.scale_x) + (one.skew_x * other.skew_y),
        .skew_y = (one.skew_y * other.scale_x) + (one.scale_y * other.skew_y),
        .skew_x = (one.scale_x * other.skew_x) + (one.skew_x * other.scale_y),
        .scale_y = (one.skew_y * other.skew_x) + (one.scale_y * other.scale_y),
        .move_x = (one.scale_x * other.move_x) + (one.skew_x * other.move_y) + one.move_x,
        .move_y = (one.skew_y * other.move_x) + (one.scale_y * other.move_y) + one.move_y,
    };
}

// The transform of the function `function` with its `count` numbers
static VectorTransform svg_function_transform(unsigned int function, const float *numbers, unsigned int count)
{
    VectorTransform transform = s_identity;
    const double angle = (double)numbers[0] * SVG_RADIANS;
    const float sine = (float)arith_sin(angle);
    const float cosine = (float)arith_cos(angle);
    switch (function)
    {
    case SVG_MATRIX:
        transform = (VectorTransform){.scale_x = numbers[0],
                                      .skew_y = numbers[1],
                                      .skew_x = numbers[2],
                                      .scale_y = numbers[3],
                                      .move_x = numbers[4],
                                      .move_y = numbers[5]};
        break;
    case SVG_TRANSLATE:
        transform.move_x = numbers[0];
        transform.move_y = (count == 2u) ? numbers[1] : 0.0f;
        break;
    case SVG_SCALE:
        transform.scale_x = numbers[0];
        transform.scale_y = (count == 2u) ? numbers[1] : numbers[0];
        break;
    case SVG_ROTATE: {
        // a turn about cx, cy is a move there, the turn, and the move back
        const float center_x = (count == 3u) ? numbers[1] : 0.0f;
        const float center_y = (count == 3u) ? numbers[2] : 0.0f;
        transform = (VectorTransform){.scale_x = cosine,
                                      .skew_y = sine,
                                      .skew_x = -sine,
                                      .scale_y = cosine,
                                      .move_x = center_x - (cosine * center_x) + (sine * center_y),
                                      .move_y = center_y - (sine * center_x) - (cosine * center_y)};
        break;
    }
    case SVG_SKEW_X:
        transform.skew_x = sine / cosine;
        break;
    default:
        transform.skew_y = sine / cosine;
        break;
    }
    return transform;
}

// the function whose name is the `length` bytes at `name`, SVG_FUNCTIONS where none has it
static unsigned int svg_function_found(const char *name, unsigned int length)
{
    unsigned int at = 0u;
    while ((at < SVG_FUNCTIONS) &&
           !((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_functions[at].name, .cap = (embed_word)length + 1u) ==
              length) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = s_functions[at].name, .bytes = length) == 0)))
    {
        at += 1u;
    }
    return at;
}

unsigned int reddo2d_svg_transform(const Reddo2dSvgValueCfg *args)
{
    const char *const text = args->text;
    const unsigned int end = args->piece.at + args->piece.length;
    VectorTransform whole = s_identity;
    unsigned int at = args->piece.at;
    for (;;)
    {
        at += (at < end) ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at,
                                                    .other = s_between)
                         : 0u;
        if (at >= end)
        {
            break;
        }
        const char *const open =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = end - at, .byte = '(');
        const char *const close = (open == EMBED_NULL)
                                      ? EMBED_NULL
                                      : EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = open,
                                                   .cap = (embed_word)((text + end) - open), .byte = ')');
        if (close == EMBED_NULL)
        {
            return REDDO2D_UNKNOWN;
        }
        // the name ends at its first blank or at the bracket
        const unsigned int name_length =
            (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                     .cap = (embed_word)(open - (text + at)), .other = " \t\r\n");
        const unsigned int function = svg_function_found(text + at, name_length);
        if (function == SVG_FUNCTIONS)
        {
            return REDDO2D_UNKNOWN;
        }
        float numbers[REDDO2D_SVG_FUNCTION_NUMBERS] = {0.0f};
        unsigned int count = 0u;
        // the numbers lie between the brackets
        const unsigned int answer =
            EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = text,
                       .piece = {.at = (unsigned int)(open - text) + 1u, .length = (unsigned int)(close - open) - 1u},
                       .numbers_out = numbers, .numbers_room = REDDO2D_SVG_FUNCTION_NUMBERS, .count_out = &count);
        if (answer != REDDO2D_READ)
        {
            return (answer == REDDO2D_TABLE_FULL) ? REDDO2D_WORD_COUNT : answer;
        }
        if ((count < s_functions[function].least) || (count > s_functions[function].most) ||
            ((function == SVG_ROTATE) && (count == 2u)))
        {
            return REDDO2D_WORD_COUNT;
        }
        const VectorTransform part = svg_function_transform(function, numbers, count);
        EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = whole, .then = part, .transform_out = &whole);
        at = (unsigned int)(close - text) + 1u;
    }
    *args->transform_out = whole;
    return REDDO2D_READ;
}

unsigned int reddo2d_svg_length(const Reddo2dSvgValueCfg *args)
{
    const char *const text = args->text;
    const unsigned int end = args->piece.at + args->piece.length;
    unsigned int at = args->piece.at;
    at += (at < end) ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at,
                                                .other = " \t\r\n")
                     : 0u;
    float number = 0.0f;
    const unsigned int stop = (at < end) ? svg_number_read(text, at, end, &number) : at;
    if (stop == at)
    {
        return REDDO2D_NUMBER;
    }
    const unsigned int unit_length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + stop,
                                                              .cap = end - stop, .other = " \t\r\n");
    const unsigned int rest = stop + unit_length;
    const unsigned int blanks = (rest < end)
                                    ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + rest,
                                                               .cap = end - rest, .other = " \t\r\n")
                                    : 0u;
    if ((rest + blanks) != end)
    {
        return REDDO2D_UNKNOWN;
    }
    if (unit_length == 0u)
    {
        *args->length_out = number;
        return REDDO2D_READ;
    }
    for (unsigned int unit = 0u; unit < SVG_UNITS; unit += 1u)
    {
        const int named = (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_units[unit].unit,
                                      .cap = (embed_word)unit_length + 1u) == unit_length) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + stop, .other = s_units[unit].unit,
                                      .bytes = unit_length) == 0);
        if (named)
        {
            // an ex is half an em, as CSS takes it where the font gives no height of its own
            const float of_font = (unit == SVG_UNIT_EM) ? args->font_size : (args->font_size * 0.5f);
            const float pixels = (unit < SVG_UNIT_EM) ? s_units[unit].pixels
                                                      : ((unit <= SVG_UNIT_EX) ? of_font : (args->reference / 100.0f));
            *args->length_out = number * pixels;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_UNKNOWN;
}
