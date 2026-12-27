// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xml.c: the read of an XML file. The read jumps from one `<` to the next. Each jump puts the bytes before it as a run
// of text, then reads the markup at it. A start tag puts an element, and its children follow it in the table. An end
// tag closes the element that is open, which must have its name. Each scan is a span or a find of the string calls.
//
// The shape is the shape of the read of a dot chain (chain.c). It has a context of the read, and a call for each part
#include "xml.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a blank, the bytes that end a name in a tag, and the digits of a number entity
static const char s_blanks[] = " \t\r\n";
static const char s_name_ends[] = " \t\r\n/>=";
static const char s_decimal[] = "0123456789";
static const char s_hex[] = "0123456789abcdefABCDEF";

// the named entities and the byte of each
#define XML_NAMED 5u
static const char *const s_named[XML_NAMED] = {"lt", "gt", "amp", "quot", "apos"};
static const char s_named_bytes[XML_NAMED] = {'<', '>', '&', '"', '\''};

// The bytes of the longest entity between its `&` and its `;`: `#x10FFFF` is 8
#define XML_ENTITY_MOST 8u

typedef struct
{
    const char *text;
    unsigned int length;
    Reddo2dXml *xml;
    unsigned int at;
    unsigned int parent;
    unsigned int depth;
    unsigned int refused_at;
} XmlCtx;

// the bytes of `byte` in the `length` bytes at `text`, each found by a jump to it
static unsigned int xml_bytes_counted(const char *text, unsigned int length, char byte)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        const char *const found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = (embed_u8)byte);
        if (found == EMBED_NULL)
        {
            break;
        }
        count += 1u;
        // the byte lies inside the text, past `at`
        at = (unsigned int)(found - text) + 1u;
    }
    return count;
}

unsigned int reddo2d_xml_counted(const Reddo2dXmlCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = args->length) != args->length)
    {
        return REDDO2D_NOT_TEXT;
    }
    // each `<` puts an element at most, and a run of text before it. One run of text can come after the last
    const unsigned long long nodes = (2ULL * xml_bytes_counted(args->text, args->length, '<')) + 1ULL;
    const unsigned int attributes = xml_bytes_counted(args->text, args->length, '=');
    if ((nodes > REDDO2D_XML_NODES) || (attributes > REDDO2D_XML_ATTRIBUTES))
    {
        return REDDO2D_TOO_LARGE;
    }
    // the count is below REDDO2D_XML_NODES
    *args->nodes_out = (unsigned int)nodes;
    *args->attributes_out = attributes;
    return REDDO2D_READ;
}

// the place of the bytes of `needle` from `at` on, REDDO2D_NONE where they do not come
static unsigned int xml_found(const XmlCtx *read, unsigned int at, const char *needle, unsigned int needle_length)
{
    if (at >= read->length)
    {
        return REDDO2D_NONE;
    }
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = read->text + at, .cap = read->length - at,
                                         .other = needle, .other_len = needle_length);
    // the match lies inside the text
    return (found != EMBED_NULL) ? (unsigned int)(found - read->text) : REDDO2D_NONE;
}

// whether the bytes from `at` begin with the terminated `front`
static int xml_begins(const XmlCtx *read, unsigned int at, const char *front, unsigned int front_length)
{
    return ((at + front_length) <= read->length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read->text + at, .other = front, .bytes = front_length) == 0);
}

// the bytes from `at` that `set` holds, or does not hold where `holds` is 0
static unsigned int xml_spanned(const XmlCtx *read, unsigned int at, const char *set, int holds)
{
    if (at >= read->length)
    {
        return 0u;
    }
    // a span lies inside the text
    return holds ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = read->text + at,
                                            .cap = read->length - at, .other = set)
                 : (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = read->text + at,
                                            .cap = read->length - at, .other = set);
}

// A node put last in the table, with the parent and the depth of the read. The answer is its place, REDDO2D_NONE where
// the table has no room
static unsigned int xml_node_put(XmlCtx *read, unsigned int kind, unsigned int at)
{
    Reddo2dXml *const xml = read->xml;
    if (xml->nodes_count >= xml->nodes_room)
    {
        return REDDO2D_NONE;
    }
    Reddo2dXmlNode *const node = &xml->nodes[xml->nodes_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = node, .val = 0, .bytes = EMBED_SIZEOF(*node));
    node->kind = kind;
    node->parent = read->parent;
    node->depth = read->depth;
    node->at = at;
    node->first_attribute = xml->attributes_count;
    xml->nodes_count += 1u;
    node->end = xml->nodes_count;
    return xml->nodes_count - 1u;
}

