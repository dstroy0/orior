// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg.h: the art of reddo2d as SVG. The read of the XML gives the elements (xml.h). This header gives the read of the
// values of their attributes and of their style: colors, paints, transforms, lists of numbers, and lengths. It also
// gives the cascade of the style of each element, and the document: the shapes that draw, and their groups by name.
// Last it gives the paint of the shapes into a raster.
//
// A value is a piece of the text of the file, which the caller holds. The byte after a piece must be a byte that no
// number holds, as a quote, a `;` or a `}` is. A read refuses a number that runs past its piece (svg_color.c,
// svg_value.c, svg_sheet.c, svg_style.c, svg_property.c, svg_document.c, svg_element.c, svg_shape.c, svg_outline.c,
// svg_gradient.c, svg_paint.c)
#ifndef REDDO2D_SVG_H
#define REDDO2D_SVG_H
#include "../../graphics/font/font.h"
#include "../../graphics/font/font_program.h"
#include "../../graphics/raster/raster.h"
#include "../../graphics/vector/vector.h"
#include "chain.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "png_art.h"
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

// ---- style ----

typedef struct Reddo2dSvgStyleCfg Reddo2dSvgStyleCfg;

// the classes of one selector at most
#define REDDO2D_SVG_CLASSES 4u

// the anchors of a text: its start, its middle or its end at its place
#define REDDO2D_SVG_ANCHOR_START 0u
#define REDDO2D_SVG_ANCHOR_MIDDLE 1u
#define REDDO2D_SVG_ANCHOR_END 2u

// A rule of a `<style>` sheet with one selector. It holds the type of the element, empty for any type, and its id and
// classes, each empty where the selector names none. Then the weight of the selector, and the place of the rule in the
// sheet. Last comes the text of its declarations between its brackets
typedef struct
{
    Reddo2dXmlPiece type;
    Reddo2dXmlPiece id;
    Reddo2dXmlPiece classes[REDDO2D_SVG_CLASSES];
    unsigned int class_count;
    unsigned int weight;
    unsigned int order;
    Reddo2dXmlPiece declarations;
} Reddo2dSvgRule;

// The style of a node after the cascade. A url of a clip, a mask, a filter or a marker is the id that it names, empty
// for none. The stop and flood colors are paints of a color or of currentColor. `shown` is 0 for `display: none`, and
// `visible` is 0 for `visibility: hidden` or `collapse`. `overflow_hidden` is 1 where a viewport clips what it holds.
//
// `mask_alpha` is 1 where a mask takes the alpha of what it holds, and 0 where it takes the luminance. `filters_srgb`
// is 1 where a filter works on the colors of sRGB, and 0 where it works on linear colors. `image_pixelated` is 1
// where an image takes the nearest pixel, and 0 where it mixes the pixels round each place
typedef struct
{
    Reddo2dSvgPaint fill;
    Reddo2dSvgPaint stroke;
    Reddo2dSvgPaint stop_color;
    Reddo2dSvgPaint flood_color;
    embed_u32 color;
    float opacity;
    float fill_opacity;
    float stroke_opacity;
    float stop_opacity;
    float flood_opacity;
    float stroke_width;
    float miter_limit;
    float dash_offset;
    float dashes[VECTOR_DASHES];
    unsigned int dash_count;
    unsigned int cap;
    unsigned int join;
    unsigned int fill_rule;
    unsigned int clip_rule;
    unsigned int shown;
    unsigned int visible;
    unsigned int overflow_hidden;
    unsigned int mask_alpha;
    unsigned int filters_srgb;
    unsigned int image_pixelated;
    float font_size;
    unsigned int font_weight;
    unsigned int font_italic;
    unsigned int text_anchor;
    Reddo2dXmlPiece font_family;
    Reddo2dXmlPiece clip_path;
    Reddo2dXmlPiece mask; // NOSONAR
    Reddo2dXmlPiece filter;
    Reddo2dXmlPiece marker_start;
    Reddo2dXmlPiece marker_mid;
    Reddo2dXmlPiece marker_end;
} Reddo2dSvgStyle;

