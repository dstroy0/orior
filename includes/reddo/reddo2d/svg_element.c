// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_element.c: one step of the walk of an SVG document, at one element. An element is a row of a table in the order
// of the names, which a binary search finds (svg_style.c). An element with no row does not draw. The step takes the
// style, the transform and the group of the element. A container opens on the stack of the walk, and a shape goes in
// the table of shapes (svg_shape.c).
//
// An `svg` and a `symbol` set a viewport, and a viewBox maps their units into it as preserveAspectRatio gives. A `use`
// moves by its x and y, and its frame opens the element that it names (svg_document.c). A resource draws only in its
// own walk, where it opens at the units of the resource
#include "../../base/arith/arith.h"
#include "svg_internal.h"

// the kinds of an element in the walk
#define ELEMENT_NONE 0u
#define ELEMENT_GROUP 1u
#define ELEMENT_SVG 2u
#define ELEMENT_SYMBOL 3u
#define ELEMENT_SWITCH 4u
#define ELEMENT_USE 5u
#define ELEMENT_SHAPE 6u
#define ELEMENT_RESOURCE 7u
#define ELEMENT_TEXT 8u
#define ELEMENT_TSPAN 9u

// an element that draws: its name, its kind in the walk, and the kind of its shape or its resource
typedef struct
{
    const char *name;
    unsigned int kind;
    unsigned int shape;
} ElementRow;

#define ELEMENT_ROWS 21u
static const ElementRow s_elements[ELEMENT_ROWS] = {
    {"a", ELEMENT_GROUP, 0u},
    {"circle", ELEMENT_SHAPE, REDDO2D_SVG_CIRCLE},
    {"clipPath", ELEMENT_RESOURCE, REDDO2D_SVG_CLIP},
    {"ellipse", ELEMENT_SHAPE, REDDO2D_SVG_ELLIPSE},
    {"filter", ELEMENT_RESOURCE, REDDO2D_SVG_FILTER},
    {"g", ELEMENT_GROUP, 0u},
    {"image", ELEMENT_SHAPE, REDDO2D_SVG_IMAGE},
    {"line", ELEMENT_SHAPE, REDDO2D_SVG_LINE},
    {"marker", ELEMENT_RESOURCE, REDDO2D_SVG_MARKER},
    {"mask", ELEMENT_RESOURCE, REDDO2D_SVG_MASK},
    {"path", ELEMENT_SHAPE, REDDO2D_SVG_PATH},
    {"pattern", ELEMENT_RESOURCE, REDDO2D_SVG_PATTERN},
    {"polygon", ELEMENT_SHAPE, REDDO2D_SVG_POLYGON},
    {"polyline", ELEMENT_SHAPE, REDDO2D_SVG_POLYLINE},
    {"rect", ELEMENT_SHAPE, REDDO2D_SVG_RECT},
    {"svg", ELEMENT_SVG, 0u},
    {"switch", ELEMENT_SWITCH, 0u},
    {"symbol", ELEMENT_SYMBOL, 0u},
    {"text", ELEMENT_TEXT, REDDO2D_SVG_TEXT},
    {"tspan", ELEMENT_TSPAN, REDDO2D_SVG_TEXT},
    {"use", ELEMENT_USE, 0u},
};

// the places of the parts of a word of preserveAspectRatio, such as xMidYMax
#define ELEMENT_ALIGN_BYTES 8u
#define ELEMENT_ALIGN_Y 4u