// A run of text from `from` to `to` put as a node, where it holds a byte that is no blank. The answer is REDDO2D_READ,
// or REDDO2D_TABLE_FULL
static unsigned int xml_text_put(XmlCtx *read, unsigned int from, unsigned int to)
{
    if ((to <= from) || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = read->text + from, .cap = to - from,
                                    .other = s_blanks) == (embed_word)(to - from)))
    {
        return REDDO2D_READ;
    }
    const unsigned int place = xml_node_put(read, REDDO2D_XML_TEXT, from);
    if (place == REDDO2D_NONE)
    {
        return REDDO2D_TABLE_FULL;
    }
    read->xml->nodes[place].text = (Reddo2dXmlPiece){.at = from, .length = to - from};
    read->xml->nodes[place].end_at = to;
    return REDDO2D_READ;
}

// The markup at `at` that is no element: a comment, CDATA, a declaration or a DOCTYPE, with `at` past it. The answer
// is REDDO2D_READ, REDDO2D_MARKUP where it does not close, or REDDO2D_TABLE_FULL
static unsigned int xml_other_read(XmlCtx *read)
{
    const unsigned int at = read->at;
    if (xml_begins(read, at, "<!--", 4u))
    {
        const unsigned int close = xml_found(read, at + 4u, "-->", 3u);
        read->at = (close == REDDO2D_NONE) ? at : (close + 3u);
        return (close == REDDO2D_NONE) ? REDDO2D_MARKUP : REDDO2D_READ;
    }
    if (xml_begins(read, at, "<![CDATA[", 9u))
    {
        const unsigned int close = xml_found(read, at + 9u, "]]>", 3u);
        if (close == REDDO2D_NONE)
        {
            return REDDO2D_MARKUP;
        }
        const unsigned int place = xml_node_put(read, REDDO2D_XML_TEXT, at);
        if (place == REDDO2D_NONE)
        {
            return REDDO2D_TABLE_FULL;
        }
        read->xml->nodes[place].text = (Reddo2dXmlPiece){.at = at + 9u, .length = close - (at + 9u)};
        read->xml->nodes[place].cdata = 1u;
        read->xml->nodes[place].end_at = close + 3u;
        read->at = close + 3u;
        return REDDO2D_READ;
    }
    if (xml_begins(read, at, "<?", 2u))
    {
        const unsigned int close = xml_found(read, at + 2u, "?>", 2u);
        read->at = (close == REDDO2D_NONE) ? at : (close + 2u);
        return (close == REDDO2D_NONE) ? REDDO2D_MARKUP : REDDO2D_READ;
    }
    // a DOCTYPE, whose part in brackets can hold a `>`
    unsigned int close = xml_found(read, at + 2u, ">", 1u);
    const unsigned int bracket = xml_found(read, at + 2u, "[", 1u);
    if ((bracket != REDDO2D_NONE) && (close != REDDO2D_NONE) && (bracket < close))
    {
        const unsigned int shut = xml_found(read, bracket + 1u, "]", 1u);
        close = (shut == REDDO2D_NONE) ? REDDO2D_NONE : xml_found(read, shut + 1u, ">", 1u);
    }
    read->at = (close == REDDO2D_NONE) ? at : (close + 1u);
    return (close == REDDO2D_NONE) ? REDDO2D_MARKUP : REDDO2D_READ;
}

// The end tag at `at`, which closes the element that is open, with `at` past it. The answer is REDDO2D_READ, or
// REDDO2D_MARKUP where no element is open, the tag names another, or it does not close
static unsigned int xml_end_read(XmlCtx *read)
{
    const unsigned int name = read->at + 2u;
    const unsigned int name_length = xml_spanned(read, name, s_name_ends, 0);
    const unsigned int close = name + name_length + xml_spanned(read, name + name_length, s_blanks, 1);
    if ((read->parent == REDDO2D_NONE) || (close >= read->length) || (read->text[close] != '>'))
    {
        return REDDO2D_MARKUP;
    }
    Reddo2dXmlNode *const open = &read->xml->nodes[read->parent];
    if ((open->name.length != name_length) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read->text + open->name.at,
                                                          .other = read->text + name, .bytes = name_length) != 0))
    {
        return REDDO2D_MARKUP;
    }
    open->end = read->xml->nodes_count;
    open->end_at = close + 1u;
    read->parent = open->parent;
    read->depth -= 1u;
    read->at = close + 1u;
    return REDDO2D_READ;
}

