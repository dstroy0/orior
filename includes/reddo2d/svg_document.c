// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_document.c: the walk of an SVG document from its top `svg`, in two passes as the read of the XML is (xml.c). The
// first pass counts the shapes, the groups and the ids. The caller takes each table once at its count, and the second
// pass fills it.
//
// The ids sort once, and a binary search finds the element that an href names. The walk holds a stack of the open
// elements and a stack of the open `use` elements, in a cell of the temporary tier. The element at the top of the
// stack closes at the node past its last child. A `use` closes at the node past the element that it names, and the walk
// goes on after the `use`. The names of the groups sort once, as the names of a chain do (chain.c)
#include "../platform/platform_pool.h"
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
    void *const spare = g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(Reddo2dSvgId), owner);
    if (spare == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = sizeof(Reddo2dSvgId), .scratch = spare,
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
        const SvgFrame *const frame = (walk->frames_count != 0u) ? &walk->frames[walk->frames_count - 1u] : NULL;
        if ((frame != NULL) && (at == walk->xml->nodes[frame->target].end))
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
        const unsigned int lowest = (frame != NULL) ? (frame->base + 1u) : 1u;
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

// The walk from the top `svg` to the end of the file. The answer is REDDO2D_READ, or a refusal at `refused_at`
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
    SvgOpen *const base = &walk->open[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = base, .val = 0, .bytes = sizeof(SvgOpen));
    base->node = REDDO2D_NONE;
    base->end = REDDO2D_NONE;
    base->transform = SVG_IDENTITY;
    base->viewport_width = REDDO2D_SVG_WIDTH;
    base->viewport_height = REDDO2D_SVG_HEIGHT;
    base->group = REDDO2D_NONE;
    base->layer = REDDO2D_NONE;
    base->switch_taken = REDDO2D_NONE;
    base->style = g_svg_style_first;
    walk->open_count = 1u;
    walk->root = root;
    const unsigned int end = xml->nodes[root].end;
    unsigned int node = root;
    for (;;)
    {
        node = document_closed(walk, node);
        if ((walk->frames_count == 0u) && (node >= end))
        {
            return REDDO2D_READ;
        }
        walk->node = node;
        const unsigned int answer = svg_walk_step(walk);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        node = walk->next;
    }
}

// A walk of the document through a cell of the temporary tier: the counts into `shapes_out` and `groups_out`, and the
// tables of `document` filled where `store` is 1. The answer is the answer of the walk, or REDDO2D_NO_CELL
static unsigned int document_walk_run(const Reddo2dSvgDocumentCfg *args, Reddo2dSvgDocument *document,
                                      unsigned int store, unsigned int *refused_at)
{
    SvgWalk *const walk = g_platform_guard->temporary_buf_alloc(sizeof(SvgWalk), args->owner);
    if (walk == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = walk, .val = 0, .bytes = sizeof(SvgWalk));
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
    g_platform_guard->buf_release(walk, args->owner);
    return answer;
}

// the line of the byte `at` into `line_out` where the call gives one, and the answer
static unsigned int document_answer(const Reddo2dSvgDocumentCfg *args, unsigned int answer, unsigned int at)
{
    if ((answer != REDDO2D_READ) && (answer != REDDO2D_NO_CELL) && (args->line_out != NULL))
    {
        *args->line_out = EMBED_CALL(reddo2d_xml_line, Reddo2dXmlCfg, .xml_read = args->xml_read, .at = at);
    }
    return answer;
}

unsigned int reddo2d_svg_document_counted(const Reddo2dSvgDocumentCfg *args)
{
    Reddo2dSvgDocument counting;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &counting, .val = 0, .bytes = sizeof(counting));
    counting.xml = args->xml_read;
    counting.ids_count = document_ids_counted(args->xml_read);
    *args->ids_out = counting.ids_count;
    *args->shapes_out = 0u;
    *args->groups_out = 0u;
    *args->layers_out = 0u;
    unsigned int at = 0u;
    if (counting.ids_count != 0u)
    {
        counting.ids = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)counting.ids_count * sizeof(Reddo2dSvgId), args->owner);
        if (counting.ids == NULL)
        {
            return REDDO2D_NO_CELL;
        }
    }
    unsigned int answer =
        (counting.ids != NULL) ? document_ids_put(args->xml_read, counting.ids, args->owner, &at) : REDDO2D_READ;
    answer = (answer == REDDO2D_READ) ? document_walk_run(args, &counting, 0u, &at) : answer;
    if (counting.ids != NULL)
    {
        g_platform_guard->buf_release(counting.ids, args->owner);
    }
    *args->shapes_out = counting.shapes_count;
    *args->groups_out = counting.groups_count;
    *args->layers_out = counting.layers_count;
    return document_answer(args, answer, at);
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
    if ((answer != REDDO2D_READ) || (document->groups_count == 0u))
    {
        return document_answer(args, answer, at);
    }
    for (unsigned int group = 0u; group < document->groups_count; group += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = document->names[group].name, .src = document->groups[group].name,
                   .bytes = REDDO2D_CHAIN_BYTES);
        document->names[group].place = group;
    }
    void *const spare = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)document->groups_count * sizeof(Reddo2dNameKey), args->owner);
    if (spare == NULL)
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