// the row of the element whose name is the piece, by a binary search, EMBED_NULL where none has it
static const ElementRow *element_row_found(const char *text, Reddo2dXmlPiece name)
{
    unsigned int low = 0u;
    unsigned int high = ELEMENT_ROWS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = svg_order(s_elements[middle].name, text, name);
        if (order == 0)
        {
            return &s_elements[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

unsigned int svg_step_length(const SvgStep *step, const char *name, float reference, float *length, unsigned int *found)
{
    const SvgWalk *const walk = step->walk;
    const SvgAttribute attribute = svg_attribute(walk->xml, walk->node, name);
    const Reddo2dXmlPiece value = svg_trimmed(walk->xml->text, attribute.value);
    const unsigned int given = ((attribute.found == 1u) && !svg_is(walk->xml->text, value, "auto")) ? 1u : 0u;
    if (found != EMBED_NULL)
    {
        *found = given;
    }
    step->walk->refused_at = (given == 1u) ? value.at : step->walk->refused_at;
    return (given == 1u)
               ? EMBED_CALL(reddo2d_svg_length, Reddo2dSvgValueCfg, .text = walk->xml->text, .piece = value,
                            .reference = reference, .font_size = step->open->style.font_size, .length_out = length)
               : REDDO2D_READ;
}

// the transform of the element, after the transform of the open element round it
static unsigned int element_transform(const SvgStep *step)
{
    SvgWalk *const walk = step->walk;
    const SvgAttribute attribute = svg_attribute(walk->xml, walk->node, "transform");
    VectorTransform own = SVG_IDENTITY;
    walk->refused_at = attribute.value.at;
    const unsigned int answer = (attribute.found == 1u)
                                    ? EMBED_CALL(reddo2d_svg_transform, Reddo2dSvgValueCfg, .text = walk->xml->text,
                                                 .piece = attribute.value, .transform_out = &own)
                                    : REDDO2D_READ;
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = step->top->transform, .then = own,
               .transform_out = &step->open->transform);
    return answer;
}

// the transform of the element moved after it by `x` across and `y` down, in its own units
static void element_moved(const SvgStep *step, float x, float y)
{
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = step->open->transform,
               .then = (VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f, .move_x = x, .move_y = y},
               .transform_out = &step->open->transform);
}

// The group of the element, where it has an id: its name, the chain of the open element and the id. The top `svg` and
// what a `use` names open no group, as the `use` stands for it. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or
// REDDO2D_TABLE_FULL
static unsigned int element_group_opened(const SvgStep *step)
{
    SvgWalk *const walk = step->walk;
    SvgOpen *const open = step->open;
    const SvgOpen *const top = step->top;
    open->group = top->group;
    open->own_group = 0u;
    open->chain_length = top->chain_length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = open->chain, .src = top->chain, .bytes = REDDO2D_CHAIN_BYTES);
    const Reddo2dXmlPiece id = svg_trimmed(walk->xml->text, svg_attribute(walk->xml, walk->node, "id").value);
    if ((walk->node == walk->root) || (step->instance == 1u) || (id.length == 0u) || (walk->resource != REDDO2D_NONE))
    {
        return REDDO2D_READ;
    }
    const unsigned int dot = (top->chain_length != 0u) ? 1u : 0u;
    const unsigned int length = top->chain_length + dot + id.length;
    const unsigned int room = (walk->store == 1u) ? walk->document->groups_room : REDDO2D_SHAPES;
    walk->refused_at = id.at;
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    if (walk->groups_count >= room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if (dot == 1u)
    {
        open->chain[top->chain_length] = '.';
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = open->chain + top->chain_length + dot, .src = walk->xml->text + id.at,
               .bytes = id.length);
    open->chain[length] = 0;
    open->chain_length = length;
    if (walk->store == 1u)
    {
        Reddo2dSvgGroup *const group = &walk->document->groups[walk->groups_count];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = group->name, .src = open->chain, .bytes = REDDO2D_CHAIN_BYTES);
        group->node = walk->node;
        group->parent = top->group;
        group->first_shape = walk->shapes_count;
        group->shapes = 0u;
    }
    open->group = walk->groups_count;
    open->own_group = 1u;
    walk->groups_count += 1u;
    return REDDO2D_READ;
}

// the place of `Min`, `Mid` or `Max` at `bytes` along its side: 0, 1 or 2, REDDO2D_NONE for another
static unsigned int element_align(const char *bytes)
{
    const int least = EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "Min", .bytes = 3u) == 0;
    const int middle = EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "Mid", .bytes = 3u) == 0;
    const int most = EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "Max", .bytes = 3u) == 0;
    return least ? 0u : (middle ? 1u : (most ? 2u : REDDO2D_NONE));
}

