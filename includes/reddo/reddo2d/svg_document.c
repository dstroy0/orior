// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_document.c: the walk of an SVG document from its top `svg`, in two passes as the read of the XML is (xml.c). The
// first pass counts the shapes, the groups and the ids. The caller takes each table once at its count, and the second
// pass fills it.
//
// The ids sort once, and a binary search finds the element that an href names. The walk holds a stack of the open
// elements and a stack of the open `use` elements, in a cell of the temporary tier. The element at the top of the
// stack closes at the node past its last child. A `use` closes at the node past the element that it names, and the walk
// goes on after the `use`. The names of the groups sort once, as the names of a chain do (chain.c)
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "svg_internal.h"

// the order of two ids: by their bytes, then by their length
static int document_id_order(const void *left, const void *right)
{
    const Reddo2dSvgId *const one = (const Reddo2dSvgId *)left;
    const Reddo2dSvgId *const other = (const Reddo2dSvgId *)right;
    const unsigned int shorter = (one->length < other->length) ? one->length : other->length;
    // the order of two runs of bytes is -1, 0 or 1, which an int holds
    const int bytes = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->id, .other = other->id, .bytes = shorter);
    return (bytes != 0) ? bytes : ((one->length < other->length) ? -1 : ((one->length > other->length) ? 1 : 0));
}

unsigned int svg_id_found(const Reddo2dSvgId *ids, unsigned int ids_count, const char *id, unsigned int length)
{
    const Reddo2dSvgId key = {.id = id, .length = length};
    unsigned int low = 0u;
    unsigned int high = ids_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = document_id_order(&ids[middle], &key);
        if (order == 0)
        {
            return ids[middle].node;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// the elements of the file with an id
static unsigned int document_ids_counted(const Reddo2dXml *xml)
{
    unsigned int count = 0u;
    for (unsigned int node = 0u; node < xml->nodes_count; node += 1u)
    {
        const unsigned int element = xml->nodes[node].kind == REDDO2D_XML_ELEMENT;
        count +=
            ((element == 1u) && (svg_trimmed(xml->text, svg_attribute(xml, node, "id").value).length != 0u)) ? 1u : 0u;
    }
    return count;
}

// The ids of the file put in `ids`, which has room for them all, in their order, through a cell from `owner`. The
// answer is REDDO2D_READ, REDDO2D_TWICE for an id that comes twice, at `refused_at`, or REDDO2D_NO_CELL
static unsigned int document_ids_put(const Reddo2dXml *xml, Reddo2dSvgId *ids, const CellOwner *owner,
                                     unsigned int *refused_at)
{
    unsigned int count = 0u;
    for (unsigned int node = 0u; node < xml->nodes_count; node += 1u)
    {
        const Reddo2dXmlPiece id = svg_trimmed(xml->text, svg_attribute(xml, node, "id").value);
        if ((xml->nodes[node].kind == REDDO2D_XML_ELEMENT) && (id.length != 0u))
        {
            ids[count] = (Reddo2dSvgId){.id = xml->text + id.at, .length = id.length, .node = node};
            count += 1u;
        }
    }
    if (count < 2u)
    {
        return REDDO2D_READ;
    }
    void *const spare =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(Reddo2dSvgId), owner);
    if (spare == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = EMBED_SIZEOF(Reddo2dSvgId), .scratch = spare,
                     .count = count, .order = document_id_order);
    g_platform_guard->buf_release(spare, owner);
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        if (document_id_order(&ids[at - 1u], &ids[at]) == 0)
        {
            // the refusal names the later of the two elements
            const unsigned int later = (ids[at].node > ids[at - 1u].node) ? ids[at].node : ids[at - 1u].node;
            *refused_at = xml->nodes[later].at;
            return REDDO2D_TWICE;
        }
    }
    return REDDO2D_READ;
}

