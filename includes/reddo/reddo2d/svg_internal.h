// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_internal.h: what the sources of the SVG read share. They share the cut of the blanks at the ends of a piece and
// the compare of two pieces. They share the match of a rule of the sheet to an element, and the reads of a value of a
// property. The SVG read's own sources alone include this (svg_color.c, svg_sheet.c, svg_style.c, svg_property.c)
#ifndef REDDO2D_SVG_INTERNAL_H
#define REDDO2D_SVG_INTERNAL_H
#include "../../arith/arith.h"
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
// style of the parent. It holds the reference of a % of a stroke, and the byte of the value that a refusal names. Last
// comes the overflow of the element before its own values, 1 for an inner `svg` and a `symbol`, as SVG gives them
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
    unsigned int overflow_hidden_first;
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
// `svg` and the size of its viewport. It holds its group and its layer, with 1 in `own_group` and `own_layer` where it
// opens them. For a `switch`, `switch_taken` is 0 until a child draws and 1 after, and it is REDDO2D_NONE for another
// element. Then come the chain of the ids of its groups, and its style.
//
// `text_inside` is 1 for a `text` or a `tspan` and the elements inside it. The first run of text inside the element
// takes its place: x, y, dx and dy. `text_given` holds 2 for each of x and y of a `text`. It holds 1 for each that a
// `tspan` gives, and 0 for none. The run then sets each of them to 0
typedef struct
{
    unsigned int node;
    unsigned int end;
    VectorTransform transform;
    float viewport_width;
    float viewport_height;
    unsigned int group;
    unsigned int own_group;
    unsigned int layer;
    unsigned int own_layer;
    unsigned int switch_taken;
    unsigned int chain_length;
    char chain[REDDO2D_CHAIN_BYTES];
    Reddo2dSvgStyle style;
    unsigned int text_inside;
    float text_place[4];
    unsigned int text_given[2];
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
// holds the document, whose tables take the shapes, the layers and the groups where `store` is 1. It holds the open
// elements, the open `use` elements, and the counts of the shapes, the layers, the groups and the resources.
//
// It holds the top `svg` and the size of its viewport. It holds the resource that the walk is in and its kind,
// REDDO2D_NONE for the walk from the top `svg`. Last come the element of the step, the node of the next step, and the
// byte of a refusal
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
    unsigned int layers_count;
    unsigned int groups_count;
    unsigned int resources_count;
    unsigned int root;
    float root_width;
    float root_height;
    unsigned int resource;
    unsigned int resource_kind;
    unsigned int node;
    unsigned int next;
    unsigned int refused_at;
} SvgWalk;

// the transform that moves no point
#define SVG_IDENTITY ((VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f})

// the inverse of `transform` into `inverse`: 1, or 0 where it has no inverse
EMBED_INLINE unsigned int svg_inverted(const VectorTransform *transform, VectorTransform *inverse)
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

// The resource of `kind` that the url names, by a binary search on the elements of the resources (svg_document.c). It
// is REDDO2D_NONE where the url names no element or an element of another kind
unsigned int svg_resource_found(const Reddo2dSvgDocument *document, Reddo2dXmlPiece url, unsigned int kind);
// the resource of `kind` whose element is `node`, REDDO2D_NONE for none
unsigned int svg_resource_of(const Reddo2dSvgDocument *document, unsigned int node, unsigned int kind);
// the element that the href of the element `node` names as #id, REDDO2D_NONE for none
unsigned int svg_href_next(const Reddo2dSvgDocument *document, unsigned int node);