unsigned int svg_view_box_mapped(const char *text, Reddo2dXmlPiece aspect, float width, float height, const float *box,
                                 VectorTransform *map)
{
    Reddo2dXmlPiece rest = svg_trimmed(text, aspect);
    unsigned int align_x = 1u;
    unsigned int align_y = 1u;
    unsigned int each = 0u;
    unsigned int slice = 0u;
    for (unsigned int word_at = 0u; rest.length != 0u; word_at += 1u)
    {
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + rest.at,
                                                             .cap = rest.length, .other = SVG_BLANKS);
        const Reddo2dXmlPiece word = {.at = rest.at, .length = length};
        const int aligned = (length == ELEMENT_ALIGN_BYTES) && (text[word.at] == 'x') &&
                            (text[word.at + ELEMENT_ALIGN_Y] == 'Y') &&
                            (element_align(text + word.at + 1u) != REDDO2D_NONE) &&
                            (element_align(text + word.at + ELEMENT_ALIGN_Y + 1u) != REDDO2D_NONE);
        const int known = aligned || svg_is(text, word, "none") || svg_is(text, word, "meet") ||
                          svg_is(text, word, "slice") || ((word_at == 0u) && svg_is(text, word, "defer"));
        if (!known)
        {
            return REDDO2D_UNKNOWN;
        }
        align_x = aligned ? element_align(text + word.at + 1u) : align_x;
        align_y = aligned ? element_align(text + word.at + ELEMENT_ALIGN_Y + 1u) : align_y;
        each = svg_is(text, word, "none") ? 1u : each;
        slice = svg_is(text, word, "slice") ? 1u : slice;
        rest = svg_trimmed(text, (Reddo2dXmlPiece){.at = rest.at + length, .length = rest.length - length});
    }
    float scale_x = width / box[2];
    float scale_y = height / box[3];
    const float least = (scale_x < scale_y) ? scale_x : scale_y;
    const float most = (scale_x < scale_y) ? scale_y : scale_x;
    scale_x = (each == 1u) ? scale_x : ((slice == 1u) ? most : least);
    scale_y = (each == 1u) ? scale_y : ((slice == 1u) ? most : least);
    // the alignment takes 0, a half or all of the space that the box leaves
    const float move_x = ((float)align_x * (width - (box[2] * scale_x)) / 2.0f) - (box[0] * scale_x);
    const float move_y = ((float)align_y * (height - (box[3] * scale_y)) / 2.0f) - (box[1] * scale_y);
    *map = (VectorTransform){.scale_x = scale_x, .scale_y = scale_y, .move_x = move_x, .move_y = move_y};
    return REDDO2D_READ;
}

// The map of the viewBox `box` into a viewport `width` by `height`, as preserveAspectRatio gives it, after the
// transform of the element. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a word that it has no place for
static unsigned int element_box_mapped(const SvgStep *step, float width, float height, const float *box)
{
    const SvgAttribute attribute = svg_attribute(step->walk->xml, step->walk->node, "preserveAspectRatio");
    VectorTransform map = SVG_IDENTITY;
    step->walk->refused_at = svg_trimmed(step->walk->xml->text, attribute.value).at;
    const unsigned int answer = svg_view_box_mapped(step->walk->xml->text, attribute.value, width, height, box, &map);
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = step->open->transform, .then = map,
               .transform_out = &step->open->transform);
    return answer;
}