// The open elements and `use` elements that close before the node `node`, closed, each with its group. The answer is
// the node where the walk goes on, past a `use` that closes
static unsigned int document_closed(SvgWalk *walk, unsigned int node)
{
    unsigned int at = node;
    for (;;)
    {
        const SvgFrame *const frame = (walk->frames_count != 0u) ? &walk->frames[walk->frames_count - 1u] : EMBED_NULL;
        if ((frame != EMBED_NULL) && (at == walk->xml->nodes[frame->target].end))
        {
            while (walk->open_count > frame->base)
            {
                walk->open_count -= 1u;
                svg_open_closed(walk, &walk->open[walk->open_count]);
            }
            at = frame->resume;
            walk->frames_count -= 1u;
            continue;
        }
        const unsigned int lowest = (frame != EMBED_NULL) ? (frame->base + 1u) : 1u;
        const SvgOpen *const top = &walk->open[walk->open_count - 1u];
        if ((walk->open_count > lowest) && (top->end <= at))
        {
            walk->open_count -= 1u;
            svg_open_closed(walk, top);
            continue;
        }
        return at;
    }
}

// the base of the stack of the walk: no element, at the units and the viewport of the top `svg`, with `style`
static void document_base_put(SvgWalk *walk, const Reddo2dSvgStyle *style)
{
    SvgOpen *const base = &walk->open[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = base, .val = 0, .bytes = EMBED_SIZEOF(SvgOpen));
    base->node = REDDO2D_NONE;
    base->end = REDDO2D_NONE;
    base->transform = SVG_IDENTITY;
    base->viewport_width = walk->root_width;
    base->viewport_height = walk->root_height;
    base->group = REDDO2D_NONE;
    base->layer = REDDO2D_NONE;
    base->switch_taken = REDDO2D_NONE;
    base->style = *style;
    walk->open_count = 1u;
    walk->frames_count = 0u;
}

// The walk from the node `node` to the node `end`. The answer is REDDO2D_READ, or a refusal at `refused_at`
static unsigned int document_run(SvgWalk *walk, unsigned int node, unsigned int end)
{
    unsigned int at = node;
    for (;;)
    {
        at = document_closed(walk, at);
        if ((walk->frames_count == 0u) && (at >= end))
        {
            return REDDO2D_READ;
        }
        walk->node = at;
        const unsigned int answer = svg_walk_step(walk);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        at = walk->next;
    }
}

// the kind of the resource that the element `node` is, REDDO2D_NONE for an element that is no resource
static unsigned int document_resource_kind(const Reddo2dXml *xml, unsigned int node)
{
    const Reddo2dXmlPiece name = xml->nodes[node].name;
    const unsigned int element = xml->nodes[node].kind == REDDO2D_XML_ELEMENT;
    return (element == 0u)                       ? REDDO2D_NONE
           : svg_is(xml->text, name, "clipPath") ? REDDO2D_SVG_CLIP
           : svg_is(xml->text, name, "mask")     ? REDDO2D_SVG_MASK
           : svg_is(xml->text, name, "pattern")  ? REDDO2D_SVG_PATTERN
           : svg_is(xml->text, name, "marker")   ? REDDO2D_SVG_MARKER
           : svg_is(xml->text, name, "filter")   ? REDDO2D_SVG_FILTER
                                                 : REDDO2D_NONE;
}