// The most rules that the `<style>` elements of `xml_read` can hold, one for each selector, into `count_out`
void reddo2d_svg_rules_counted(const Reddo2dSvgStyleCfg *args);
// The rules of the `<style>` elements of `xml_read` into `rules`, `rules_room` at most, and their count into
// `count_out`. They go in the order of their weight, then of their place, through a cell from `owner`. A rule at a
// keyword of the sheet, as `@media` is, goes by. The answer is REDDO2D_READ, or one of these refusals at the line in
// `line_out`:
// - REDDO2D_UNKNOWN for a selector with a part past a type, a class and an id, as a space or a `>` is.
// - REDDO2D_BLOCK for a rule or a comment that does not close.
// - REDDO2D_TABLE_FULL where the table has no room, and REDDO2D_NO_CELL where the pool has no cell for the sort.
unsigned int reddo2d_svg_sheet_read(const Reddo2dSvgStyleCfg *args);
// The style of each node of `xml_read` into `styles`, one for each node, after the cascade of the sheet's
// `rules_read`. A node takes its presentation attributes, then the rules it matches, then its `style` attribute. A
// property that inherits takes the value of the parent where the node gives none. A % of a stroke is of `reference`.
// A property that SVG does not hold goes by. The answer is REDDO2D_READ, or a refusal of a value at the line in
// `line_out`: REDDO2D_UNKNOWN, REDDO2D_NUMBER, REDDO2D_WORD_COUNT, or REDDO2D_RANGE
unsigned int reddo2d_svg_styled(const Reddo2dSvgStyleCfg *args);

struct Reddo2dSvgStyleCfg
{
    const Reddo2dXml *xml_read;
    unsigned int *count_out;
    Reddo2dSvgRule *rules;
    unsigned int rules_room;
    const Reddo2dSvgRule *rules_read;
    unsigned int rules_count;
    const CellOwner *owner;
    Reddo2dSvgStyle *styles;
    float reference;
    unsigned int *line_out;
};

typedef struct
{
    void (*rules_counted)(const Reddo2dSvgStyleCfg *args);
    unsigned int (*sheet_read)(const Reddo2dSvgStyleCfg *args);
    unsigned int (*styled)(const Reddo2dSvgStyleCfg *args);
} Reddo2dSvgStyleNs;
EMBED_TABLE_LAYOUT(Reddo2dSvgStyleNs, rules_counted, sheet_read, styled);
EMBED_TABLE_STORAGE Reddo2dSvgStyleNs reddo2d_svg_style EMBED_UNUSED = {
    .rules_counted = reddo2d_svg_rules_counted,
    .sheet_read = reddo2d_svg_sheet_read,
    .styled = reddo2d_svg_styled,
};

// ---- document ----

typedef struct Reddo2dSvgDocumentCfg Reddo2dSvgDocumentCfg;

// The elements inside one another at most in a walk, with the elements of each `use`. Then the `use` elements inside
// one another at most
#define REDDO2D_SVG_DEPTH 64u
#define REDDO2D_SVG_USES 16u

// The size of the top `svg` where it gives no width or height and no viewBox, as CSS gives an object
#define REDDO2D_SVG_WIDTH 300.0f
#define REDDO2D_SVG_HEIGHT 150.0f

// the kinds of a shape: the elements that draw
#define REDDO2D_SVG_PATH 0u
#define REDDO2D_SVG_RECT 1u
#define REDDO2D_SVG_CIRCLE 2u
#define REDDO2D_SVG_ELLIPSE 3u
#define REDDO2D_SVG_LINE 4u
#define REDDO2D_SVG_POLYLINE 5u
#define REDDO2D_SVG_POLYGON 6u
#define REDDO2D_SVG_TEXT 7u
#define REDDO2D_SVG_IMAGE 8u

