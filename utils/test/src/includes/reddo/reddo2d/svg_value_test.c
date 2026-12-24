// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_value_test.c: the check of the values of SVG. The named colors are in order with no name twice. A color reads
// from each form of hex, from rgb() and rgba() with numbers and percents, and from a name in any case. A paint reads
// none, currentColor, a color, and a url with what stands in for it.
//
// A transform list goes function after function, and a turn about a point leaves that point where it is. A list of
// numbers takes blanks and commas, and signs and points that start a new number. A length reads each unit. A word that
// SVG does not hold in its place is a refusal
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../../../../includes/reddo/reddo2d/svg_color.c"
#include "../../../ui/cli/cli_check.h"

// the piece of the whole terminated `text`, a few dozen bytes
static Reddo2dXmlPiece whole(const char *text)
{
    return (Reddo2dXmlPiece){.at = 0u,
                             .length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 256u)};
}

// the color of `text`, and the answer into `answer`
static embed_u32 color_of(const char *text, unsigned int *answer)
{
    embed_u32 color = 0x12345678u;
    *answer = EMBED_CALL(reddo2d_svg_value.color, Reddo2dSvgValueCfg, .text = text, .piece = whole(text),
                         .color_out = &color);
    return color;
}

// whether `text` reads as the color `expected`
static int color_is(const char *text, embed_u32 expected)
{
    unsigned int answer = 0u;
    const embed_u32 color = color_of(text, &answer);
    return (answer == REDDO2D_READ) && (color == expected);
}

// the answer of the color of `text`
static unsigned int color_answer(const char *text)
{
    unsigned int answer = 0u;
    (void)color_of(text, &answer);
    return answer;
}

// whether two floats lie within a thousandth of each other
static int near(float one, float other)
{
    const float gap = one - other;
    return (gap < 0.001f) && (gap > -0.001f);
}

static void colors_checked(void)
{
    int ordered = 1;
    for (unsigned int at = 1u; at < REDDO2D_SVG_NAMED; at += 1u)
    {
        ordered = ordered && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_svg_named[at - 1u].name,
                                         .other = s_svg_named[at].name, .bytes = REDDO2D_SVG_NAME_BYTES) < 0);
    }
    cli_check(ordered && (s_svg_named[0].name[0] != '\0'), "the named colors are in order, each once");
    cli_check(color_is("#c03", 0xffcc0033u) && color_is("#c038", 0x88cc0033u) && color_is("#C03030", 0xffc03030u) &&
                  color_is("#c0303080", 0x80c03030u),
              "a hex color reads in each of its four forms");
    cli_check(color_is("rgb(192, 48, 48)", 0xffc03030u) && color_is("rgba(192,48,48,0.5)", 0x80c03030u) &&
                  color_is("RGB(100%, 0%, 50%)", 0xffff0080u) && color_is("rgb(255 0 0 / 25%)", 0x40ff0000u) &&
                  color_is("rgb(300, -5, 0)", 0xffff0000u),
              "rgb() and rgba() read numbers and percents, and hold each channel to its range");
    cli_check(color_is("cornflowerblue", 0xff6495edu) && color_is(" Red ", 0xffff0000u) &&
                  color_is("aliceblue", 0xfff0f8ffu) && color_is("yellowgreen", 0xff9acd32u) &&
                  color_is("transparent", 0x00000000u),
              "a named color reads in any case, the first and the last of the table among them");
    cli_check((color_answer("#c0") == REDDO2D_NUMBER) && (color_answer("#c0303g") == REDDO2D_NUMBER) &&
                  (color_answer("redd") == REDDO2D_UNKNOWN) && (color_answer("hsl(0, 0%, 0%)") == REDDO2D_UNKNOWN) &&
                  (color_answer("rgb(1, 2)") == REDDO2D_WORD_COUNT) && (color_answer("") == REDDO2D_UNKNOWN),
              "a bad hex color, a name or function that SVG does not hold, and a count of two are refusals");
}

static void paints_checked(void)
{
    Reddo2dSvgPaint paint;
    const char *const url = "url(#shine) #102030";
    const unsigned int answer =
        EMBED_CALL(reddo2d_svg_value.paint, Reddo2dSvgValueCfg, .text = url, .piece = whole(url), .paint_out = &paint);
    cli_check((answer == REDDO2D_READ) && (paint.kind == REDDO2D_SVG_PAINT_URL) && (paint.url.at == 5u) &&
                  (paint.url.length == 5u) && (paint.fallback == REDDO2D_SVG_PAINT_COLOR) &&
                  (paint.color == 0xff102030u),
              "a url paint holds its id and the color that stands in for it");
    const char *const none = "None";
    const char *const current = "currentColor";
    const char *const plain = "#fff";
    cli_check((EMBED_CALL(reddo2d_svg_value.paint, Reddo2dSvgValueCfg, .text = none, .piece = whole(none),
                          .paint_out = &paint) == REDDO2D_READ) &&
                  (paint.kind == REDDO2D_SVG_PAINT_NONE) &&
                  (EMBED_CALL(reddo2d_svg_value.paint, Reddo2dSvgValueCfg, .text = current, .piece = whole(current),
                              .paint_out = &paint) == REDDO2D_READ) &&
                  (paint.kind == REDDO2D_SVG_PAINT_CURRENT) &&
                  (EMBED_CALL(reddo2d_svg_value.paint, Reddo2dSvgValueCfg, .text = plain, .piece = whole(plain),
                              .paint_out = &paint) == REDDO2D_READ) &&
                  (paint.kind == REDDO2D_SVG_PAINT_COLOR) && (paint.color == 0xffffffffu),
              "a paint reads none, currentColor and a color");
    const char *const bad = "url(shine)";
    cli_check(EMBED_CALL(reddo2d_svg_value.paint, Reddo2dSvgValueCfg, .text = bad, .piece = whole(bad),
                         .paint_out = &paint) == REDDO2D_UNKNOWN,
              "a url with no # is a refusal");
}