// The style of the element `node` into `style`, through the cascade of each element round it from the top `svg`. The
// answer is REDDO2D_READ, REDDO2D_RANGE past REDDO2D_SVG_DEPTH, or the refusal of a value at `refused_at`
static unsigned int document_style_down(SvgWalk *walk, unsigned int node, Reddo2dSvgStyle *style)
{
    const Reddo2dXml *const xml = walk->xml;
    unsigned int chain[REDDO2D_SVG_DEPTH];
    unsigned int count = 0u;
    for (unsigned int at = node; at != REDDO2D_NONE; at = xml->nodes[at].parent)
    {
        if (count == REDDO2D_SVG_DEPTH)
        {
            walk->refused_at = xml->nodes[node].at;
            return REDDO2D_RANGE;
        }
        chain[count] = at;
        count += 1u;
    }
    Reddo2dSvgStyle styles[2];
    const Reddo2dSvgStyle *parent = &svg_style_first;
    const float diagonal = (float)arith_root(
        (double)((walk->root_width * walk->root_width) + (walk->root_height * walk->root_height)) / 2.0);
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        Reddo2dSvgStyle *const own = (at == 1u) ? style : &styles[at & 1u];
        // a marker clips to its viewport unless its overflow shows
        const unsigned int marker = document_resource_kind(xml, chain[at - 1u]) == REDDO2D_SVG_MARKER;
        SvgStyleCtx set = {.xml = xml,
                           .rules = walk->rules,
                           .rules_count = walk->rules_count,
                           .node = chain[at - 1u],
                           .style = own,
                           .parent = parent,
                           .reference = diagonal,
                           .overflow_hidden_first = marker};
        const unsigned int answer = svg_element_styled(&set);
        if (answer != REDDO2D_READ)
        {
            walk->refused_at = set.refused_at;
            return answer;
        }
        parent = own;
    }
    return REDDO2D_READ;
}