// A shape of the document, in the order that it draws. It holds its kind, its element, and its group, REDDO2D_NONE
// for none. Its transform takes its units to the pixels of the top `svg`. Its numbers are in units:
// - a rect: x, y, width, height, rx and ry, each corner radius at half the side at most.
// - a circle: cx, cy and r. An ellipse: cx, cy, rx and ry. A line: x1, y1, x2 and y2.
// - an image: x, y, width and height. Then 1 where the file gives the width and 1 where it gives the height, else 0
//   for auto.
// - a run of the characters of a text: x, y, dx and dy. Then what gives x and what gives y: 0 for none, 1 for a
//   `tspan`, and 2 for a `text`, whose first run it is.
//
// `data` is the `d` of a path, or the `points` of a polyline or a polygon. It is the href of an image, or the
// characters of a run with their entities. `node` is the node of the run of text for a run. Last come the size of
// the viewport round the shape, and its style after the cascade. The opacity of the style is what the paint applies to
// the shape alone, 1 where a layer of the shape holds it
typedef struct
{
    unsigned int kind;
    unsigned int node;
    unsigned int group;
    VectorTransform transform;
    float numbers[6];
    Reddo2dXmlPiece data;
    float viewport_width;
    float viewport_height;
    Reddo2dSvgStyle style;
} Reddo2dSvgShape;

// A group: an element that draws, with an id. Its name is the chain of the ids of its groups, top first, then its own
// id. Its shapes are the run of shapes from `first_shape`. Its parent is a group, REDDO2D_NONE for none
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int node;
    unsigned int parent;
    unsigned int first_shape;
    unsigned int shapes;
} Reddo2dSvgGroup;

// A layer: an element whose shapes the paint draws apart, then puts over what is under them as one. An element opens
// one for an opacity below 1, a clip, a mask, a filter, or a viewport that clips. A shape alone opens one where its
// opacity is below 1 and it has both a fill and a stroke. A layer holds:
// - its element, the run of its shapes, and its parent layer, REDDO2D_NONE for none.
// - its opacity, and the ids of its clip, its mask and its filter, each empty for none.
// - `clips`, 1 where its viewport clips to `box`, x, y, width and height through `box_transform`.
// - the transform of the units of its element, and the size of the viewport round the element.
typedef struct
{
    unsigned int node;
    unsigned int first_shape;
    unsigned int shapes;
    unsigned int parent;
    float opacity;
    Reddo2dXmlPiece clip_path;
    Reddo2dXmlPiece mask; // NOSONAR
    Reddo2dXmlPiece filter;
    unsigned int clips;
    float box[4];
    VectorTransform box_transform;
    VectorTransform transform;
    float viewport_width;
    float viewport_height;
} Reddo2dSvgLayer;

// the kinds of a resource
#define REDDO2D_SVG_CLIP 0u
#define REDDO2D_SVG_MASK 1u
#define REDDO2D_SVG_PATTERN 2u
#define REDDO2D_SVG_MARKER 3u
#define REDDO2D_SVG_FILTER 4u

// A resource: a clipPath, a mask, a pattern, a marker or a filter, whose children draw only where a url names it. It
// holds its element and its kind, the run of its shapes, and the run of its layers. Last comes the style of its
// element. A filter has no shapes, and its primitives take the style of its element as the style of their parent. The
// units of its shapes are the units of the resource, and the paint puts them where the url needs them
typedef struct
{
    unsigned int node;
    unsigned int kind;
    unsigned int first_shape;
    unsigned int shapes;
    unsigned int first_layer;
    unsigned int layers;
    Reddo2dSvgStyle style;
} Reddo2dSvgResource;

// an id of an element of the file: its bytes in the text of the file, its length, and its element
typedef struct
{
    const char *id;
    unsigned int length;
    unsigned int node;
} Reddo2dSvgId;

// A document as the read gives it. It holds the file and its sheet, and the size in pixels of the top `svg`. Then come
// its shapes, its layers in the order that they open, and its groups. Then come its resources in the order of their
// elements. Last come the names of the groups in their order, and the ids of the file in their order.
//
// The first `shapes_drawn` shapes draw from the top `svg`, and the runs of the resources come after them. Each table is
// the caller's, with its count and its room. The names have the room of the groups.
//
// `points_most` is the most points that the outline of one of the shapes can have, and `stroke_points_most` that of a
// stroke. The read counts them once, and each paint takes its room at those counts
typedef struct
{
    const Reddo2dXml *xml;
    const Reddo2dSvgRule *rules;
    unsigned int rules_count;
    float width;
    float height;
    Reddo2dSvgShape *shapes;
    unsigned int shapes_count;
    unsigned int shapes_room;
    unsigned int shapes_drawn;
    Reddo2dSvgLayer *layers;
    unsigned int layers_count;
    unsigned int layers_room;
    Reddo2dSvgResource *resources;
    unsigned int resources_count;
    unsigned int resources_room;
    Reddo2dSvgGroup *groups;
    unsigned int groups_count;
    unsigned int groups_room;
    Reddo2dNameKey *names;
    Reddo2dSvgId *ids;
    unsigned int ids_count;
    unsigned int ids_room;
    unsigned int points_most;
    unsigned int stroke_points_most;
} Reddo2dSvgDocument;