// The viewport of an `svg` or a `symbol`: its place, its size and its viewBox. The top `svg` takes the size of its
// viewBox, or of an object of CSS, for a size that it does not give. A `use` gives the size of what it names. `drawn`
// takes 0 for a size or a viewBox of 0. The answer is REDDO2D_READ, the answer of a read, or REDDO2D_RANGE below 0
static unsigned int element_viewport(const SvgStep *step, unsigned int *drawn)
{
    SvgWalk *const walk = step->walk;
    SvgOpen *const open = step->open;
    const unsigned int root = walk->node == walk->root;
    const SvgAttribute view_box = svg_attribute(walk->xml, walk->node, "viewBox");
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    unsigned int count = 0u;
    walk->refused_at = view_box.value.at;
    unsigned int answer =
        (view_box.found == 1u)
            ? EMBED_CALL(reddo2d_svg_numbers, Reddo2dSvgValueCfg, .text = walk->xml->text, .piece = view_box.value,
                         .numbers_out = box, .numbers_room = 4u, .count_out = &count)
            : REDDO2D_READ;
    answer = ((answer == REDDO2D_TABLE_FULL) || ((view_box.found == 1u) && (answer == REDDO2D_READ) && (count != 4u)))
                 ? REDDO2D_WORD_COUNT
                 : answer;
    answer = ((answer == REDDO2D_READ) && ((box[2] < 0.0f) || (box[3] < 0.0f))) ? REDDO2D_RANGE : answer;
    const float reference_x = root ? ((count == 4u) ? box[2] : REDDO2D_SVG_WIDTH) : step->top->viewport_width;
    const float reference_y = root ? ((count == 4u) ? box[3] : REDDO2D_SVG_HEIGHT) : step->top->viewport_height;
    float x = 0.0f;
    float y = 0.0f;
    float width = reference_x;
    float height = reference_y;
    answer = ((answer == REDDO2D_READ) && !root) ? svg_step_length(step, "x", reference_x, &x, EMBED_NULL) : answer;
    answer = ((answer == REDDO2D_READ) && !root) ? svg_step_length(step, "y", reference_y, &y, EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "width", reference_x, &width, EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "height", reference_y, &height, EMBED_NULL) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const SvgFrame *const frame = &walk->frames[(walk->frames_count != 0u) ? (walk->frames_count - 1u) : 0u];
    width = ((step->instance == 1u) && (frame->width >= 0.0f)) ? frame->width : width;
    height = ((step->instance == 1u) && (frame->height >= 0.0f)) ? frame->height : height;
    walk->refused_at = step->element->at;
    if ((width < 0.0f) || (height < 0.0f))
    {
        return REDDO2D_RANGE;
    }
    walk->document->width = (root == 1u) ? width : walk->document->width;
    walk->document->height = (root == 1u) ? height : walk->document->height;
    const unsigned int box_drawn = (count != 4u) || ((box[2] > 0.0f) && (box[3] > 0.0f));
    *drawn = ((width > 0.0f) && (height > 0.0f) && (box_drawn == 1u)) ? 1u : 0u;
    element_moved(step, x, y);
    open->viewport_width = (count == 4u) ? box[2] : width;
    open->viewport_height = (count == 4u) ? box[3] : height;
    walk->root_width = (root == 1u) ? open->viewport_width : walk->root_width;
    walk->root_height = (root == 1u) ? open->viewport_height : walk->root_height;
    // the viewport clips in the units of its place, before the viewBox maps into it
    const SvgLayerAsk ask = {.clips = ((root == 0u) && (open->style.overflow_hidden == 1u)) ? 1u : 0u,
                             .box = {0.0f, 0.0f, width, height},
                             .box_transform = open->transform};
    answer = (*drawn == 1u) ? svg_layer_opened(step, &ask) : REDDO2D_READ;
    return ((answer == REDDO2D_READ) && (*drawn == 1u) && (count == 4u)) ? element_box_mapped(step, width, height, box)
                                                                         : answer;
}

