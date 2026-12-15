// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_internal.h: what the sources of the SVG read share. They share the cut of the blanks at the ends of a piece and
// the compare of two pieces. They share the match of a rule of the sheet to an element, and the reads of a value of a
// property. The SVG read's own sources alone include this (svg_color.c, svg_sheet.c, svg_style.c, svg_property.c)
#ifndef REDDO2D_SVG_INTERNAL_H
#define REDDO2D_SVG_INTERNAL_H
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "svg.h"

// the blanks of XML and of CSS
#define SVG_BLANKS " \t\r\n"

// the piece of `text` without the blanks at its ends
EMBED_INLINE Reddo2dXmlPiece svg_trimmed(const char *text, Reddo2dXmlPiece piece)
{
    const unsigned int front = (piece.length == 0u)
                                   ? 0u
                                   : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + piece.at,
                                                              .cap = piece.length, .other = SVG_BLANKS);
    const unsigned int back =
        (front == piece.length)
            ? 0u
            : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + piece.at + front,
                                       .cap = piece.length - front, .other = SVG_BLANKS);
    return (Reddo2dXmlPiece){.at = piece.at + front, .length = piece.length - front - back};
}

// whether two pieces of `text` hold the same bytes
EMBED_INLINE int svg_same(const char *text, Reddo2dXmlPiece one, Reddo2dXmlPiece other)
{
    return (one.length == other.length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + one.at,
                                                       .other = text + other.at, .bytes = one.length) == 0);
}

// whether the piece of `text` holds the bytes of the terminated `word`
EMBED_INLINE int svg_is(const char *text, Reddo2dXmlPiece piece, const char *word)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = (size_t)piece.length + 1u) == piece.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + piece.at, .other = word, .bytes = piece.length) == 0);
}

// whether the element `node` of `xml` matches the selector of `rule` (svg_sheet.c)
int svg_rule_matches(const Reddo2dXml *xml, const Reddo2dSvgRule *rule, unsigned int node);

// The cascade of one element. It holds the file, the style that it sets, and the style of the parent. It holds the
// reference of a % of a stroke, and the byte of the value that a refusal names
typedef struct
{
    const Reddo2dXml *xml;
    Reddo2dSvgStyle *style;
    const Reddo2dSvgStyle *parent;
    float reference;
    unsigned int refused_at;
} SvgStyleCtx;

typedef struct SvgPropertyCfg SvgPropertyCfg;

// The value `value` of a property put on the style of `set`, each call for one kind of value (svg_property.c):
// - the dashes: none, or lengths with an odd count that goes twice. REDDO2D_NUMBER for a length below 0, and
//   REDDO2D_RANGE past VECTOR_DASHES.
// - the size of the font: a word of CSS, or a length with a % and an em of the size of the parent.
// - the weight of the font: normal, bold, bolder, lighter, or a number from 1 to 1000.
//
// The answer is REDDO2D_READ, or the answer of the read
unsigned int svg_dashes_set(const SvgPropertyCfg *args);
unsigned int svg_font_size_set(const SvgPropertyCfg *args);
unsigned int svg_weight_set(const SvgPropertyCfg *args);
// The value `value` that names a server or an element, none or url(#id), into `url_out`, empty for none. The answer is
// REDDO2D_READ, or REDDO2D_UNKNOWN
unsigned int svg_url_read(const SvgPropertyCfg *args);
// The length of `value` into `length_out`, a % of `reference` and an em of `font_size`: the answer of the read
unsigned int svg_length_read(const SvgPropertyCfg *args);

struct SvgPropertyCfg
{
    const SvgStyleCtx *set;
    const char *text;
    Reddo2dXmlPiece value;
    Reddo2dXmlPiece *url_out;
    float reference;
    float font_size;
    float *length_out;
};

#endif
