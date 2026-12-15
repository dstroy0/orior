// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_color.c: the read of a color and of a paint. A name folds to small letters into a key of fixed bytes. The named
// colors are a table in the order of the names. A binary search finds the key there, as the read of a chain finds a
// verb (chain.c). A hex color reads each digit by its place. A function reads its numbers as a list (svg_value.c)
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "svg.h"

// the blanks round a value
static const char s_blanks[] = " \t\r\n";

// the named colors of CSS in the order of their names
const Reddo2dSvgNamed g_reddo2d_svg_named[REDDO2D_SVG_NAMED] = {
    {"aliceblue", 0xfff0f8ffu},
    {"antiquewhite", 0xfffaebd7u},
    {"aqua", 0xff00ffffu},
    {"aquamarine", 0xff7fffd4u},
    {"azure", 0xfff0ffffu},
    {"beige", 0xfff5f5dcu},
    {"bisque", 0xffffe4c4u},
    {"black", 0xff000000u},
    {"blanchedalmond", 0xffffebcdu},
    {"blue", 0xff0000ffu},
    {"blueviolet", 0xff8a2be2u},
    {"brown", 0xffa52a2au},
    {"burlywood", 0xffdeb887u},
    {"cadetblue", 0xff5f9ea0u},
    {"chartreuse", 0xff7fff00u},
    {"chocolate", 0xffd2691eu},
    {"coral", 0xffff7f50u},
    {"cornflowerblue", 0xff6495edu},
    {"cornsilk", 0xfffff8dcu},
    {"crimson", 0xffdc143cu},
    {"cyan", 0xff00ffffu},
    {"darkblue", 0xff00008bu},
    {"darkcyan", 0xff008b8bu},
    {"darkgoldenrod", 0xffb8860bu},
    {"darkgray", 0xffa9a9a9u},
    {"darkgreen", 0xff006400u},
    {"darkgrey", 0xffa9a9a9u},
    {"darkkhaki", 0xffbdb76bu},
    {"darkmagenta", 0xff8b008bu},
    {"darkolivegreen", 0xff556b2fu},
    {"darkorange", 0xffff8c00u},
    {"darkorchid", 0xff9932ccu},
    {"darkred", 0xff8b0000u},
    {"darksalmon", 0xffe9967au},
    {"darkseagreen", 0xff8fbc8fu},
    {"darkslateblue", 0xff483d8bu},
    {"darkslategray", 0xff2f4f4fu},
    {"darkslategrey", 0xff2f4f4fu},
    {"darkturquoise", 0xff00ced1u},
    {"darkviolet", 0xff9400d3u},
    {"deeppink", 0xffff1493u},
    {"deepskyblue", 0xff00bfffu},
    {"dimgray", 0xff696969u},
    {"dimgrey", 0xff696969u},
    {"dodgerblue", 0xff1e90ffu},
    {"firebrick", 0xffb22222u},
    {"floralwhite", 0xfffffaf0u},
    {"forestgreen", 0xff228b22u},
    {"fuchsia", 0xffff00ffu},
    {"gainsboro", 0xffdcdcdcu},
    {"ghostwhite", 0xfff8f8ffu},
    {"gold", 0xffffd700u},
    {"goldenrod", 0xffdaa520u},
    {"gray", 0xff808080u},
    {"green", 0xff008000u},
    {"greenyellow", 0xffadff2fu},
    {"grey", 0xff808080u},
    {"honeydew", 0xfff0fff0u},
    {"hotpink", 0xffff69b4u},
    {"indianred", 0xffcd5c5cu},
    {"indigo", 0xff4b0082u},
    {"ivory", 0xfffffff0u},
    {"khaki", 0xfff0e68cu},
    {"lavender", 0xffe6e6fau},
    {"lavenderblush", 0xfffff0f5u},
    {"lawngreen", 0xff7cfc00u},
    {"lemonchiffon", 0xfffffacdu},
    {"lightblue", 0xffadd8e6u},
    {"lightcoral", 0xfff08080u},
    {"lightcyan", 0xffe0ffffu},
    {"lightgoldenrodyellow", 0xfffafad2u},
    {"lightgray", 0xffd3d3d3u},
    {"lightgreen", 0xff90ee90u},
    {"lightgrey", 0xffd3d3d3u},
    {"lightpink", 0xffffb6c1u},
    {"lightsalmon", 0xffffa07au},
    {"lightseagreen", 0xff20b2aau},
    {"lightskyblue", 0xff87cefau},
    {"lightslategray", 0xff778899u},
    {"lightslategrey", 0xff778899u},
    {"lightsteelblue", 0xffb0c4deu},
    {"lightyellow", 0xffffffe0u},
    {"lime", 0xff00ff00u},
    {"limegreen", 0xff32cd32u},
    {"linen", 0xfffaf0e6u},
    {"magenta", 0xffff00ffu},
    {"maroon", 0xff800000u},
    {"mediumaquamarine", 0xff66cdaau},
    {"mediumblue", 0xff0000cdu},
    {"mediumorchid", 0xffba55d3u},
    {"mediumpurple", 0xff9370dbu},
    {"mediumseagreen", 0xff3cb371u},
    {"mediumslateblue", 0xff7b68eeu},
    {"mediumspringgreen", 0xff00fa9au},
    {"mediumturquoise", 0xff48d1ccu},
    {"mediumvioletred", 0xffc71585u},
    {"midnightblue", 0xff191970u},
    {"mintcream", 0xfff5fffau},
    {"mistyrose", 0xffffe4e1u},
    {"moccasin", 0xffffe4b5u},
    {"navajowhite", 0xffffdeadu},
    {"navy", 0xff000080u},
    {"oldlace", 0xfffdf5e6u},
    {"olive", 0xff808000u},
    {"olivedrab", 0xff6b8e23u},
    {"orange", 0xffffa500u},
    {"orangered", 0xffff4500u},
    {"orchid", 0xffda70d6u},
    {"palegoldenrod", 0xffeee8aau},
    {"palegreen", 0xff98fb98u},
    {"paleturquoise", 0xffafeeeeu},
    {"palevioletred", 0xffdb7093u},
    {"papayawhip", 0xffffefd5u},
    {"peachpuff", 0xffffdab9u},
    {"peru", 0xffcd853fu},
    {"pink", 0xffffc0cbu},
    {"plum", 0xffdda0ddu},
    {"powderblue", 0xffb0e0e6u},
    {"purple", 0xff800080u},
    {"rebeccapurple", 0xff663399u},
    {"red", 0xffff0000u},
    {"rosybrown", 0xffbc8f8fu},
    {"royalblue", 0xff4169e1u},
    {"saddlebrown", 0xff8b4513u},
    {"salmon", 0xfffa8072u},
    {"sandybrown", 0xfff4a460u},
    {"seagreen", 0xff2e8b57u},
    {"seashell", 0xfffff5eeu},
    {"sienna", 0xffa0522du},
    {"silver", 0xffc0c0c0u},
    {"skyblue", 0xff87ceebu},
    {"slateblue", 0xff6a5acdu},
    {"slategray", 0xff708090u},
    {"slategrey", 0xff708090u},
    {"snow", 0xfffffafau},
    {"springgreen", 0xff00ff7fu},
    {"steelblue", 0xff4682b4u},
    {"tan", 0xffd2b48cu},
    {"teal", 0xff008080u},
    {"thistle", 0xffd8bfd8u},
    {"tomato", 0xffff6347u},
    {"transparent", 0x00000000u},
    {"turquoise", 0xff40e0d0u},
    {"violet", 0xffee82eeu},
    {"wheat", 0xfff5deb3u},
    {"white", 0xffffffffu},
    {"whitesmoke", 0xfff5f5f5u},
    {"yellow", 0xffffff00u},
    {"yellowgreen", 0xff9acd32u},
};