// The `use`: the element that its href names, moved by its x and y, opens in a frame on the walk. `drawn` takes 0
// for a `use` with no href. The answer is REDDO2D_READ, the answer of a read, or a refusal of the href
static unsigned int element_use_opened(const SvgStep *step, unsigned int *drawn)
{
    SvgWalk *const walk = step->walk;
    const char *const text = walk->xml->text;
    const SvgAttribute plain = svg_attribute(walk->xml, walk->node, "href");
    const SvgAttribute href = (plain.found == 1u) ? plain : svg_attribute(walk->xml, walk->node, "xlink:href");
    const Reddo2dXmlPiece value = svg_trimmed(text, href.value);
    *drawn = value.length != 0u;
    walk->refused_at = value.at;
    if (value.length == 0u)
    {
        return REDDO2D_READ;
    }
    if ((value.length < 2u) || (text[value.at] != '#'))
    {
        return REDDO2D_UNKNOWN;
    }
    const unsigned int target = svg_id_found(walk->ids, walk->ids_count, text + value.at + 1u, value.length - 1u);
    if (target == REDDO2D_NONE)
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    unsigned int inside = (target <= walk->node) && (walk->node < walk->xml->nodes[target].end);
    for (unsigned int at = 0u; at < walk->frames_count; at += 1u)
    {
        inside = (walk->frames[at].target == target) ? 1u : inside;
    }
    if ((inside == 1u) || (walk->frames_count == REDDO2D_SVG_USES))
    {
        return REDDO2D_RANGE;
    }
    float x = 0.0f;
    float y = 0.0f;
    float width = -1.0f;
    float height = -1.0f;
    const float across = step->top->viewport_width;
    const float down = step->top->viewport_height;
    unsigned int answer = svg_step_length(step, "x", across, &x, EMBED_NULL);
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "y", down, &y, EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "width", across, &width, EMBED_NULL) : answer;
    answer = (answer == REDDO2D_READ) ? svg_step_length(step, "height", down, &height, EMBED_NULL) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    element_moved(step, x, y);
    const SvgLayerAsk ask = {.shape = 0u};
    answer = svg_layer_opened(step, &ask);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    step->open->end = REDDO2D_NONE;
    walk->frames[walk->frames_count] = (SvgFrame){
        .target = target, .resume = step->element->end, .base = walk->open_count, .width = width, .height = height};
    walk->frames_count += 1u;
    walk->open_count += 1u;
    walk->next = target;
    return REDDO2D_READ;
}

// Whether the element draws at this step. It must have a row, and a `symbol` draws only as what a `use` names. A
// `switch` draws its first child alone that asks for no extension. A resource draws only at the start of its own walk,
// and a clip draws no container. A `text` draws outside a `text` alone, and a `tspan` inside one alone
static unsigned int element_drawn(const SvgWalk *walk, const ElementRow *row, const SvgOpen *top, unsigned int instance)
{
    const unsigned int kind = (row == EMBED_NULL) ? ELEMENT_NONE : row->kind;
    const unsigned int extension = svg_attribute(walk->xml, walk->node, "requiredExtensions").found;
    const unsigned int container =
        (kind == ELEMENT_GROUP) || (kind == ELEMENT_SWITCH) || (kind == ELEMENT_SVG) || (kind == ELEMENT_SYMBOL);
    const unsigned int resource_drawn = (kind != ELEMENT_RESOURCE) || (walk->node == walk->resource);
    const unsigned int clip_drawn = (walk->resource_kind != REDDO2D_SVG_CLIP) || (container == 0u);
    const unsigned int text_drawn =
        ((kind != ELEMENT_TEXT) || (top->text_inside == 0u)) && ((kind != ELEMENT_TSPAN) || (top->text_inside == 1u));
    return (kind != ELEMENT_NONE) && ((kind != ELEMENT_SYMBOL) || (instance == 1u)) && (top->switch_taken != 1u) &&
           ((top->switch_taken != 0u) || (extension == 0u)) && (resource_drawn == 1u) && (clip_drawn == 1u) &&
           (text_drawn == 1u);
}

