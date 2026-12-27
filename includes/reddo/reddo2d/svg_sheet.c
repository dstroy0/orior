// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_sheet.c: the read of the `<style>` sheets of an SVG file, and the match of a rule to an element. The read jumps
// from one rule to the next by the bytes `{` and `}`. A rule at a keyword of the sheet goes by whole, and its brackets
// can nest. Its depth is a step of the walk, which jumps from one bracket to the next.
//
// A selector is a type, then classes and an id. Its weight is the weight of CSS: the ids, then the classes, then the
// type. The rules sort once by weight and place, through a cell of the temporary tier, as the regions of an atlas
// sort (atlas.c)
#include "../../platform/platform_pool.h"
#include "svg_internal.h"

// the bytes of a name of a type, a class or an id
static const char s_name_bytes[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";

// the weights of an id, a class and a type
#define SHEET_ID_WEIGHT 65536u
#define SHEET_CLASS_WEIGHT 256u
#define SHEET_TYPE_WEIGHT 1u

typedef struct
{
    const Reddo2dXml *xml;
    Reddo2dSvgRule *rules;
    unsigned int room;
    unsigned int count;
    unsigned int refused_at;
} SheetCtx;

// whether the node `node` is a text of a `<style>` element
static int sheet_style_text(const Reddo2dXml *xml, unsigned int node)
{
    const Reddo2dXmlNode *const text = &xml->nodes[node];
    return (text->kind == REDDO2D_XML_TEXT) && (text->parent != REDDO2D_NONE) &&
           svg_is(xml->text, xml->nodes[text->parent].name, "style");
}

// the bytes `byte` in the piece, each found by a jump to it
static unsigned int sheet_bytes_counted(const char *text, Reddo2dXmlPiece piece, char byte)
{
    unsigned int count = 0u;
    unsigned int at = piece.at;
    const unsigned int end = piece.at + piece.length;
    while (at < end)
    {
        const char *const found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = end - at, .byte = (embed_u8)byte);
        if (found == EMBED_NULL)
        {
            break;
        }
        count += 1u;
        // the byte lies inside the piece
        at = (unsigned int)(found - text) + 1u;
    }
    return count;
}

void reddo2d_svg_rules_counted(const Reddo2dSvgStyleCfg *args)
{
    const Reddo2dXml *const xml = args->xml_read;
    unsigned int count = 0u;
    for (unsigned int node = 0u; node < xml->nodes_count; node += 1u)
    {
        if (sheet_style_text(xml, node))
        {
            // each selector ends at a `{` or a `,`
            count += sheet_bytes_counted(xml->text, xml->nodes[node].text, '{') +
                     sheet_bytes_counted(xml->text, xml->nodes[node].text, ',');
        }
    }
    *args->count_out = count;
}

// The place of the first byte of `bytes` from `at` to `end`, `end` where none comes
static unsigned int sheet_next(const char *text, unsigned int at, unsigned int end, const char *bytes)
{
    return (at >= end) ? end
                       : at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                       .cap = end - at, .other = bytes);
}

// The selector of the piece put as a rule with the declarations `declarations`. The answer is REDDO2D_READ,
// REDDO2D_UNKNOWN for a part that the selector has no place for, or REDDO2D_TABLE_FULL
static unsigned int sheet_selector_put(SheetCtx *read, Reddo2dXmlPiece piece, Reddo2dXmlPiece declarations)
{
    const char *const text = read->xml->text;
    const unsigned int end = piece.at + piece.length;
    if (piece.length == 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    if (read->count == read->room)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dSvgRule rule;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rule, .val = 0, .bytes = EMBED_SIZEOF(rule));
    unsigned int at = piece.at;
    const unsigned int type_length = (text[at] == '*')
                                         ? 0u
                                         : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at,
                                                                    .cap = end - at, .other = s_name_bytes);
    rule.type = (Reddo2dXmlPiece){.at = at, .length = type_length};
    at += (text[at] == '*') ? 1u : type_length;
    while (at < end)
    {
        const char mark = text[at];
        const unsigned int name_length =
            ((at + 1u) < end) ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at + 1u,
                                                         .cap = end - at - 1u, .other = s_name_bytes)
                              : 0u;
        const Reddo2dXmlPiece name = {.at = at + 1u, .length = name_length};
        const int id = (mark == '#') && (rule.id.length == 0u);
        const int class_name = (mark == '.') && (rule.class_count < REDDO2D_SVG_CLASSES);
        if ((name_length == 0u) || (!id && !class_name))
        {
            return REDDO2D_UNKNOWN;
        }
        rule.id = id ? name : rule.id;
        if (class_name)
        {
            rule.classes[rule.class_count] = name;
            rule.class_count += 1u;
        }
        at += 1u + name_length;
    }
    rule.weight = ((rule.id.length != 0u) ? SHEET_ID_WEIGHT : 0u) + (rule.class_count * SHEET_CLASS_WEIGHT) +
                  ((rule.type.length != 0u) ? SHEET_TYPE_WEIGHT : 0u);
    rule.order = read->count;
    rule.declarations = declarations;
    read->rules[read->count] = rule;
    read->count += 1u;
    return REDDO2D_READ;
}

// The rule at a keyword of the sheet from `at`, gone by: to its `;`, or past the bracket that closes its block. The
// answer is the byte past it, REDDO2D_NONE where its block does not close
static unsigned int sheet_keyword_passed(const char *text, unsigned int at, unsigned int end)
{
    const unsigned int stop = sheet_next(text, at, end, ";{");
    if (stop == end)
    {
        return end;
    }
    if (text[stop] == ';')
    {
        return stop + 1u;
    }
    unsigned int depth = 1u;
    unsigned int walk = stop + 1u;
    while (depth > 0u)
    {
        walk = sheet_next(text, walk, end, "{}");
        if (walk == end)
        {
            return REDDO2D_NONE;
        }
        depth = (text[walk] == '{') ? (depth + 1u) : (depth - 1u);
        walk += 1u;
    }
    return walk;
}