// The attribute at `at` of the element `place`, with `at` past its value. The answer is REDDO2D_READ, REDDO2D_MARKUP
// where it has no name, no `=` or no quoted value, or REDDO2D_TABLE_FULL
static unsigned int xml_attribute_read(XmlCtx *read, unsigned int place)
{
    Reddo2dXml *const xml = read->xml;
    const unsigned int name = read->at;
    const unsigned int name_length = xml_spanned(read, name, s_name_ends, 0);
    unsigned int at = name + name_length;
    at += xml_spanned(read, at, s_blanks, 1);
    if ((name_length == 0u) || (at >= read->length) || (read->text[at] != '='))
    {
        return REDDO2D_MARKUP;
    }
    at += 1u;
    at += xml_spanned(read, at, s_blanks, 1);
    if ((at >= read->length) || ((read->text[at] != '"') && (read->text[at] != '\'')))
    {
        return REDDO2D_MARKUP;
    }
    const char quote[2] = {read->text[at], '\0'};
    const unsigned int close = xml_found(read, at + 1u, quote, 1u);
    if (close == REDDO2D_NONE)
    {
        return REDDO2D_MARKUP;
    }
    if (xml->attributes_count >= xml->attributes_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    xml->attributes[xml->attributes_count] = (Reddo2dXmlAttribute){
        .name = {.at = name, .length = name_length}, .value = {.at = at + 1u, .length = close - (at + 1u)}};
    xml->attributes_count += 1u;
    xml->nodes[place].attributes += 1u;
    read->at = close + 1u;
    return REDDO2D_READ;
}

// The start tag at `at`, with `at` past it. An element that does not close itself is open after it. The answer is
// REDDO2D_READ, REDDO2D_MARKUP where it has no name or does not close, or REDDO2D_TABLE_FULL
static unsigned int xml_start_read(XmlCtx *read)
{
    const unsigned int name = read->at + 1u;
    const unsigned int name_length = xml_spanned(read, name, s_name_ends, 0);
    if (name_length == 0u)
    {
        return REDDO2D_MARKUP;
    }
    const unsigned int place = xml_node_put(read, REDDO2D_XML_ELEMENT, read->at);
    if (place == REDDO2D_NONE)
    {
        return REDDO2D_TABLE_FULL;
    }
    read->xml->nodes[place].name = (Reddo2dXmlPiece){.at = name, .length = name_length};
    read->at = name + name_length;
    for (;;)
    {
        read->at += xml_spanned(read, read->at, s_blanks, 1);
        if (read->at >= read->length)
        {
            return REDDO2D_MARKUP;
        }
        if (xml_begins(read, read->at, "/>", 2u))
        {
            read->at += 2u;
            read->xml->nodes[place].end_at = read->at;
            return REDDO2D_READ;
        }
        if (read->text[read->at] == '>')
        {
            read->at += 1u;
            read->parent = place;
            read->depth += 1u;
            return REDDO2D_READ;
        }
        const unsigned int answer = xml_attribute_read(read, place);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
}

// the line of the byte `at` of the `length` bytes at `text`: 1 and the line ends before it
static unsigned int xml_line_of(const char *text, unsigned int length, unsigned int at)
{
    return xml_bytes_counted(text, (at < length) ? at : length, '\n') + 1u;
}

unsigned int reddo2d_xml_read(const Reddo2dXmlCfg *args)
{
    Reddo2dXml *const xml = args->xml;
    xml->text = args->text;
    xml->length = args->length;
    xml->nodes_count = 0u;
    xml->attributes_count = 0u;
    XmlCtx read = {.text = args->text, .length = args->length, .xml = xml, .parent = REDDO2D_NONE};
    unsigned int answer = REDDO2D_READ;
    while ((answer == REDDO2D_READ) && (read.at < read.length))
    {
        const unsigned int open = xml_found(&read, read.at, "<", 1u);
        const unsigned int text_end = (open == REDDO2D_NONE) ? read.length : open;
        answer = xml_text_put(&read, read.at, text_end);
        read.at = text_end;
        read.refused_at = read.at;
        if ((answer != REDDO2D_READ) || (open == REDDO2D_NONE))
        {
            break;
        }
        if (xml_begins(&read, open, "</", 2u))
        {
            answer = xml_end_read(&read);
        }
        else if (xml_begins(&read, open, "<!", 2u) || xml_begins(&read, open, "<?", 2u))
        {
            answer = xml_other_read(&read);
        }
        else
        {
            answer = xml_start_read(&read);
        }
    }
    if ((answer == REDDO2D_READ) && (read.parent != REDDO2D_NONE))
    {
        answer = REDDO2D_MARKUP;
        read.refused_at = xml->nodes[read.parent].at;
    }
    if ((answer != REDDO2D_READ) && (args->line_out != EMBED_NULL))
    {
        *args->line_out = xml_line_of(args->text, args->length, read.refused_at);
    }
    return answer;
}

int reddo2d_xml_is(const Reddo2dXmlCfg *args)
{
    const Reddo2dXmlPiece piece = args->piece;
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = (embed_word)piece.length + 1u) ==
            piece.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->xml_read->text + piece.at, .other = args->name,
                       .bytes = piece.length) == 0);
}