// The shapes, the layers, the resources, the groups and the ids that a read of `xml_read` gives. They go into
// `shapes_out`, `layers_out`, `resources_out`, `groups_out` and `ids_out`. The call walks the elements as the read
// does, with cells from `owner` that it gives back. The answer is the answer that the read gives.
//
// The read fills the tables of `document` and puts the names and the ids in their order. The walk goes from the top
// `svg` in the order of the file, and takes the style of each element through the sheet's `rules_read`. A `use` draws
// the element that it names, with the `use` as its parent. A `symbol` draws only through a `use`, and a `switch` draws
// its first child that SVG can draw.
//
// Each element that does not draw, as `defs` is, goes by with its children. So does an element with `display: none`.
// Then a walk of each resource gives its run, from the style of the elements round it. A clipPath holds only shapes
// and `use` elements that name a shape. The answer is REDDO2D_READ, or a refusal at the line in `line_out`:
// - REDDO2D_UNKNOWN for a top element that is not `svg`, or an href that is not of the form #id.
// - REDDO2D_NAME_UNKNOWN for an href that names no element, and REDDO2D_TWICE for an id or a name that comes twice.
// - REDDO2D_RANGE past REDDO2D_SVG_DEPTH or REDDO2D_SVG_USES, or for a `use` inside what it names.
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES, and REDDO2D_TABLE_FULL past a room or REDDO2D_SHAPES.
// - the refusal of a value, as the style and the values give it, and REDDO2D_NO_CELL where the pool has no cell.
unsigned int reddo2d_svg_document_counted(const Reddo2dSvgDocumentCfg *args);
unsigned int reddo2d_svg_document_read(const Reddo2dSvgDocumentCfg *args);
// The group of `document_read` whose name is `name`, by a binary search, REDDO2D_NONE where none has it. Then the
// element whose id is the `length` bytes at `id`, REDDO2D_NONE where none has it
unsigned int reddo2d_svg_document_group(const Reddo2dSvgDocumentCfg *args);
unsigned int reddo2d_svg_document_id(const Reddo2dSvgDocumentCfg *args);

struct Reddo2dSvgDocumentCfg
{
    const Reddo2dXml *xml_read;
    const Reddo2dSvgRule *rules_read;
    unsigned int rules_count;
    Reddo2dSvgDocument *document;
    const Reddo2dSvgDocument *document_read;
    unsigned int *shapes_out;
    unsigned int *layers_out;
    unsigned int *resources_out;
    unsigned int *groups_out;
    unsigned int *ids_out;
    const CellOwner *owner;
    unsigned int *line_out;
    const char *name;
    const char *id;
    unsigned int length;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dSvgDocumentCfg *args);
    unsigned int (*read)(const Reddo2dSvgDocumentCfg *args);
    unsigned int (*group)(const Reddo2dSvgDocumentCfg *args);
    unsigned int (*id)(const Reddo2dSvgDocumentCfg *args);
} Reddo2dSvgDocumentNs;
EMBED_TABLE_LAYOUT(Reddo2dSvgDocumentNs, counted, read, group, id);
EMBED_TABLE_STORAGE Reddo2dSvgDocumentNs reddo2d_svg_document EMBED_UNUSED = {
    .counted = reddo2d_svg_document_counted,
    .read = reddo2d_svg_document_read,
    .group = reddo2d_svg_document_group,
    .id = reddo2d_svg_document_id,
};

// ---- paint ----

typedef struct Reddo2dSvgPaintCfg Reddo2dSvgPaintCfg;

