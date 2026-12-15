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

// The cascade of one element. It holds the file, the rules of its sheet, the element, the style that it sets, and the
// style of the parent. It holds the reference of a % of a stroke, and the byte of the value that a refusal names
typedef struct
{
    const Reddo2dXml *xml;
    const Reddo2dSvgRule *rules;
    unsigned int rules_count;
    unsigned int node;
    Reddo2dSvgStyle *style;
    const Reddo2dSvgStyle *parent;
    float reference;
    unsigned int refused_at;
} SvgStyleCtx;

// the first style of each property, as SVG gives it, the parent of the top element (svg_style.c)
extern const Reddo2dSvgStyle g_svg_style_first;

// The style of the element `node` after the cascade, from the style of its parent. A parent need not be the parent in
// the file, as the elements of a `use` show. The answer is REDDO2D_READ, or a refusal with `refused_at` at it
unsigned int svg_element_styled(SvgStyleCtx *set);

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

// An element open in the walk of the document, whose children come after it. It holds its element and the node past
// its last child, REDDO2D_NONE for a `use`, which its frame closes. It holds its transform to the pixels of the top
// `svg` and the size of its viewport. It holds its group, and 1 in `own_group` where it opens that group. For a
// `switch`, `switch_taken` is 0 until a child draws and 1 after, and it is REDDO2D_NONE for another element. Last come
// the chain of the ids of its groups, and its style
typedef struct
{
    unsigned int node;
    unsigned int end;
    VectorTransform transform;
    float viewport_width;
    float viewport_height;
    unsigned int group;
    unsigned int own_group;
    unsigned int switch_taken;
    unsigned int chain_length;
    char chain[REDDO2D_CHAIN_BYTES];
    Reddo2dSvgStyle style;
} SvgOpen;

// A `use` open in the walk: the element that it names, the node past the `use`, and the place of the `use` among the
// open elements. Then its width and its height, below 0 where it gives none
typedef struct
{
    unsigned int target;
    unsigned int resume;
    unsigned int base;
    float width;
    float height;
} SvgFrame;

// The walk of a document, in a cell of the temporary tier. It holds the file, its sheet and its ids in their order. It
// holds the document, whose tables take the shapes and the groups where `store` is 1. It holds the open elements, the
// open `use` elements, and the counts of the shapes and the groups. It holds the top `svg`, the element of the step and
// the node of the next step, and the byte that a refusal names
typedef struct
{
    const Reddo2dXml *xml;
    const Reddo2dSvgRule *rules;
    unsigned int rules_count;
    const Reddo2dSvgId *ids;
    unsigned int ids_count;
    Reddo2dSvgDocument *document;
    unsigned int store;
    SvgOpen open[REDDO2D_SVG_DEPTH];
    unsigned int open_count;
    SvgFrame frames[REDDO2D_SVG_USES];
    unsigned int frames_count;
    unsigned int shapes_count;
    unsigned int groups_count;
    unsigned int root;
    unsigned int node;
    unsigned int next;
    unsigned int refused_at;
} SvgWalk;

// the transform that moves no point
#define SVG_IDENTITY ((VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f})

// The order of the terminated `word` against the piece of `text`, as the order of their bytes. It is below 0 where the
// word comes first, and 0 where they are the same. It is above 0 where the piece comes first
EMBED_INLINE int svg_order(const char *word, const char *text, Reddo2dXmlPiece piece)
{
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int shorter = (length < piece.length) ? length : piece.length;
    // the order of two runs of bytes is -1, 0 or 1, which an int holds
    const int bytes = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = word, .other = text + piece.at, .bytes = shorter);
    return (bytes != 0) ? bytes : ((length < piece.length) ? -1 : ((length > piece.length) ? 1 : 0));
}

// the count of the shapes of the group of `open` put in the group, where `open` opens it and the walk keeps it
EMBED_INLINE void svg_group_closed(SvgWalk *walk, const SvgOpen *open)
{
    if ((open->own_group == 1u) && (walk->store == 1u))
    {
        Reddo2dSvgGroup *const group = &walk->document->groups[open->group];
        group->shapes = walk->shapes_count - group->first_shape;
    }
}

// One step. It holds the walk, the element, the open element round it, and the place of the element on the stack. It
// holds 1 in `instance` where the element is what the open `use` names
typedef struct
{
    SvgWalk *walk;
    const Reddo2dXmlNode *element;
    SvgOpen *top;
    SvgOpen *open;
    unsigned int instance;
} SvgStep;

// The length of the attribute `name` of the element of the step into `length`, a % of `reference`, and an em of the
// font of the element (svg_element.c). `length` keeps its value, and `found` takes 0, where the element has no such
// attribute or it is `auto`. The answer is the answer of the read
unsigned int svg_step_length(const SvgStep *step, const char *name, float reference, float *length,
                             unsigned int *found);
// The shape of the element of the step put in the table of shapes, with its numbers and its data, where it draws
// (svg_shape.c). The answer is REDDO2D_READ, the answer of a read, REDDO2D_RANGE for a size below 0, or
// REDDO2D_TABLE_FULL
unsigned int svg_shape_put(const SvgStep *step, unsigned int kind);

// The step of the walk at the node `node` (svg_element.c). It takes the style, the transform and the group of the
// element. It opens a container, opens a `use` with its frame, or puts a shape. It sets `next` to the node of the next
// step. The answer is REDDO2D_READ, or a refusal with `refused_at` at it
unsigned int svg_walk_step(SvgWalk *walk);

// The element whose id is the `length` bytes at `id` among the ids of the walk, REDDO2D_NONE where none has it
// (svg_document.c)
unsigned int svg_id_found(const Reddo2dSvgId *ids, unsigned int ids_count, const char *id, unsigned int length);

// the piece of the value of the attribute `name` of the element `node`, its length 0 and `found` 0 where it has none
typedef struct
{
    Reddo2dXmlPiece value;
    unsigned int found;
} SvgAttribute;

EMBED_INLINE SvgAttribute svg_attribute(const Reddo2dXml *xml, unsigned int node, const char *name)
{
    const unsigned int attribute =
        EMBED_CALL(reddo2d_xml_attribute, Reddo2dXmlCfg, .xml_read = xml, .node = node, .name = name);
    return (attribute == REDDO2D_NONE) ? (SvgAttribute){.value = {.at = 0u, .length = 0u}, .found = 0u}
                                       : (SvgAttribute){.value = xml->attributes[attribute].value, .found = 1u};
}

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