// the piece without the blanks at its ends
static Reddo2dXmlPiece svg_color_trimmed(const char *text, Reddo2dXmlPiece piece)
{
    const unsigned int front = (piece.length == 0u)
                                   ? 0u
                                   : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + piece.at,
                                                              .cap = piece.length, .other = s_blanks);
    const unsigned int back =
        (front == piece.length)
            ? 0u
            : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + piece.at + front,
                                       .cap = piece.length - front, .other = s_blanks);
    return (Reddo2dXmlPiece){.at = piece.at + front, .length = piece.length - front - back};
}

// The piece folded to small letters into `key` of REDDO2D_SVG_NAME_BYTES, 0 after its end: 1, or 0 where it does
// not fit. Each byte folds on its own
static int svg_color_key(const char *text, Reddo2dXmlPiece piece, char *key)
{
    if (piece.length >= REDDO2D_SVG_NAME_BYTES)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0, .bytes = REDDO2D_SVG_NAME_BYTES);
    for (unsigned int at = 0u; at < piece.length; at += 1u)
    {
        key[at] = (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (uint8_t)text[piece.at + at]);
    }
    return 1;
}

// the named color of `key` into `color`, by a binary search: 1, or 0 where no name is the key
static int svg_color_named(const char *key, embed_u32 *color)
{
    unsigned int low = 0u;
    unsigned int high = REDDO2D_SVG_NAMED;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // the order of two names is -1, 0 or 1, which an int holds
        const int order = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = g_reddo2d_svg_named[middle].name, .other = key,
                                          .bytes = REDDO2D_SVG_NAME_BYTES);
        if (order == 0)
        {
            *color = g_reddo2d_svg_named[middle].color;
            return 1;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return 0;
}