// The walk of each resource inside the top `svg`, from the style of the elements round it. Each puts its run after the
// runs before it. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL past the room of the resources, or a refusal
static unsigned int document_resources_walked(SvgWalk *walk)
{
    const Reddo2dXml *const xml = walk->xml;
    const unsigned int end = xml->nodes[walk->root].end;
    for (unsigned int node = walk->root + 1u; node < end; node += 1u)
    {
        const unsigned int kind = document_resource_kind(xml, node);
        if (kind == REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int room = (walk->store == 1u) ? walk->document->resources_room : REDDO2D_SHAPES;
        walk->refused_at = xml->nodes[node].at;
        if (walk->resources_count >= room)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dSvgStyle round;
        unsigned int answer = document_style_down(walk, xml->nodes[node].parent, &round);
        const unsigned int first_shape = walk->shapes_count;
        const unsigned int first_layer = walk->layers_count;
        document_base_put(walk, &round);
        walk->resource = node;
        walk->resource_kind = kind;
        answer = (answer == REDDO2D_READ) ? document_run(walk, node, xml->nodes[node].end) : answer;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        if (walk->store == 1u)
        {
            Reddo2dSvgResource *const resource = &walk->document->resources[walk->resources_count];
            *resource = (Reddo2dSvgResource){.node = node,
                                             .kind = kind,
                                             .first_shape = first_shape,
                                             .shapes = walk->shapes_count - first_shape,
                                             .first_layer = first_layer,
                                             .layers = walk->layers_count - first_layer};
            answer = document_style_down(walk, node, &resource->style);
        }
        walk->resources_count += 1u;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

// The walk from the top `svg` to the end of the file, then the walks of the resources. The answer is REDDO2D_READ, or
// a refusal at `refused_at`
static unsigned int document_walked(SvgWalk *walk)
{
    const Reddo2dXml *const xml = walk->xml;
    unsigned int root = 0u;
    while ((root < xml->nodes_count) && (xml->nodes[root].kind != REDDO2D_XML_ELEMENT))
    {
        root += 1u;
    }
    if ((root == xml->nodes_count) || !svg_is(xml->text, xml->nodes[root].name, "svg"))
    {
        walk->refused_at = (root == xml->nodes_count) ? 0u : xml->nodes[root].at;
        return REDDO2D_UNKNOWN;
    }
    walk->root = root;
    walk->root_width = REDDO2D_SVG_WIDTH;
    walk->root_height = REDDO2D_SVG_HEIGHT;
    walk->resource = REDDO2D_NONE;
    walk->resource_kind = REDDO2D_NONE;
    document_base_put(walk, &svg_style_first);
    const unsigned int answer = document_run(walk, root, xml->nodes[root].end);
    walk->document->shapes_drawn = walk->shapes_count;
    return (answer == REDDO2D_READ) ? document_resources_walked(walk) : answer;
}

unsigned int svg_href_next(const Reddo2dSvgDocument *document, unsigned int node)
{
    const Reddo2dXml *const xml = document->xml;
    const SvgAttribute plain = svg_attribute(xml, node, "href");
    const SvgAttribute href = (plain.found == 1u) ? plain : svg_attribute(xml, node, "xlink:href");
    const Reddo2dXmlPiece value = svg_trimmed(xml->text, href.value);
    return ((value.length > 1u) && (xml->text[value.at] == '#'))
               ? svg_id_found(document->ids, document->ids_count, xml->text + value.at + 1u, value.length - 1u)
               : REDDO2D_NONE;
}

unsigned int svg_resource_found(const Reddo2dSvgDocument *document, Reddo2dXmlPiece url, unsigned int kind)
{
    const unsigned int node =
        svg_id_found(document->ids, document->ids_count, document->xml->text + url.at, url.length);
    return svg_resource_of(document, node, kind);
}

unsigned int svg_resource_of(const Reddo2dSvgDocument *document, unsigned int node, unsigned int kind)
{
    unsigned int low = 0u;
    unsigned int high = (node == REDDO2D_NONE) ? 0u : document->resources_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = document->resources[middle].node;
        if (found == node)
        {
            return (document->resources[middle].kind == kind) ? middle : REDDO2D_NONE;
        }
        low = (found < node) ? (middle + 1u) : low;
        high = (found < node) ? high : middle;
    }
    return REDDO2D_NONE;
}

// A walk of the document through a cell of the temporary tier: the counts into `shapes_out` and `groups_out`, and the
// tables of `document` filled where `store` is 1. The answer is the answer of the walk, or REDDO2D_NO_CELL
static unsigned int document_walk_run(const Reddo2dSvgDocumentCfg *args, Reddo2dSvgDocument *document,
                                      unsigned int store, unsigned int *refused_at)
{
    SvgWalk *const walk = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(SvgWalk), args->owner);
    if (walk == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = walk, .val = 0, .bytes = EMBED_SIZEOF(SvgWalk));
    walk->xml = args->xml_read;
    walk->rules = args->rules_read;
    walk->rules_count = args->rules_count;
    walk->ids = document->ids;
    walk->ids_count = document->ids_count;
    walk->document = document;
    walk->store = store;
    const unsigned int answer = document_walked(walk);
    *refused_at = walk->refused_at;
    document->shapes_count = walk->shapes_count;
    document->groups_count = walk->groups_count;
    document->layers_count = walk->layers_count;
    document->resources_count = walk->resources_count;
    g_platform_guard->buf_release(walk, args->owner);
    return answer;
}

// the line of the byte `at` into `line_out` where the call gives one, and the answer
static unsigned int document_answer(const Reddo2dSvgDocumentCfg *args, unsigned int answer, unsigned int at)
{
    if ((answer != REDDO2D_READ) && (answer != REDDO2D_NO_CELL) && (args->line_out != EMBED_NULL))
    {
        *args->line_out = EMBED_CALL(reddo2d_xml_line, Reddo2dXmlCfg, .xml_read = args->xml_read, .at = at);
    }
    return answer;
}

unsigned int reddo2d_svg_document_counted(const Reddo2dSvgDocumentCfg *args)
{
    Reddo2dSvgDocument counting;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &counting, .val = 0, .bytes = EMBED_SIZEOF(counting));
    counting.xml = args->xml_read;
    counting.ids_count = document_ids_counted(args->xml_read);
    *args->ids_out = counting.ids_count;
    *args->shapes_out = 0u;
    *args->groups_out = 0u;
    *args->layers_out = 0u;
    *args->resources_out = 0u;
    unsigned int at = 0u;
    if (counting.ids_count != 0u)
    {
        counting.ids = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)counting.ids_count * EMBED_SIZEOF(Reddo2dSvgId), args->owner);
        if (counting.ids == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
    }
    unsigned int answer =
        (counting.ids != EMBED_NULL) ? document_ids_put(args->xml_read, counting.ids, args->owner, &at) : REDDO2D_READ;
    answer = (answer == REDDO2D_READ) ? document_walk_run(args, &counting, 0u, &at) : answer;
    if (counting.ids != EMBED_NULL)
    {
        g_platform_guard->buf_release(counting.ids, args->owner);
    }
    *args->shapes_out = counting.shapes_count;
    *args->groups_out = counting.groups_count;
    *args->layers_out = counting.layers_count;
    *args->resources_out = counting.resources_count;
    return document_answer(args, answer, at);
}