unsigned int svg_walk_step(SvgWalk *walk)
{
    const Reddo2dXmlNode *const element = &walk->xml->nodes[walk->node];
    walk->next = walk->node + 1u;
    SvgOpen *const top = &walk->open[walk->open_count - 1u];
    if (element->kind == REDDO2D_XML_TEXT)
    {
        // a run of text draws inside a `text` alone
        return (top->text_inside == 1u) ? svg_text_run_put(walk) : REDDO2D_READ;
    }
    const ElementRow *const row = element_row_found(walk->xml->text, element->name);
    const unsigned int instance =
        (walk->frames_count != 0u) && (walk->frames[walk->frames_count - 1u].target == walk->node);
    walk->refused_at = element->at;
    if (!element_drawn(walk, row, top, instance))
    {
        walk->next = element->end;
        return REDDO2D_READ;
    }
    if (walk->open_count == REDDO2D_SVG_DEPTH)
    {
        return REDDO2D_RANGE;
    }
    top->switch_taken = (top->switch_taken == 0u) ? 1u : top->switch_taken;
    SvgOpen *const open = &walk->open[walk->open_count];
    const SvgStep step = {.walk = walk, .element = element, .top = top, .open = open, .instance = instance};
    SvgStyleCtx set = {
        .xml = walk->xml,
        .rules = walk->rules,
        .rules_count = walk->rules_count,
        .node = walk->node,
        .style = &open->style,
        .parent = &top->style,
        .reference = (float)arith_root(
            (double)((top->viewport_width * top->viewport_width) + (top->viewport_height * top->viewport_height)) /
            2.0),
        .overflow_hidden_first =
            (((row->kind == ELEMENT_SVG) && (walk->node != walk->root)) || (row->kind == ELEMENT_SYMBOL)) ? 1u : 0u};
    unsigned int answer = svg_element_styled(&set);
    walk->refused_at = set.refused_at;
    // the display of a resource does not apply to it, as SVG gives
    if ((answer != REDDO2D_READ) || ((open->style.shown == 0u) && (row->kind != ELEMENT_RESOURCE)))
    {
        walk->next = element->end;
        return answer;
    }
    open->node = walk->node;
    open->end = element->end;
    open->viewport_width = top->viewport_width;
    open->viewport_height = top->viewport_height;
    open->switch_taken = (row->kind == ELEMENT_SWITCH) ? 0u : REDDO2D_NONE;
    open->text_inside = ((row->kind == ELEMENT_TEXT) || (row->kind == ELEMENT_TSPAN)) ? 1u : top->text_inside;
    open->text_given[0] = 0u;
    open->text_given[1] = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = open->text_place, .val = 0, .bytes = EMBED_SIZEOF(open->text_place));
    answer = element_transform(&step);
    answer = (answer == REDDO2D_READ) ? element_group_opened(&step) : answer;
    open->layer = top->layer;
    open->own_layer = 0u;
    unsigned int drawn = 1u;
    const SvgLayerAsk container = {.shape = 0u};
    const SvgLayerAsk shape = {.shape = 1u};
    switch ((answer == REDDO2D_READ) ? row->kind : ELEMENT_NONE)
    {
    case ELEMENT_GROUP:
    case ELEMENT_SWITCH:
        answer = svg_layer_opened(&step, &container);
        walk->open_count += (answer == REDDO2D_READ) ? 1u : 0u;
        break;
    case ELEMENT_SVG:
    case ELEMENT_SYMBOL:
        answer = element_viewport(&step, &drawn);
        walk->open_count += ((answer == REDDO2D_READ) && (drawn == 1u)) ? 1u : 0u;
        break;
    case ELEMENT_USE:
        answer = element_use_opened(&step, &drawn);
        break;
    case ELEMENT_RESOURCE:
        // the paint places the units of a resource, with the transform of a clipPath
        open->transform = SVG_IDENTITY;
        walk->open_count += 1u;
        break;
    case ELEMENT_TEXT:
    case ELEMENT_TSPAN:
        answer = svg_layer_opened(&step, &container);
        answer = (answer == REDDO2D_READ) ? svg_text_opened(&step) : answer;
        walk->open_count += (answer == REDDO2D_READ) ? 1u : 0u;
        break;
    case ELEMENT_SHAPE:
        answer = svg_layer_opened(&step, &shape);
        answer = (answer == REDDO2D_READ) ? svg_shape_put(&step, row->shape) : answer;
        drawn = 0u;
        break;
    default:
        break;
    }
    if ((answer == REDDO2D_READ) && (drawn == 0u))
    {
        svg_open_closed(walk, open);
        walk->next = element->end;
    }
    return answer;
}