// The value of the hex digit `digit`, 16 where it is none
static unsigned int svg_color_digit(char digit)
{
    const uint8_t folded = EMBED_CALL(ascii.lower, AsciiCfg, .byte = (uint8_t)digit);
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = folded))
    {
        return 16u;
    }
    return (folded <= (uint8_t)'9') ? (unsigned int)(folded - (uint8_t)'0')
                                    : (unsigned int)(folded - (uint8_t)'a') + 10u;
}

// The hex color of the `length` digits at `digits` into `color`: 3, 4, 6 or 8 digits. 1, or 0 for a count or a digit
// that is none. Each digit is a step of the read
static int svg_color_hex(const char *digits, unsigned int length, embed_u32 *color)
{
    const int short_form = (length == 3u) || (length == 4u);
    if (!short_form && (length != 6u) && (length != 8u))
    {
        return 0;
    }
    unsigned int channels[4] = {0u, 0u, 0u, 255u};
    const unsigned int count = short_form ? length : (length / 2u);
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        const unsigned int high = svg_color_digit(digits[short_form ? channel : (channel * 2u)]);
        const unsigned int low = short_form ? high : svg_color_digit(digits[(channel * 2u) + 1u]);
        if ((high == 16u) || (low == 16u))
        {
            return 0;
        }
        channels[channel] = (high * 16u) + low;
    }
    *color = (channels[3] << 24u) | (channels[0] << 16u) | (channels[1] << 8u) | channels[2];
    return 1;
}

// The channel of `value` on 0 to 255: of 255 where `percent` is 0, else of 100. The call rounds it, and it is 0 at
// least and 255 at most
static unsigned int svg_color_channel(float value, int percent)
{
    const float scaled = percent ? ((value * 255.0f) / 100.0f) : value;
    const float bounded = (scaled < 0.0f) ? 0.0f : ((scaled > 255.0f) ? 255.0f : scaled);
    // the bounded value lies from 0 to 255
    return (unsigned int)(bounded + 0.5f);
}

// The function rgb() or rgba() at `piece`, whose open bracket is at `open`, into `color`. The answer is REDDO2D_READ,
// REDDO2D_NUMBER, or REDDO2D_WORD_COUNT
static unsigned int svg_color_function(const char *text, Reddo2dXmlPiece piece, unsigned int open, embed_u32 *color)
{
    const unsigned int end = piece.at + piece.length;
    if ((end == 0u) || (text[end - 1u] != ')'))
    {
        return REDDO2D_NUMBER;
    }
    // the slash of CSS before the alpha goes as a blank
    const Reddo2dXmlPiece inside = {.at = open + 1u, .length = end - open - 2u};
    float numbers[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    int percents[4] = {0, 0, 0, 0};
    unsigned int count = 0u;
    unsigned int at = inside.at;
    while (at < (inside.at + inside.length))
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at,
                                       .cap = (inside.at + inside.length) - at, .other = " \t\r\n,/");
        if (at >= (inside.at + inside.length))
        {
            break;
        }
        const char *after = NULL;
        const double number = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = text + at, .end = &after);
        // the number ends inside the text
        const unsigned int stop = (unsigned int)(after - text);
        if ((stop == at) || (stop > (inside.at + inside.length)) || (count == 4u))
        {
            return (count == 4u) ? REDDO2D_WORD_COUNT : REDDO2D_NUMBER;
        }
        percents[count] = (stop < (inside.at + inside.length)) && (text[stop] == '%');
        numbers[count] = (float)number;
        count += 1u;
        at = stop + (percents[count - 1u] ? 1u : 0u);
    }
    if ((count != 3u) && (count != 4u))
    {
        return REDDO2D_WORD_COUNT;
    }
    // an alpha is of 1, or of 100 with a %
    const float alpha = percents[3] ? (numbers[3] / 100.0f) : numbers[3];
    *color = (svg_color_channel(alpha * 255.0f, 0) << 24u) | (svg_color_channel(numbers[0], percents[0]) << 16u) |
             (svg_color_channel(numbers[1], percents[1]) << 8u) | svg_color_channel(numbers[2], percents[2]);
    return REDDO2D_READ;
}