// the transform of `text`, with the answer into `answer`
static VectorTransform transform_of(const char *text, unsigned int *answer)
{
    VectorTransform transform = {0};
    *answer = EMBED_CALL(reddo2d_svg_value.transform, Reddo2dSvgValueCfg, .text = text, .piece = whole(text),
                         .transform_out = &transform);
    return transform;
}

static void transforms_checked(void)
{
    unsigned int answer = 0u;
    const VectorTransform moved = transform_of("translate(10, 20) scale(2)", &answer);
    cli_check((answer == REDDO2D_READ) && near(moved.scale_x, 2.0f) && near(moved.scale_y, 2.0f) &&
                  near(moved.move_x, 10.0f) && near(moved.move_y, 20.0f),
              "a list goes function after function: the scale, then the move");
    const VectorTransform turned = transform_of("rotate(90 5 5)", &answer);
    // the point 5, 5 stays, and 6, 5 goes to 5, 6
    cli_check((answer == REDDO2D_READ) &&
                  near(turned.move_x + (turned.scale_x * 5.0f) + (turned.skew_x * 5.0f), 5.0f) &&
                  near(turned.move_y + (turned.skew_y * 5.0f) + (turned.scale_y * 5.0f), 5.0f) &&
                  near(turned.move_x + (turned.scale_x * 6.0f) + (turned.skew_x * 5.0f), 5.0f) &&
                  near(turned.move_y + (turned.skew_y * 6.0f) + (turned.scale_y * 5.0f), 6.0f),
              "a turn about a point leaves the point, and turns the rest a quarter clockwise on the screen");
    const VectorTransform matrix = transform_of("matrix(1,2,3,4,5,6)skewX(0)", &answer);
    const VectorTransform skewed = transform_of("skewY(45)", &answer);
    cli_check(near(matrix.skew_x, 3.0f) && near(matrix.move_y, 6.0f) && near(skewed.skew_y, 1.0f) &&
                  near(skewed.skew_x, 0.0f),
              "matrix takes its six numbers as they come, and skewY slants down");
    (void)transform_of("translate(1 2 3)", &answer);
    const unsigned int too_many = answer;
    (void)transform_of("rotate(1 2)", &answer);
    const unsigned int rotate_two = answer;
    (void)transform_of("turn(1)", &answer);
    cli_check((too_many == REDDO2D_WORD_COUNT) && (rotate_two == REDDO2D_WORD_COUNT) && (answer == REDDO2D_UNKNOWN),
              "a wrong count of numbers and a function that SVG does not hold are refusals");
}

static void numbers_checked(void)
{
    const char *const list = "1,2 -3-4.5.5e1 , 6";
    float numbers[8];
    unsigned int count = 0u;
    cli_check((EMBED_CALL(reddo2d_svg_value.numbers, Reddo2dSvgValueCfg, .text = list, .piece = whole(list),
                          .numbers_out = numbers, .numbers_room = 8u, .count_out = &count) == REDDO2D_READ) &&
                  (count == 6u) && near(numbers[2], -3.0f) && near(numbers[3], -4.5f) && near(numbers[4], 5.0f) &&
                  near(numbers[5], 6.0f),
              "a list takes blanks and commas, and a sign or a point that starts a new number");
    cli_check(EMBED_CALL(reddo2d_svg_value.numbers, Reddo2dSvgValueCfg, .text = list, .piece = whole(list),
                         .numbers_out = numbers, .numbers_room = 3u, .count_out = &count) == REDDO2D_TABLE_FULL,
              "a list past its room is a refusal");
    const char *const units[] = {"12", "12px", "3pt", "1in", "2.54cm", "50%", "2em", "1ex", " 4 "};
    const float pixels[] = {12.0f, 12.0f, 4.0f, 96.0f, 96.0f, 100.0f, 32.0f, 8.0f, 4.0f};
    int lengths = 1;
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        float length = 0.0f;
        lengths =
            lengths &&
            (EMBED_CALL(reddo2d_svg_value.length, Reddo2dSvgValueCfg, .text = units[at], .piece = whole(units[at]),
                        .reference = 200.0f, .font_size = 16.0f, .length_out = &length) == REDDO2D_READ) &&
            near(length, pixels[at]);
    }
    cli_check(lengths, "a length reads each unit, a % of its reference, and em and ex of the font");
    float length = 0.0f;
    cli_check((EMBED_CALL(reddo2d_svg_value.length, Reddo2dSvgValueCfg, .text = "3furlong", .piece = whole("3furlong"),
                          .length_out = &length) == REDDO2D_UNKNOWN) &&
                  (EMBED_CALL(reddo2d_svg_value.length, Reddo2dSvgValueCfg, .text = "px", .piece = whole("px"),
                              .length_out = &length) == REDDO2D_NUMBER),
              "a unit that SVG does not hold, and a length with no number, are refusals");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    colors_checked();
    paints_checked();
    transforms_checked();
    numbers_checked();
    return cli_on_check();
}