unsigned int reddo2d_xml_attribute(const Reddo2dXmlCfg *args)
{
    const Reddo2dXml *const xml = args->xml_read;
    const Reddo2dXmlNode *const node = &xml->nodes[args->node];
    for (unsigned int at = node->first_attribute; at < (node->first_attribute + node->attributes); at += 1u)
    {
        if (EMBED_CALL(reddo2d_xml_is, Reddo2dXmlCfg, .xml_read = xml, .piece = xml->attributes[at].name,
                       .name = args->name))
        {
            return at;
        }
    }
    return REDDO2D_NONE;
}

// The code point of the entity of `length` bytes at `entity`, between its `&` and its `;`, into `point_out`. The
// answer is 1, or 0 where the entity names no code point
static int xml_entity_point(const char *entity, unsigned int length, unsigned int *point_out)
{
    for (unsigned int at = 0u; at < XML_NAMED; at += 1u)
    {
        if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_named[at], .cap = XML_ENTITY_MOST) == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entity, .other = s_named[at], .bytes = length) == 0))
        {
            *point_out = (unsigned char)s_named_bytes[at];
            return 1;
        }
    }
    const int hex = (length > 2u) && (entity[0] == '#') && ((entity[1] == 'x') || (entity[1] == 'X'));
    const unsigned int digits_at = hex ? 2u : 1u;
    if ((length <= digits_at) || (entity[0] != '#') ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = entity + digits_at, .cap = length - digits_at,
                    .other = hex ? s_hex : s_decimal) != (embed_word)(length - digits_at)))
    {
        return 0;
    }
    char digits[XML_ENTITY_MOST + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = entity + digits_at, .bytes = length - digits_at);
    digits[length - digits_at] = '\0';
    const embed_word point =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = EMBED_NULL, .base = hex ? 16u : 10u);
    if ((point == 0u) || (point > 0x10ffffu) || ((point >= 0xd800u) && (point <= 0xdfffu)))
    {
        return 0;
    }
    // the point is below 0x110000
    *point_out = (unsigned int)point;
    return 1;
}

// the code point `point` put at `out` in UTF-8, the bytes it takes, 0 where they pass `room`
static unsigned int xml_point_put(char *out, unsigned int room, unsigned int point)
{
    const unsigned int bytes = (point < 0x80u) ? 1u : ((point < 0x800u) ? 2u : ((point < 0x10000u) ? 3u : 4u));
    if (bytes > room)
    {
        return 0u;
    }
    static const unsigned char s_lead[5] = {0x00u, 0x00u, 0xc0u, 0xe0u, 0xf0u};
    for (unsigned int at = bytes - 1u; at > 0u; at -= 1u)
    {
        // each byte after the lead carries six bits of the point
        out[at] = (char)(0x80u | (point & 0x3fu));
        point >>= 6u;
    }
    out[0] = (char)((bytes == 1u) ? point : (s_lead[bytes] | point));
    return bytes;
}

unsigned int reddo2d_xml_unescaped(const Reddo2dXmlCfg *args)
{
    const char *const text = args->xml_read->text + args->piece.at;
    const unsigned int length = args->piece.length;
    unsigned int put = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        const char *const amp =
            args->cdata ? EMBED_NULL
                        : EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = '&');
        // the run before the entity, or the rest of the piece
        const unsigned int run = (amp != EMBED_NULL) ? (unsigned int)(amp - (text + at)) : (length - at);
        if ((put + run) >= args->room)
        {
            return REDDO2D_NONE;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out + put, .src = text + at, .bytes = run);
        put += run;
        at += run;
        if (amp == EMBED_NULL)
        {
            break;
        }
        const unsigned int reach = ((length - at) < (XML_ENTITY_MOST + 2u)) ? (length - at) : (XML_ENTITY_MOST + 2u);
        const char *const semicolon =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = reach, .byte = ';');
        unsigned int point = 0u;
        // the `;` lies inside the reach of the `&`
        if ((semicolon == EMBED_NULL) ||
            !xml_entity_point(text + at + 1u, (unsigned int)(semicolon - (text + at)) - 1u, &point))
        {
            return REDDO2D_NONE;
        }
        const unsigned int bytes = xml_point_put(args->out + put, args->room - put - 1u, point);
        if (bytes == 0u)
        {
            return REDDO2D_NONE;
        }
        put += bytes;
        at = (unsigned int)(semicolon - text) + 1u;
    }
    if (put >= args->room)
    {
        return REDDO2D_NONE;
    }
    args->out[put] = '\0';
    return put;
}

unsigned int reddo2d_xml_line(const Reddo2dXmlCfg *args)
{
    return xml_line_of(args->xml_read->text, args->xml_read->length, args->at);
}
