// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg.h: the art of reddo2d as SVG. The read of the XML gives the elements (xml.h). This header gives the read of the
// values of their attributes and of their style: colors, paints, transforms, lists of numbers, and lengths.
//
// A value is a piece of the text of the file, which the caller holds. The byte after a piece must be a byte that no
// number holds, as a quote, a `;` or a `}` is. A read refuses a number that runs past its piece (svg_color.c,
// svg_value.c)
#ifndef REDDO2D_SVG_H
#define REDDO2D_SVG_H
#include "../vector/vector.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"
#include "xml.h"

typedef struct Reddo2dSvgValueCfg Reddo2dSvgValueCfg;

// The kinds of a paint: none, a color, the color of the `color` property, and a paint server by its id
#define REDDO2D_SVG_PAINT_NONE 0u
#define REDDO2D_SVG_PAINT_COLOR 1u
#define REDDO2D_SVG_PAINT_CURRENT 2u
#define REDDO2D_SVG_PAINT_URL 3u

// The bytes of the longest named color with its end, and the count of the named colors of CSS with `transparent`
#define REDDO2D_SVG_NAME_BYTES 24u
#define REDDO2D_SVG_NAMED 149u

// The most numbers of a list that a transform function takes
#define REDDO2D_SVG_FUNCTION_NUMBERS 6u

// A paint. It holds its kind, and its color for REDDO2D_SVG_PAINT_COLOR. A paint server holds the id that it names,
// without its `#`. It also holds the kind and the color that stand in where the id names no server, NONE where the
// paint names none
typedef struct
{
    unsigned int kind;
    embed_u32 color;
    Reddo2dXmlPiece url;
    unsigned int fallback;
} Reddo2dSvgPaint;

// A named color of CSS, its name 0 after its end, and its color as 0xAARRGGBB
typedef struct
{
    char name[REDDO2D_SVG_NAME_BYTES];
    embed_u32 color;
} Reddo2dSvgNamed;

// the named colors of CSS in the order of their names
extern const Reddo2dSvgNamed g_reddo2d_svg_named[REDDO2D_SVG_NAMED];

// The color of `piece` into `color_out` as 0xAARRGGBB: #rgb, #rgba, #rrggbb, #rrggbbaa, rgb(), rgba(), or a named
// color. The match of a name and of a function ignores case. A channel past its range takes the end of its range. The
// answer is REDDO2D_READ, REDDO2D_UNKNOWN for a word that names no color, or REDDO2D_NUMBER for a bad number
unsigned int reddo2d_svg_color(const Reddo2dSvgValueCfg *args);
// The paint of `piece` into `paint_out`: none, currentColor, a color, or url(#id) with a color or none after it. The
// answer is the answer of the color, REDDO2D_READ, or REDDO2D_UNKNOWN for a url that is not of the form url(#id)
unsigned int reddo2d_svg_paint(const Reddo2dSvgValueCfg *args);
// The transform list of `piece` into `transform_out`, each function after the one before it, as SVG takes them:
// matrix, translate, scale, rotate, skewX and skewY. The answer is REDDO2D_READ, REDDO2D_UNKNOWN for a function that
// the list has no place for, REDDO2D_WORD_COUNT for a wrong count of numbers, or REDDO2D_NUMBER
unsigned int reddo2d_svg_transform(const Reddo2dSvgValueCfg *args);
// `first` then `then` as one transform into `transform_out`: a point goes through `then` and after it through `first`
void reddo2d_svg_multiplied(const Reddo2dSvgValueCfg *args);
// The numbers of `piece`, with blanks or a comma between two, into `numbers_out`, `numbers_room` at most, and their
// count into `count_out`. The answer is REDDO2D_READ, REDDO2D_NUMBER, or REDDO2D_TABLE_FULL past the room
unsigned int reddo2d_svg_numbers(const Reddo2dSvgValueCfg *args);
// The length of `piece` in pixels into `length_out`: a number, and a unit of px, pt, pc, mm, cm, in, em, ex or %. A
// `%` is of `reference`, and em and ex are of `font_size`. The answer is REDDO2D_READ, REDDO2D_NUMBER, or
// REDDO2D_UNKNOWN for a unit that SVG has no place for
unsigned int reddo2d_svg_length(const Reddo2dSvgValueCfg *args);

struct Reddo2dSvgValueCfg
{
    const char *text;
    Reddo2dXmlPiece piece;
    embed_u32 *color_out;
    Reddo2dSvgPaint *paint_out;
    VectorTransform first;
    VectorTransform then;
    VectorTransform *transform_out;
    float *numbers_out;
    unsigned int numbers_room;
    unsigned int *count_out;
    float reference;
    float font_size;
    float *length_out;
};

typedef struct
{
    unsigned int (*color)(const Reddo2dSvgValueCfg *args);
    unsigned int (*paint)(const Reddo2dSvgValueCfg *args);
    unsigned int (*transform)(const Reddo2dSvgValueCfg *args);
    void (*multiplied)(const Reddo2dSvgValueCfg *args);
    unsigned int (*numbers)(const Reddo2dSvgValueCfg *args);
    unsigned int (*length)(const Reddo2dSvgValueCfg *args);
} Reddo2dSvgValueNs;
EMBED_TABLE_LAYOUT(Reddo2dSvgValueNs, color, paint, transform, multiplied, numbers, length);
EMBED_TABLE_STORAGE Reddo2dSvgValueNs reddo2d_svg_value EMBED_UNUSED = {
    .color = reddo2d_svg_color,
    .paint = reddo2d_svg_paint,
    .transform = reddo2d_svg_transform,
    .multiplied = reddo2d_svg_multiplied,
    .numbers = reddo2d_svg_numbers,
    .length = reddo2d_svg_length,
};

#endif