unsigned int reddo2d_svg_color(const Reddo2dSvgValueCfg *args)
{
    const char *const text = args->text;
    const Reddo2dXmlPiece piece = svg_color_trimmed(text, args->piece);
    if (piece.length == 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    if (text[piece.at] == '#')
    {
        return svg_color_hex(text + piece.at + 1u, piece.length - 1u, args->color_out) ? REDDO2D_READ : REDDO2D_NUMBER;
    }
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + piece.at, .cap = piece.length, .byte = '(');
    char key[REDDO2D_SVG_NAME_BYTES];
    if (open != NULL)
    {
        // the open bracket lies inside the piece
        const unsigned int open_at = (unsigned int)(open - text);
        const Reddo2dXmlPiece name = {.at = piece.at, .length = open_at - piece.at};
        const int function =
            svg_color_key(text, name, key) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = "rgb", .cap = REDDO2D_SVG_NAME_BYTES) ||
             EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = "rgba", .cap = REDDO2D_SVG_NAME_BYTES));
        return function ? svg_color_function(text, piece, open_at, args->color_out) : REDDO2D_UNKNOWN;
    }
    return (svg_color_key(text, piece, key) && svg_color_named(key, args->color_out)) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// whether the piece folds to the terminated `word`, which is in small letters
static int svg_color_is(const char *text, Reddo2dXmlPiece piece, const char *word)
{
    char key[REDDO2D_SVG_NAME_BYTES];
    return svg_color_key(text, piece, key) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = word, .cap = REDDO2D_SVG_NAME_BYTES);
}

// The paint of the piece that is no url into `paint`: none, currentColor, or a color. The answer is the answer of the
// color, or REDDO2D_READ
static unsigned int svg_color_plain_paint(const char *text, Reddo2dXmlPiece piece, Reddo2dSvgPaint *paint)
{
    if (svg_color_is(text, piece, "none"))
    {
        paint->kind = REDDO2D_SVG_PAINT_NONE;
        return REDDO2D_READ;
    }
    if (svg_color_is(text, piece, "currentcolor"))
    {
        paint->kind = REDDO2D_SVG_PAINT_CURRENT;
        return REDDO2D_READ;
    }
    paint->kind = REDDO2D_SVG_PAINT_COLOR;
    return EMBED_CALL(reddo2d_svg_color, Reddo2dSvgValueCfg, .text = text, .piece = piece, .color_out = &paint->color);
}

unsigned int reddo2d_svg_paint(const Reddo2dSvgValueCfg *args)
{
    const char *const text = args->text;
    const Reddo2dXmlPiece piece = svg_color_trimmed(text, args->piece);
    Reddo2dSvgPaint paint;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &paint, .val = 0, .bytes = sizeof(paint));
    const int url = (piece.length > 5u) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + piece.at, .other = "url(", .bytes = 4u) == 0);
    unsigned int answer = REDDO2D_READ;
    if (!url)
    {
        answer = svg_color_plain_paint(text, piece, &paint);
    }
    else
    {
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + piece.at, .cap = piece.length, .byte = ')');
        // the close bracket lies inside the piece
        const unsigned int close_at = (close != NULL) ? (unsigned int)(close - text) : 0u;
        const Reddo2dXmlPiece inside =
            svg_color_trimmed(text, (Reddo2dXmlPiece){.at = piece.at + 4u, .length = close_at - (piece.at + 4u)});
        if ((close == NULL) || (inside.length < 2u) || (text[inside.at] != '#'))
        {
            return REDDO2D_UNKNOWN;
        }
        paint.url = (Reddo2dXmlPiece){.at = inside.at + 1u, .length = inside.length - 1u};
        const Reddo2dXmlPiece rest = svg_color_trimmed(
            text, (Reddo2dXmlPiece){.at = close_at + 1u, .length = (piece.at + piece.length) - close_at - 1u});
        Reddo2dSvgPaint fallback;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &fallback, .val = 0, .bytes = sizeof(fallback));
        answer = (rest.length == 0u) ? REDDO2D_READ : svg_color_plain_paint(text, rest, &fallback);
        paint.kind = REDDO2D_SVG_PAINT_URL;
        paint.fallback = fallback.kind;
        paint.color = fallback.color;
    }
    if (answer == REDDO2D_READ)
    {
        *args->paint_out = paint;
    }
    return answer;
}