// The points of the outline of one shape at most, and the points and the contours of the outline of its stroke at
// most. Then the stops of a gradient at most, and the layers open at once in a paint at most. Last come the
// primitives of a filter at most, and the pixels of an image at most
#define REDDO2D_SVG_POINTS 65536u
#define REDDO2D_SVG_STROKE_POINTS 262144u
#define REDDO2D_SVG_CONTOURS 65536u
#define REDDO2D_SVG_STOPS 64u
#define REDDO2D_SVG_LAYERS 16u
#define REDDO2D_SVG_PRIMITIVES 16u
#define REDDO2D_SVG_IMAGE_PIXELS REDDO2D_PNG_PIXELS

// The shapes of `document_read` from `first_shape`, `shapes` of them, painted over `raster`. `transform` takes the
// pixels of the document to the pixels of the raster. A shape draws its fill, then its stroke, each through its paint:
// a color, or a linear or radial gradient that its url names. A url that names no gradient takes the paint after it.
//
// An image draws a PNG. `images` holds the raster of the href of each image shape at the place of the shape, EMBED_NULL
// for none, and `images` can be EMBED_NULL. An href of a data url in base64 needs no raster.
//
// A text draws each character from the first program of `programs` that its font-family names and that holds the
// character, then from the code face `face`. `programs` holds `programs_count` programs in the order of their names,
// and `face` can be EMBED_NULL. A space that no font holds moves half an em. A font-weight widens the pen of a program,
// and an italic slants each glyph. An image between its pixels goes by `smoothing`, a word of RASTER_SMOOTHED
// (raster_smooth.h), 0 for none. An image that the file makes pixelated keeps its own.
//
// The pixels of `raster` are straight, or multiplied by their alpha where `premultiplied` is 1. The paint leaves them
// in the same form.
//
// Where `room` is not EMBED_NULL, it holds the bytes that reddo2d_svg_room gives for the document and the raster. The
// paint then takes no cell for its outlines, its cover or its row. Its first layer is the raster itself. The raster has
// clear pixels alone inside its clip, and `premultiplied` is 1. The clip of the raster bounds the paint, and a small
// clip makes it fast.
//
// Where `reach_out` is not EMBED_NULL, it takes a box: its left, its top, its right and its bottom. The paint writes no
// pixel outside of it. A right of 0 is no box.
//
// A layer of the run draws apart and goes over what is under it at its opacity. The cells that the paint takes come
// from `owner`, and the paint gives each back. The answer is REDDO2D_READ, or a refusal at the shape in `shape_out`:
// - REDDO2D_TABLE_FULL for an outline past its bound, and REDDO2D_RANGE for layers past REDDO2D_SVG_LAYERS.
// - the refusal of a value of a gradient, and REDDO2D_NO_CELL where the pool has no cell.
// - REDDO2D_NAME_UNKNOWN for an image with no raster, and REDDO2D_UNKNOWN for a data url that is not a PNG in base64.
// - REDDO2D_NUMBER for a PNG that does not read, and REDDO2D_RANGE for one past REDDO2D_SVG_IMAGE_PIXELS.
// - REDDO2D_NAME_UNKNOWN for a character that no font holds, and REDDO2D_UNKNOWN for a text that is not UTF-8 or an
//   entity that names no character.
unsigned int reddo2d_svg_painted(const Reddo2dSvgPaintCfg *args);

struct Reddo2dSvgPaintCfg
{
    const Reddo2dSvgDocument *document_read;
    Raster *raster;
    VectorTransform transform;
    unsigned int first_shape;
    unsigned int shapes;
    const Raster *const *images;
    const FontProgram *const *programs;
    unsigned int programs_count;
    const Font *face;
    const CellOwner *owner;
    unsigned int *shape_out;
    unsigned int premultiplied;
    void *room;
    float *box_out;
    unsigned int smoothing;
    unsigned int *reach_out;
};

// The box of the run of shapes through `transform`, x, y, width and height into `box_out` (svg_paint.c). It holds the
// fills and the strokes that the paint draws. A text and a layer add nothing to it. The box is all 0 where the run
// draws nothing. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or REDDO2D_TABLE_FULL for an outline past its room
unsigned int reddo2d_svg_boxed(const Reddo2dSvgPaintCfg *args);

// the bytes of the room of a paint of `document` over a raster of `width` by `height` pixels (svg_paint.c)
unsigned long long reddo2d_svg_room(const Reddo2dSvgDocument *document, unsigned int width, unsigned int height);

#endif