// Whether the units word in `value` asks for the box of a shape, into `in_box`: 1 for objectBoundingBox, 0 for
// userSpaceOnUse, and `first` for none. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for another word
EMBED_INLINE unsigned int svg_units_read(const char *text, Reddo2dXmlPiece value, unsigned int first,
                                         unsigned int *in_box)
{
    const Reddo2dXmlPiece word = svg_trimmed(text, value);
    const int user = svg_is(text, word, "userSpaceOnUse");
    const int box = svg_is(text, word, "objectBoundingBox");
    *in_box = (word.length == 0u) ? first : (box ? 1u : 0u);
    return ((word.length == 0u) || user || box) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The map of the viewBox `box`, x, y, width and height, into a viewport `width` by `height` into `map`, as the words of
// preserveAspectRatio in `aspect` give it (svg_element.c). The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a word
// that it has no place for
unsigned int svg_view_box_mapped(const char *text, Reddo2dXmlPiece aspect, float width, float height, const float *box,
                                 VectorTransform *map);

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

// The count of the shapes of the group and of the layer of `open` put in each, where `open` opens it and the walk keeps
// it
EMBED_INLINE void svg_open_closed(SvgWalk *walk, const SvgOpen *open)
{
    if ((open->own_group == 1u) && (walk->store == 1u))
    {
        Reddo2dSvgGroup *const group = &walk->document->groups[open->group];
        group->shapes = walk->shapes_count - group->first_shape;
    }
    if ((open->own_layer == 1u) && (walk->store == 1u))
    {
        Reddo2dSvgLayer *const layer = &walk->document->layers[open->layer];
        layer->shapes = walk->shapes_count - layer->first_shape;
    }
}

// What a layer asks of an element: 1 in `shape` for a shape, and 1 in `clips` for a viewport that clips to `box`
// through `box_transform`
typedef struct
{
    unsigned int shape;
    unsigned int clips;
    float box[4];
    VectorTransform box_transform;
} SvgLayerAsk;

// The layer of the element of the step, opened where its style or `ask` needs one (svg_element.c). A shape gives its
// opacity to its layer. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL
typedef struct SvgStep SvgStep;
unsigned int svg_layer_opened(const SvgStep *step, const SvgLayerAsk *ask);

// One step. It holds the walk, the element, the open element round it, and the place of the element on the stack. It
// holds 1 in `instance` where the element is what the open `use` names
struct SvgStep
{
    SvgWalk *walk;
    const Reddo2dXmlNode *element;
    SvgOpen *top;
    SvgOpen *open;
    unsigned int instance;
};

// The length of the attribute `name` of the element of the step into `length`, a % of `reference`, and an em of the
// font of the element (svg_element.c). `length` keeps its value, and `found` takes 0, where the element has no such
// attribute or it is `auto`. The answer is the answer of the read
unsigned int svg_step_length(const SvgStep *step, const char *name, float reference, float *length,
                             unsigned int *found);
// The shape of the element of the step put in the table of shapes, with its numbers and its data, where it draws
// (svg_shape.c). The answer is REDDO2D_READ, the answer of a read, REDDO2D_RANGE for a size below 0, or
// REDDO2D_TABLE_FULL
unsigned int svg_shape_put(const SvgStep *step, unsigned int kind);
// The place of the `text` or the `tspan` of the step, from its x, y, dx and dy. It goes in its open element for its
// first run (svg_shape.c). The answer is REDDO2D_READ, or the answer of a read
unsigned int svg_text_opened(const SvgStep *step);
// The run of text at the node of the walk put in the table of shapes as a shape of text. It takes the style of the
// element round it, and the place that the elements round it give and have not given yet (svg_shape.c). The answer
// is REDDO2D_READ or REDDO2D_TABLE_FULL
unsigned int svg_text_run_put(SvgWalk *walk);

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

// The place of a run of text in the units of its shape: the pen on the baseline at its first character. Then the
// move of the run. `lead_dropped` is 1 where a blank at the start of the run draws no space, as at the start of a text
// or after a space. `trail_dropped` is 1 where a blank at its end draws no space, as at the end of a text
typedef struct
{
    float x;
    float y;
    float advance;
    unsigned int lead_dropped;
    unsigned int trail_dropped;
} SvgTextPlace;

// The fonts of the text of a paint, as reddo2d_svg_painted gives them, and the owner of its cells. Then the place of
// each run of the document at the place of its shape, NULL where the document has no text
typedef struct
{
    const FontProgram *const *programs;
    unsigned int programs_count;
    const Font *face;
    const CellOwner *owner;
    SvgTextPlace *places;
} SvgText;

// The outline of a shape: the document and the shape, the outline that takes it, and the pixels of a unit of the shape.
// Then the room of its vertices, NULL where the caller asks for none, and their count. Last come the fonts and the
// places of the text, NULL where the caller draws no text
typedef struct
{
    const Reddo2dSvgDocument *document;
    const Reddo2dSvgShape *shape;
    VectorOutline *outline;
    float pixels;
    unsigned int *vertices;
    unsigned int *vertices_out;
    const SvgText *text;
} SvgOutlineCtx;

// The outline of the shape in its own units, onto the emptied outline (svg_outline.c). A path that the path read
// refuses keeps each part before the refusal, as SVG draws it. A vertex is the place of the point at the end of a
// command of a path, or of each point of another shape. The vertices have the room of the points. A run of text
// gives the outlines of its glyphs (svg_text.c). The answer is REDDO2D_READ, REDDO2D_TABLE_FULL past the room of the
// outline, or the answer of the read of the points or of the text
unsigned int svg_outline_made(const SvgOutlineCtx *args);
// the box of the points of `outline`, x, y, width and height into `box`, all 0 for an outline with no point
void svg_outline_box(const VectorOutline *outline, float *box);
// The point x, y put at the end of the outline: 1, or 0 where the outline has no room. Then the contour that runs from
// the point `first` to the end of the outline, ended, and closed where `closed` is 1. A closed contour takes its first
// point again at its end. The answer is 1, or 0 where the outline has no room
unsigned int svg_outline_point_put(VectorOutline *outline, float x, float y);
unsigned int svg_outline_contour_ended(VectorOutline *outline, unsigned int first, unsigned int closed);

// The place of each run of text of the document into `places` of the text (svg_text.c). The places lie in a cell of
// the temporary tier that the caller gives back, NULL where the document has no text. A text anchor moves each chunk of
// runs. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a run at the shape in `refused_out`
unsigned int svg_text_placed(SvgText *text, const Reddo2dSvgDocument *document, unsigned int *refused_out);
// The outlines of the glyphs of the run of text `shape` onto the end of `outline`, at `pixels` pixels a unit
// (svg_text.c). The answer is REDDO2D_READ, REDDO2D_TABLE_FULL past the room of the outline, or the refusal of a
// character
unsigned int svg_text_outline(const SvgText *text, const Reddo2dSvgDocument *document, const Reddo2dSvgShape *shape,
                              VectorOutline *outline, float pixels);

// The map of a glyph from its design units into the units of a text. It holds the pen on the baseline and the units of
// the text in a design unit. Then the baseline from the top of a cell in design units, 0 for the code face. Then the
// slant of an italic, and the pixels of a unit of the text
typedef struct
{
    float x;
    float y;
    float scale;
    float baseline;
    float slant;
    float pixels;
} SvgGlyphMap;
// The strokes of the glyph `glyph` of `program` onto the end of `outline`, through `map`, with the pen at `pen` times
// its width. Each stroke of the pen is a contour that winds one way, and a stroke with an outline puts its edges
// (svg_glyph.c). The answer is 1, or 0 where the outline has no room
unsigned int svg_glyph_pen_put(const FontProgram *program, unsigned int glyph, const SvgGlyphMap *map, float pen,
                               VectorOutline *outline);
// The contours of the glyph `glyph` of the face onto the end of `outline`, through `map`, its curves cut into lines.
// `contours` is room for the outline of the face (svg_glyph.c). The answer is 1, or 0 where the outline has no room
unsigned int svg_glyph_face_put(const Font *face, unsigned int glyph, const SvgGlyphMap *map, FontContours *contours,
                                VectorOutline *outline);

// the kinds of a gradient: none, which paints nothing, one color, a line, and a pair of circles
#define SVG_GRADIENT_NONE 0u
#define SVG_GRADIENT_SOLID 1u
#define SVG_GRADIENT_LINEAR 2u
#define SVG_GRADIENT_RADIAL 3u

// the spreads of a gradient past its ends
#define SVG_SPREAD_PAD 0u
#define SVG_SPREAD_REFLECT 1u
#define SVG_SPREAD_REPEAT 2u

// the colors of a gradient from its start to its end, multiplied by their alpha
#define SVG_GRADIENT_COLORS 256u

// A gradient ready to paint. It holds its kind and its spread, and the transform from the pixels of the raster to its
// units. It holds x1, y1, x2 and y2 of a line, or cx, cy, r, fx, fy and fr of a pair of circles. Last come its colors
typedef struct
{
    unsigned int kind;
    unsigned int spread;
    VectorTransform inverse;
    float numbers[6];
    embed_u32 colors[SVG_GRADIENT_COLORS];
} SvgGradient;

// A gradient to make. It holds the document, the shape, and the id that its paint names. It holds the box of the shape
// in its units, and the transform from those units to the pixels of the raster. Last come the gradient that the call
// makes, and the byte that a refusal names
typedef struct
{
    const Reddo2dSvgDocument *document;
    const Reddo2dSvgShape *shape;
    Reddo2dXmlPiece url;
    const float *box;
    VectorTransform to_pixels;
    SvgGradient *gradient;
    unsigned int refused_at;
} SvgGradientCtx;

// The gradient that the url names, made for the shape (svg_gradient.c). The answer is REDDO2D_READ,
// REDDO2D_NAME_UNKNOWN where the url names no gradient, or the refusal of a value with `refused_at` at it
unsigned int svg_gradient_made(SvgGradientCtx *args);
// the color of the gradient at the middle of the pixel x, y of the raster, multiplied by its alpha
embed_u32 svg_gradient_color(const SvgGradient *gradient, float x, float y);

// the lanes of a pixel: blue at bit 0, red at 16, green at 32 and alpha at 48, a byte each, and the half of each lane
#define SVG_LANES 0x00ff00ff00ff00ffULL
#define SVG_LANE_HALF 0x0080008000800080ULL

EMBED_INLINE unsigned long long svg_lanes(embed_u32 pixel)
{
    return (unsigned long long)(pixel & 0x00ff00ffu) | ((unsigned long long)(pixel & 0xff00ff00u) << 24u);
}

EMBED_INLINE embed_u32 svg_lanes_packed(unsigned long long lanes)
{
    // the lanes hold a byte each, which the pixel's bytes take whole
    return (embed_u32)(lanes & 0x00ff00ffULL) | (embed_u32)((lanes >> 24u) & 0xff00ff00ULL);
}

// The lanes multiplied by `share`, 0 to 255, each rounded. Each lane holds 255 times 255 at most, and the round keeps
// it inside its 16 bits
EMBED_INLINE unsigned long long svg_lanes_scaled(unsigned long long lanes, embed_u32 share)
{
    const unsigned long long lifted = (lanes * share) + SVG_LANE_HALF;
    return ((lifted + ((lifted >> 8u) & SVG_LANES)) >> 8u) & SVG_LANES;
}

// a pixel multiplied by `share`, 0 to 255, in each channel, rounded
EMBED_INLINE embed_u32 svg_pixel_scaled(embed_u32 pixel, embed_u32 share)
{
    return svg_lanes_packed(svg_lanes_scaled(svg_lanes(pixel), share));
}

// a color of 0xAARRGGBB multiplied by its alpha
EMBED_INLINE embed_u32 svg_premultiplied(embed_u32 color)
{
    return (svg_pixel_scaled(color | 0xff000000u, color >> 24u) & 0x00ffffffu) | (color & 0xff000000u);
}

// the points of a box at most, with the one that closes it, and room to spare
#define SVG_BOX_POINTS 8u

// The room of a paint: the outline of one shape and that of its stroke, the crossings of a fill, and a gradient. A
// contour of an outline has a point at least. The tables come after the record, at the counts of the document
typedef struct
{
    VectorPoint *points;
    VectorPoint *stroke_points;
    VectorCrossing *crossings;
    VectorCrossing *scratch;
    unsigned int *ends;
    unsigned int *stroke_ends;
    unsigned int *vertices;
    unsigned char *closed;
    unsigned char *stroke_closed;
    unsigned int points_room;
    unsigned int stroke_points_room;
    unsigned int stroke_contours_room;
    SvgGradient gradient;
} SvgPaintWork;

// the contours of a stroke of the document at most
EMBED_INLINE unsigned int svg_stroke_contours(const Reddo2dSvgDocument *document)
{
    return (document->stroke_points_most != 0u) ? REDDO2D_SVG_CONTOURS : 0u;
}

// the crossings of one row of a fill at most: one for each line of the longer outline
EMBED_INLINE unsigned int svg_crossings_most(const Reddo2dSvgDocument *document)
{
    return (document->stroke_points_most > document->points_most) ? document->stroke_points_most
                                                                  : document->points_most;
}

// the bytes of the record with its tables, whole words of 8 bytes
EMBED_INLINE unsigned long long svg_work_bytes(const Reddo2dSvgDocument *document)
{
    const unsigned long long points = document->points_most;
    const unsigned long long contours = svg_stroke_contours(document);
    const unsigned long long bytes =
        sizeof(SvgPaintWork) + (points * (sizeof(VectorPoint) + (2ULL * sizeof(unsigned int)) + 1ULL)) +
        (document->stroke_points_most * (unsigned long long)sizeof(VectorPoint)) +
        (contours * (sizeof(unsigned int) + 1ULL)) + (2ULL * svg_crossings_most(document) * sizeof(VectorCrossing));
    return (bytes + 7ULL) & ~7ULL;
}

// The record laid at `room`, with its tables after it, the widest first. The room has svg_work_bytes bytes [BORROWS]
EMBED_INLINE SvgPaintWork *svg_work_laid(const Reddo2dSvgDocument *document, void *room)
{
    const unsigned int points = document->points_most;
    const unsigned int contours = svg_stroke_contours(document);
    // Explicit casts take the start of the room as the record, and the place after each table as the next one
    SvgPaintWork *const work = (SvgPaintWork *)room;
    work->points_room = points;
    work->stroke_points_room = document->stroke_points_most;
    work->stroke_contours_room = contours;
    work->points = (VectorPoint *)(void *)(work + 1u);
    work->stroke_points = work->points + points;
    work->crossings = (VectorCrossing *)(void *)(work->stroke_points + document->stroke_points_most);
    work->scratch = work->crossings + svg_crossings_most(document);
    work->ends = (unsigned int *)(void *)(work->scratch + svg_crossings_most(document));
    work->vertices = work->ends + points;
    work->stroke_ends = work->vertices + points;
    work->closed = (unsigned char *)(work->stroke_ends + contours);
    work->stroke_closed = work->closed + points;
    return work;
}

// the empty outline of a shape, or of its stroke where `stroke` is 1, over the room of the work
EMBED_INLINE VectorOutline svg_work_outline(SvgPaintWork *work, unsigned int stroke)
{
    return (stroke == 1u) ? (VectorOutline){.points = work->stroke_points,
                                            .points_room = work->stroke_points_room,
                                            .ends = work->stroke_ends,
                                            .closed = work->stroke_closed,
                                            .contours_room = work->stroke_contours_room}
                          : (VectorOutline){.points = work->points,
                                            .points_room = work->points_room,
                                            .ends = work->ends,
                                            .closed = work->closed,
                                            .contours_room = work->points_room};
}

// A paint of a run of shapes into a stack of layers. It holds the document and the owner of its cells. It holds the
// room that each paint inside it shares: the work, the cover, a row and its counts.
//
// It holds the transform from the units of the run to its pixels. Then come the run of shapes and the first layer that
// the run can open. `clip` is 1 where the run gives the cover of a clip alone, and `nesting` counts the paints round
// it. Then come the size of its pixels, the part that it writes, and the stack of layers with their records. Last come
// the shape of a refusal, the rasters of the images, and the fonts and the places of the text
typedef struct
{
    const Reddo2dSvgDocument *document;
    const CellOwner *owner;
    SvgPaintWork *work;
    float *cover;
    embed_u32 *row;
    unsigned char *counts;
    VectorTransform transform;
    unsigned int first_shape;
    unsigned int end_shape;
    unsigned int first_layer;
    unsigned int clip;
    unsigned int nesting;
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    int right;
    int bottom;
    embed_u32 *stack[REDDO2D_SVG_LAYERS + 1u];
    unsigned int stack_layers[REDDO2D_SVG_LAYERS + 1u];
    unsigned int depth;
    unsigned int refused_shape;
    const Raster *const *images;
    SvgText text;
} SvgPaint;

// What a clip or a mask applies to. It holds the transform from the units of the element to the pixels of the paint.
// Then come the box of the element in those units, and the size of the viewport round the element
typedef struct
{
    VectorTransform to_pixels;
    float box[4];
    float viewport_width;
    float viewport_height;
} SvgTarget;

// The run of the paint drawn over the clear layer at the bottom of its stack, which the caller holds (svg_paint.c).
// Each layer of the run opens at its first shape and closes past its last. The answer is REDDO2D_READ, or a refusal at
// `refused_shape`
unsigned int svg_paint_run(SvgPaint *paint);
// a paint inside `outer` into `inner`, which shares the room of `outer`, with an empty stack
void svg_paint_nested(const SvgPaint *outer, SvgPaint *inner);
// The cover of `outline`, in the pixels of the paint, by `rule`, into the cover of the paint at its box. The box goes
// into `box`, left, top, width and height, inside the part that the paint writes. The answer is 0 for an empty box
unsigned int svg_paint_cover_made(SvgPaint *paint, VectorOutline *outline, unsigned int rule, int *box);

// a clear cell of the pixels of a layer of the paint, NULL where the pool has none (svg_layer.c)
embed_u32 *svg_layer_cell(const SvgPaint *paint);
// The layer `layer` opened over the stack of the paint. The answer is REDDO2D_READ, REDDO2D_RANGE past
// REDDO2D_SVG_LAYERS, or REDDO2D_NO_CELL
unsigned int svg_paint_layer_opened(SvgPaint *paint, unsigned int layer);
// The layer at the top of the stack put through its clip, its mask and its viewport. Then it goes over the layer under
// it at its opacity, and its cell goes back to the pool. The answer is REDDO2D_READ, or the refusal of its clip or mask
unsigned int svg_paint_layer_closed(SvgPaint *paint);
// each pixel of `pixels` outside the box x, y, width and height, through `to_pixels`, cleared, and each at its edge cut
void svg_box_clipped(SvgPaint *paint, embed_u32 *pixels, const float *box, VectorTransform to_pixels);
// each row of `pixels` that the paint writes, times `share` of 0 to 255, put over the same row of `under`
void svg_layer_over(const SvgPaint *paint, const embed_u32 *pixels, embed_u32 *under, embed_u32 share);

// The filter that the url names applied to `pixels`, the layer of the target (svg_filter.c). A url that names no filter
// applies nothing. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a primitive or a value
unsigned int svg_filter_applied(SvgPaint *paint, const SvgTarget *target, Reddo2dXmlPiece url, embed_u32 *pixels);

// The markers of the shape at its vertices, over the layer at the top of the stack, through `to_pixels` (svg_marker.c).
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a value or of a paint inside
unsigned int svg_markers_painted(SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels);

// A pattern ready to paint. Its tile of pixels, multiplied by their alpha, is in a cell of the temporary tier, NULL
// where the pattern paints nothing. Then come the size of the tile, and the transform from the pixels of the paint to
// the tile. `smooth` is 1 for an image, which mixes the pixels round each place and does not repeat
typedef struct
{
    embed_u32 *tile;
    unsigned int width;
    unsigned int height;
    VectorTransform inverse;
    unsigned int smooth;
} SvgPattern;

// The lanes of a share from 0 to 256 of `second` and the rest of `first`. A lane holds 255 times 256 and the half at
// most, and no lane carries into the next
EMBED_INLINE unsigned long long svg_lanes_mixed(unsigned long long first, unsigned long long second, embed_u32 share)
{
    return (((first * (256u - share)) + (second * share) + SVG_LANE_HALF) >> 8u) & SVG_LANES;
}

// the pixel of a share from 0 to 256 of `second` and the rest of `first`
EMBED_INLINE embed_u32 svg_pixels_mixed(embed_u32 first, embed_u32 second, embed_u32 share)
{
    return svg_lanes_packed(svg_lanes_mixed(svg_lanes(first), svg_lanes(second), share));
}

// the whole part of `place`, rounded down, of a place far inside the range of an int
EMBED_INLINE int svg_floor(float place)
{
    const int whole = (int)place;
    return whole - ((place < (float)whole) ? 1 : 0);
}

// the column or the row `whole` of a tile whose last one is `last`: a place past an edge takes the pixel at the edge
EMBED_INLINE size_t svg_tile_kept(int whole, int last)
{
    const int above = (whole < 0) ? 0 : whole;
    // the place is 0 or more after the first bound
    return (size_t)((above < last) ? above : last);
}

// The lanes of a tile at the place x, y of the tile, which mixes the four pixels round it. A place past an edge takes
// the pixel at the edge
EMBED_INLINE unsigned long long svg_tile_mixed(const SvgPattern *pattern, float across, float down)
{
    // the place lies on the tile or a step past it, far inside the range of an int
    const float place_x = arith_min_f32(arith_max_f32(across - 0.5f, -1.0f), (float)pattern->width);
    const float place_y = arith_min_f32(arith_max_f32(down - 0.5f, -1.0f), (float)pattern->height);
    const int column = svg_floor(place_x);
    const int row = svg_floor(place_y);
    const int last_x = (int)pattern->width - 1;
    const int last_y = (int)pattern->height - 1;
    // a part of a pixel is a share from 0 to 256
    const embed_u32 share_x = (embed_u32)(((place_x - (float)column) * 256.0f) + 0.5f);
    const embed_u32 share_y = (embed_u32)(((place_y - (float)row) * 256.0f) + 0.5f);
    const embed_u32 *const upper = pattern->tile + (svg_tile_kept(row, last_y) * pattern->width);
    const embed_u32 *const lower = pattern->tile + (svg_tile_kept(row + 1, last_y) * pattern->width);
    const size_t left = svg_tile_kept(column, last_x);
    const size_t right = svg_tile_kept(column + 1, last_x);
    const unsigned long long above = svg_lanes_mixed(svg_lanes(upper[left]), svg_lanes(upper[right]), share_x);
    const unsigned long long below = svg_lanes_mixed(svg_lanes(lower[left]), svg_lanes(lower[right]), share_x);
    return svg_lanes_mixed(above, below, share_y);
}

// A pattern to make. It holds the paint, the shape, the id that its paint names, and the box of the shape in its units.
// Then come the transform from those units to the pixels of the paint, and the pattern that the call makes
typedef struct
{
    SvgPaint *paint;
    const Reddo2dSvgShape *shape;
    Reddo2dXmlPiece url;
    const float *box;
    VectorTransform to_pixels;
    SvgPattern *pattern;
} SvgPatternCtx;

// The image of the shape as a smooth pattern through `to_pixels`, and the box that it fills in the units of the shape
// (svg_image.c). The caller gives the cell of the tile back, and a tile of NULL draws nothing. The answer is
// REDDO2D_READ, or a refusal of the image as reddo2d_svg_painted gives it
unsigned int svg_image_made(const SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels,
                            SvgPattern *pattern, float *box);
// The pattern that the url names, with its tile painted, for the shape (svg_pattern.c). The caller gives the cell of
// the tile back. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN where the url names no pattern, or a refusal
unsigned int svg_pattern_made(const SvgPatternCtx *args);
// the pixel of the tile under the middle of the pixel x, y of the paint
EMBED_INLINE embed_u32 svg_pattern_color(const SvgPattern *pattern, float x, float y)
{
    const VectorTransform *const inverse = &pattern->inverse;
    const float pixel_x = x + 0.5f;
    const float pixel_y = y + 0.5f;
    const float across = (inverse->scale_x * pixel_x) + (inverse->skew_x * pixel_y) + inverse->move_x;
    const float down = (inverse->skew_y * pixel_x) + (inverse->scale_y * pixel_y) + inverse->move_y;
    if (pattern->smooth == 1u)
    {
        return svg_lanes_packed(svg_tile_mixed(pattern, across, down));
    }
    const float width = (float)pattern->width;
    const float height = (float)pattern->height;
    const float tile_x = across - (width * arith_floor_f32(across / width));
    const float tile_y = down - (height * arith_floor_f32(down / height));
    // a place inside the tile, a whole step past its last pixel at most
    const unsigned int column = (unsigned int)tile_x;
    const unsigned int row = (unsigned int)tile_y;
    const unsigned int place_x = (column < pattern->width) ? column : (pattern->width - 1u);
    const unsigned int place_y = (row < pattern->height) ? row : (pattern->height - 1u);
    return pattern->tile[(place_y * pattern->width) + place_x];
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