// The rules of the sheet of the piece put into the table. The answer is REDDO2D_READ, or a refusal at `refused_at`
static unsigned int sheet_piece_read(SheetCtx *read, Reddo2dXmlPiece piece)
{
    const char *const text = read->xml->text;
    const unsigned int end = piece.at + piece.length;
    unsigned int at = piece.at;
    for (;;)
    {
        at += (at < end) ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at,
                                                    .other = SVG_BLANKS)
                         : 0u;
        read->refused_at = at;
        if (at >= end)
        {
            return REDDO2D_READ;
        }
        if (((at + 1u) < end) && (text[at] == '/') && (text[at + 1u] == '*'))
        {
            const char *const close = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text + at + 2u,
                                                 .cap = end - at - 2u, .other = "*/", .other_len = 2u);
            if (close == EMBED_NULL)
            {
                return REDDO2D_BLOCK;
            }
            // the close of the comment lies inside the piece
            at = (unsigned int)(close - text) + 2u;
            continue;
        }
        if (text[at] == '@')
        {
            at = sheet_keyword_passed(text, at, end);
            if (at == REDDO2D_NONE)
            {
                return REDDO2D_BLOCK;
            }
            continue;
        }
        const unsigned int open = sheet_next(text, at, end, "{");
        const unsigned int close = sheet_next(text, open, end, "}");
        if (close == end)
        {
            return REDDO2D_BLOCK;
        }
        const Reddo2dXmlPiece declarations = {.at = open + 1u, .length = close - open - 1u};
        unsigned int from = at;
        while (from <= open)
        {
            const unsigned int comma = sheet_next(text, from, open, ",");
            read->refused_at = from;
            const unsigned int answer = sheet_selector_put(
                read, svg_trimmed(text, (Reddo2dXmlPiece){.at = from, .length = comma - from}), declarations);
            if (answer != REDDO2D_READ)
            {
                return answer;
            }
            from = comma + 1u;
        }
        at = close + 1u;
    }
}

// the order of two rules: by weight, then by place
static int sheet_rule_order(const void *left, const void *right)
{
    const Reddo2dSvgRule *const one = (const Reddo2dSvgRule *)left;
    const Reddo2dSvgRule *const other = (const Reddo2dSvgRule *)right;
    if (one->weight != other->weight)
    {
        return (one->weight < other->weight) ? -1 : 1;
    }
    return (one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0);
}

unsigned int reddo2d_svg_sheet_read(const Reddo2dSvgStyleCfg *args)
{
    const Reddo2dXml *const xml = args->xml_read;
    SheetCtx read = {.xml = xml, .rules = args->rules, .room = args->rules_room};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int node = 0u; (answer == REDDO2D_READ) && (node < xml->nodes_count); node += 1u)
    {
        answer = sheet_style_text(xml, node) ? sheet_piece_read(&read, xml->nodes[node].text) : REDDO2D_READ;
    }
    if ((answer == REDDO2D_READ) && (read.count > 1u))
    {
        void *const spare = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)read.count * EMBED_SIZEOF(Reddo2dSvgRule), args->owner);
        answer = (spare != EMBED_NULL) ? REDDO2D_READ : REDDO2D_NO_CELL;
        if (spare != EMBED_NULL)
        {
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = read.rules, .bytes = EMBED_SIZEOF(Reddo2dSvgRule),
                             .scratch = spare, .count = read.count, .order = sheet_rule_order);
            g_platform_guard->buf_release(spare, args->owner);
        }
    }
    if ((answer != REDDO2D_READ) && (args->line_out != EMBED_NULL) && (answer != REDDO2D_NO_CELL))
    {
        *args->line_out = EMBED_CALL(reddo2d_xml_line, Reddo2dXmlCfg, .xml_read = xml, .at = read.refused_at);
    }
    *args->count_out = read.count;
    return answer;
}

// whether the attribute `name` of the element `node` holds the token `token`, among tokens with blanks between them
static int sheet_token_held(const Reddo2dXml *xml, unsigned int node, const char *name, Reddo2dXmlPiece token)
{
    const unsigned int attribute =
        EMBED_CALL(reddo2d_xml_attribute, Reddo2dXmlCfg, .xml_read = xml, .node = node, .name = name);
    if (attribute == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dXmlPiece value = xml->attributes[attribute].value;
    const unsigned int end = value.at + value.length;
    unsigned int at = value.at;
    while (at < end)
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = xml->text + at, .cap = end - at,
                                       .other = SVG_BLANKS);
        const unsigned int length =
            (at < end) ? (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = xml->text + at,
                                                  .cap = end - at, .other = SVG_BLANKS)
                       : 0u;
        if ((length != 0u) && svg_same(xml->text, (Reddo2dXmlPiece){.at = at, .length = length}, token))
        {
            return 1;
        }
        at += length;
    }
    return 0;
}

int svg_rule_matches(const Reddo2dXml *xml, const Reddo2dSvgRule *rule, unsigned int node)
{
    const Reddo2dXmlNode *const element = &xml->nodes[node];
    if ((element->kind != REDDO2D_XML_ELEMENT) ||
        ((rule->type.length != 0u) && !svg_same(xml->text, rule->type, element->name)) ||
        ((rule->id.length != 0u) && !sheet_token_held(xml, node, "id", rule->id)))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < rule->class_count; at += 1u)
    {
        if (!sheet_token_held(xml, node, "class", rule->classes[at]))
        {
            return 0;
        }
    }
    return 1;
}