// The most points of an outline and of a stroke of the document, from each of its shapes. An image is a box. Each other
// shape can have as many points as an outline has at most. A run of text strokes the pen of its font
static void document_points_counted(Reddo2dSvgDocument *document)
{
    unsigned int points = SVG_BOX_POINTS;
    unsigned int stroke_points = 0u;
    for (unsigned int at = 0u; at < document->shapes_count; at += 1u)
    {
        const Reddo2dSvgShape *const shape = &document->shapes[at];
        points = (shape->kind != REDDO2D_SVG_IMAGE) ? REDDO2D_SVG_POINTS : points;
        stroke_points = ((shape->style.stroke.kind != REDDO2D_SVG_PAINT_NONE) || (shape->kind == REDDO2D_SVG_TEXT))
                            ? REDDO2D_SVG_STROKE_POINTS
                            : stroke_points;
    }
    document->points_most = points;
    document->stroke_points_most = stroke_points;
}

unsigned int reddo2d_svg_document_read(const Reddo2dSvgDocumentCfg *args)
{
    Reddo2dSvgDocument *const document = args->document;
    document->xml = args->xml_read;
    document->width = 0.0f;
    document->height = 0.0f;
    document->shapes_count = 0u;
    document->groups_count = 0u;
    document->layers_count = 0u;
    document->resources_count = 0u;
    document->shapes_drawn = 0u;
    document->points_most = 0u;
    document->stroke_points_most = 0u;
    document->rules = args->rules_read;
    document->rules_count = args->rules_count;
    document->ids_count = document_ids_counted(args->xml_read);
    unsigned int at = 0u;
    if (document->ids_count > document->ids_room)
    {
        document->ids_count = 0u;
        return document_answer(args, REDDO2D_TABLE_FULL, 0u);
    }
    unsigned int answer = document_ids_put(args->xml_read, document->ids, args->owner, &at);
    answer = (answer == REDDO2D_READ) ? document_walk_run(args, document, 1u, &at) : answer;
    if (answer == REDDO2D_READ)
    {
        document_points_counted(document);
    }
    if ((answer != REDDO2D_READ) || (document->groups_count == 0u))
    {
        return document_answer(args, answer, at);
    }
    for (unsigned int group = 0u; group < document->groups_count; group += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = document->names[group].name, .src = document->groups[group].name,
                   .bytes = REDDO2D_CHAIN_BYTES);
        document->names[group].place = group;
        document->names[group].scope = 0u;
    }
    void *const spare = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)document->groups_count * EMBED_SIZEOF(Reddo2dNameKey), args->owner);
    if (spare == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int twice = EMBED_CALL(reddo2d_chain_names_sorted, Reddo2dChainCfg, .keys = document->names,
                                          .names_count = document->groups_count, .scratch = spare);
    g_platform_guard->buf_release(spare, args->owner);
    at = (twice != 0u) ? args->xml_read->nodes[document->groups[document->names[twice].place].node].at : 0u;
    return document_answer(args, (twice != 0u) ? REDDO2D_TWICE : REDDO2D_READ, at);
}

unsigned int reddo2d_svg_document_group(const Reddo2dSvgDocumentCfg *args)
{
    const Reddo2dSvgDocument *const document = args->document_read;
    return EMBED_CALL(reddo2d_chain_found, Reddo2dChainCfg, .names = document->names,
                      .names_count = document->groups_count, .name = args->name);
}

unsigned int reddo2d_svg_document_id(const Reddo2dSvgDocumentCfg *args)
{
    const Reddo2dSvgDocument *const document = args->document_read;
    return svg_id_found(document->ids, document->ids_count, args->id, args->length);
}
