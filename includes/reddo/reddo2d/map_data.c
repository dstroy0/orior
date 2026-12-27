// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_data.c: the tiles of one layer in the text of its map file. The file parses as in the read of a map, and the head
// of the map reads as there. The walk finds the layer in the order of that read, as map_keys.c does for its keys.
//
// The text of a put goes out through a line over the bytes of the caller. Each number of CSV or of a list is a step,
// and a span jumps over the bytes between two numbers. The `tile` elements parse as a file of their own, and each one
// is a step. Base64 goes through one cell for the gids as bytes and for their compression
#include "map_data.h"
#include "../../codecs/base64/base64.h"
#include "../../codecs/deflate/deflate.h"
#include "../../codecs/zip/zip.h"
#include "../../codecs/zstd/zstd.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "map_internal.h"
#include "memoria_operor/memoria_operor.h"

// the blanks round a text, and the bytes of a number of JSON
static const char s_blanks[] = " \t\r\n";
static const char s_number[] = "+-.0123456789Ee";

// The most bytes that a put adds for a tile. That is a `tile` element with a gid of 10 digits, or a number of CSV with
// its comma and its line end. Then the most that it adds once: the tags that the text lacks, a line end and the 0
#define DATA_ELEMENT_BYTES 24u
#define DATA_NUMBER_BYTES (MAP_GID_DIGITS + 2u)
#define DATA_ONCE_BYTES 64u

// The head of a gzip file (RFC 1952). It has its two marks and the code of deflate, and a code of 255 for the system,
// which names none. Each other byte is 0. Then come the bytes of its CRC-32 and its count, which end it. Last are the
// bytes of the head and of the sum of a zlib stream (RFC 1950)
#define DATA_GZIP_HEAD 10u
#define DATA_GZIP_END 8u
#define DATA_ZLIB_HEAD 2u
#define DATA_ZLIB_END 4u
static const unsigned char s_gzip_head[DATA_GZIP_HEAD] = {0x1fu, 0x8bu, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0xffu};

// the tags that a put writes before and after its data, each at the bits of what the text lacks
static const char *const s_before[4] = {"", ">", "<data encoding=\"csv\">", "><data encoding=\"csv\">"};
static const char *const s_after[4] = {"", "</data>", "</data>", "</data></layer>"};

_Static_assert((REDDO2D_MAP_NO_END | REDDO2D_MAP_NO_DATA) == 3u, "each sum of the two bits must have its tags");

// whether the node `node` of `xml` is an element whose name is the terminated `name`
static int data_tmx_is(const Reddo2dXml *xml, unsigned int node, const char *name)
{
    return (xml->nodes[node].kind == REDDO2D_XML_ELEMENT) &&
           EMBED_CALL(reddo2d_xml.is, Reddo2dXmlCfg, .xml_read = xml, .piece = xml->nodes[node].name, .name = name);
}

// The bytes inside the element `node` of `xml` into `data`, from the end of its start tag to its end tag. An element
// that closes itself gives the `/>` that ends it. The answer is REDDO2D_MAP_NO_END for that element, else 0
static unsigned int data_tmx_inside(const Reddo2dXml *xml, unsigned int node, Reddo2dMapData *data)
{
    const Reddo2dXmlNode *const element = &xml->nodes[node];
    if (xml->text[element->end_at - 2u] == '/')
    {
        data->from = element->end_at - 2u;
        data->to = element->end_at;
        return REDDO2D_MAP_NO_END;
    }
    // the start tag ends at the first `>` past its last attribute, or past its name where it has none
    const Reddo2dXmlPiece last = (element->attributes == 0u)
                                     ? element->name
                                     : xml->attributes[element->first_attribute + element->attributes - 1u].value;
    const unsigned int at = last.at + last.length;
    const char *const close =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = xml->text + at, .cap = element->end_at - at, .byte = '>');
    // the parse found both tags inside the text, and the end tag starts at the last `<` of the element
    data->from = (unsigned int)(close - xml->text) + 1u;
    const char *const end_tag = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = xml->text + data->from,
                                           .cap = element->end_at - data->from, .byte = '<');
    data->to = (unsigned int)(end_tag - xml->text);
    return 0u;
}

// the blanks at the two ends of the bytes of `data` in `text` taken out of them
static void data_trimmed(const char *text, Reddo2dMapData *data)
{
    // each span lies inside the data
    data->from += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + data->from,
                                           .cap = data->to - data->from, .other = s_blanks);
    data->to -= (data->from == data->to)
                    ? 0u
                    : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + data->from,
                                               .cap = data->to - data->from, .other = s_blanks);
}

// The data of the layer element `node` of TMX into `data`. Data with an encoding is the text of its `data` element, and
// data with none is its `tile` elements. The answer is as for the place of the data
static unsigned int data_tmx_placed(const MapSource *source, unsigned int node, Reddo2dMapData *data)
{
    const Reddo2dXml *const xml = source->xml;
    const unsigned int end = xml->nodes[node].end;
    unsigned int found = node + 1u;
    while ((found < end) && !data_tmx_is(xml, found, "data"))
    {
        found = xml->nodes[found].end;
    }
    if (found >= end)
    {
        data->encoding = REDDO2D_MAP_CSV;
        data->lacks = data_tmx_inside(xml, node, data) | REDDO2D_MAP_NO_DATA;
        // the new element goes before the end tag of the layer, after each other element
        data->from = ((data->lacks & REDDO2D_MAP_NO_END) != 0u) ? data->from : data->to;
        return REDDO2D_READ;
    }
    const StatementWord encoding = map_word(source, found, "encoding");
    const StatementWord compression = map_word(source, found, "compression");
    const unsigned int first = found + 1u;
    if (encoding.length != 0u)
    {
        const unsigned int answer = map_data_coded(encoding, compression, &data->encoding, &data->compression);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        if ((first >= xml->nodes[found].end) || (xml->nodes[first].kind != REDDO2D_XML_TEXT))
        {
            return REDDO2D_RANGE;
        }
        data->from = xml->nodes[first].text.at;
        data->to = data->from + xml->nodes[first].text.length;
        return REDDO2D_READ;
    }
    for (unsigned int child = first; child < xml->nodes[found].end; child = xml->nodes[child].end)
    {
        if ((xml->nodes[child].kind != REDDO2D_XML_ELEMENT) || data_tmx_is(xml, child, "chunk"))
        {
            return REDDO2D_UNKNOWN;
        }
    }
    data->encoding = REDDO2D_MAP_ELEMENTS;
    data->lacks = data_tmx_inside(xml, found, data);
    return (compression.length == 0u) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The data of the layer object `node` of TMJ into `data`: a list of numbers, or a text with its encoding. The answer
// is as for the place of the data
static unsigned int data_tmj_placed(const MapSource *source, unsigned int node, Reddo2dMapData *data)
{
    const unsigned int member = cfg_json_member(source->text, source->tokens, node, "data");
    const CfgJsonToken *const token = &source->tokens[member];
    // a token of a map file lies inside its text, whose length is an unsigned int
    data->from = (unsigned int)token->start;
    data->to = (unsigned int)token->end;
    if ((member != 0u) && (token->type == CFG_JSON_ARRAY))
    {
        data->encoding = REDDO2D_MAP_LIST;
        data->from += 1u;
        data->to -= 1u;
        return REDDO2D_READ;
    }
    return ((member != 0u) && (token->type == CFG_JSON_STRING))
               ? map_data_coded(map_word(source, node, "encoding"), map_word(source, node, "compression"),
                                &data->encoding, &data->compression)
               : REDDO2D_UNKNOWN;
}

// The node of the layer `layer` of the parse into `node_out`. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or
// REDDO2D_NAME_UNKNOWN for a layer past the last or one that is not of tiles
static unsigned int data_layer_node(const MapParse *parse, const Reddo2dMapDataCfg *args, unsigned int *node_out)
{
    const int tmx = parse->source.kind == REDDO2D_MAP_TMX;
    unsigned int parent = REDDO2D_NONE;
    unsigned int answer = REDDO2D_READ;
    *node_out = tmx ? map_tmx_layer_node(&parse->xml, args->layer) : REDDO2D_NONE;
    answer = tmx ? answer : map_tmj_layer_node(&parse->source, args->layer, args->owner, node_out, &parent);
    if ((answer != REDDO2D_READ) || (*node_out == REDDO2D_NONE))
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_NAME_UNKNOWN;
    }
    const int tiles = tmx ? data_tmx_is(&parse->xml, *node_out, "layer")
                          : statement_word_is(map_word(&parse->source, *node_out, "type"), "tilelayer");
    return tiles ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
}

// The place of the data of the layer of `args` in the parse into its `data_out`, which a refusal does not change: the
// answer
static unsigned int data_placed(const MapParse *parse, const Reddo2dMapDataCfg *args)
{
    const MapSource *const source = &parse->source;
    const int tmx = source->kind == REDDO2D_MAP_TMX;
    Reddo2dMapData data = {0u};
    // the counts give the root of the map in TMX, and the root of TMJ is its first token
    MapCounts counts = {0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u}};
    Reddo2dMap map;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &map, .val = 0, .bytes = EMBED_SIZEOF(map));
    unsigned int answer = tmx ? map_tmx_counted(&parse->xml, &counts) : REDDO2D_READ;
    MapRead read = {source, &map, args->owner, counts.root};
    answer = (answer == REDDO2D_READ) ? map_head_filled(&read, counts.root) : answer;
    unsigned int node = REDDO2D_NONE;
    answer = (answer == REDDO2D_READ) ? data_layer_node(parse, args, &node) : answer;
    data.columns = map.width;
    data.rows = map.height;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "width"), 65535.0, &data.columns) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "height"), 65535.0, &data.rows) : answer;
    if ((answer == REDDO2D_READ) && ((data.columns != map.width) || (data.rows != map.height)))
    {
        answer = REDDO2D_RANGE;
    }
    if (answer == REDDO2D_READ)
    {
        answer = tmx ? data_tmx_placed(source, node, &data) : data_tmj_placed(source, node, &data);
    }
    if ((answer == REDDO2D_READ) && (data.encoding == REDDO2D_MAP_BASE64))
    {
        data_trimmed(args->text, &data);
    }
    if (answer == REDDO2D_READ)
    {
        *args->data_out = data;
    }
    return answer;
}

unsigned int reddo2d_map_data_found(const Reddo2dMapDataCfg *args)
{
    MapParse parse;
    unsigned int line = 0u;
    unsigned int answer = map_parsed(args->text, args->length, &parse, args->owner, &line);
    if (answer == REDDO2D_READ)
    {
        answer = data_placed(&parse, args);
    }
    // the one release: a refusal of the parse can come with its cell taken, and the end looks at the cell
    map_parse_ended(&parse, args->owner);
    return answer;
}

// the bytes of the data `data` in `text`, none where the text lacks a part of it
static StatementWord data_word(const char *text, const Reddo2dMapData *data)
{
    return (StatementWord){text + data->from, (data->lacks == 0u) ? (data->to - data->from) : 0u};
}

// The numbers of the list `list` into the `places` gids at `gids`, each as the read of a map reads a number of TMJ. The
// answer is REDDO2D_READ, REDDO2D_NUMBER, or REDDO2D_RANGE for a number past a gid or another count of numbers
static unsigned int data_list_read(StatementWord list, embed_u32 *gids, unsigned int places)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < list.length)
    {
        // each span lies inside the data, whose length is an unsigned int
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = list.text + at, .cap = list.length - at,
                                       .other = MAP_CSV_BETWEEN);
        if (at == list.length)
        {
            break;
        }
        const StatementWord number = {list.text + at,
                                      (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = list.text + at,
                                                               .cap = list.length - at, .other = s_number)};
        const unsigned int answer =
            (count == places) ? REDDO2D_RANGE
                              : ((number.length == 0u) ? REDDO2D_NUMBER : map_whole(number, MAP_GID_TOP, &gids[count]));
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        count += 1u;
        at += number.length;
    }
    return (count == places) ? REDDO2D_READ : REDDO2D_RANGE;
}

// The `tile` elements `inside` parsed into `parse`. Bytes with no element take no cell, and the parse then has no node.
// The caller ends the parse for each answer
static unsigned int data_elements_parsed(StatementWord inside, MapParse *parse, const CellOwner *owner)
{
    unsigned int line = 0u;
    *parse = (MapParse){.cell = EMBED_NULL};
    const embed_word blank =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = inside.text, .cap = inside.length, .other = s_blanks);
    return (blank == inside.length) ? REDDO2D_READ : map_parsed(inside.text, inside.length, parse, owner, &line);
}

// The gids of the `tile` elements `inside` into the `places` gids at `gids`, 0 for an element with no gid and for each
// place past the last element. The answer is as for the read
static unsigned int data_elements_read(StatementWord inside, embed_u32 *gids, unsigned int places,
                                       const CellOwner *owner)
{
    MapParse parse;
    unsigned int count = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = gids, .val = 0, .bytes = (embed_word)places * EMBED_SIZEOF(embed_u32));
    unsigned int answer = data_elements_parsed(inside, &parse, owner);
    for (unsigned int node = 0u; (answer == REDDO2D_READ) && (node < parse.xml.nodes_count);
         node = parse.xml.nodes[node].end)
    {
        if (data_tmx_is(&parse.xml, node, "tile"))
        {
            answer = (count == places) ? REDDO2D_RANGE
                                       : map_whole(map_word(&parse.source, node, "gid"), MAP_GID_TOP, &gids[count]);
            count += 1u;
        }
    }
    map_parse_ended(&parse, owner);
    return answer;
}

unsigned int reddo2d_map_data_read(const Reddo2dMapDataCfg *args)
{
    const Reddo2dMapData *const data = args->data;
    // the head of the map bounds the places of a layer by REDDO2D_MAP_PLACES
    const unsigned int places = data->columns * data->rows;
    const StatementWord word = data_word(args->text, data);
    // a layer that lacks a part of its data has no byte of it, and thus it reads as elements with no `tile`
    if ((data->encoding == REDDO2D_MAP_ELEMENTS) || (data->lacks != 0u))
    {
        return data_elements_read(word, args->gids_out, places, args->owner);
    }
    return (data->encoding == REDDO2D_MAP_LIST)
               ? data_list_read(word, args->gids_out, places)
               : map_gids_read(word, data->encoding, data->compression, args->gids_out, places, args->owner);
}

// The most bytes of `raw` bytes in the compression `compression`, 0 for none. The bound of zlib is that of its own
// compressBound for the settings of data_packed
static unsigned long long data_packed_bound(unsigned int compression, unsigned long long raw)
{
    const unsigned long long zlib = raw + (raw >> 12u) + (raw >> 14u) + (raw >> 25u) + 13ULL;
    const unsigned long long bounds[REDDO2D_MAP_ZSTD + 1u] = {
        0ULL, zlib, zlib + (DATA_GZIP_HEAD - DATA_ZLIB_HEAD) + (DATA_GZIP_END - DATA_ZLIB_END), zstd_encode_bound(raw)};
    return bounds[compression];
}

unsigned long long reddo2d_map_data_bytes(const Reddo2dMapDataCfg *args)
{
    const Reddo2dMapData *const data = args->data;
    const unsigned long long places = (unsigned long long)data->columns * data->rows;
    const unsigned long long raw = places * 4ULL;
    if (data->encoding == REDDO2D_MAP_BASE64)
    {
        const int plain = data->compression == REDDO2D_MAP_PLAIN;
        return base64_encode_bound(plain ? raw : data_packed_bound(data->compression, raw)) + 1ULL;
    }
    const unsigned long long each = (data->encoding == REDDO2D_MAP_ELEMENTS) ? DATA_ELEMENT_BYTES : DATA_NUMBER_BYTES;
    return (data->to - data->from) + (places * each) + DATA_ONCE_BYTES;
}

// The `raw_bytes` bytes at `raw` in the compression `compression` into the `room` bytes at `out`. The answer is their
// count, or ENGINE_BYTES_ERROR where the pool has no cell for the encode.
//
// A gzip file is its head, the deflate data of a zlib stream, and then the CRC-32 and the count of its bytes. The head
// of the stream goes under the last bytes of the head of gzip. The CRC-32 goes over the sum of the stream
static long long data_packed(unsigned int compression, const unsigned char *raw, unsigned long long raw_bytes,
                             unsigned char *out, unsigned long long room)
{
    if (compression == REDDO2D_MAP_ZSTD)
    {
        return zstd_encode(&(EngineBytesRequest){.in = raw, .in_bytes = raw_bytes, .out = out, .out_capacity = room});
    }
    const int gzip = compression == REDDO2D_MAP_GZIP;
    const unsigned long long front = gzip ? (DATA_GZIP_HEAD - DATA_ZLIB_HEAD) : 0ULL;
    const long long made = deflate_zlib_encode(&(DeflateZlibRequest){.in = raw,
                                                                     .in_bytes = raw_bytes,
                                                                     .out = out + front,
                                                                     .out_capacity = room - front,
                                                                     .recipe = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT}});
    if (!gzip || (made < 0LL))
    {
        return gzip ? ENGINE_BYTES_ERROR : made;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_gzip_head, .bytes = EMBED_SIZEOF(s_gzip_head));
    // a count that is not an error is not negative
    unsigned char *const end = out + front + (unsigned long long)made - DATA_ZLIB_END;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = end, .val = zip_crc32(raw, raw_bytes),
                     .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = end + 4, .val = raw_bytes, .width = MMGR_ENDIAN_32);
    // the file is inside the room, whose size a long long holds
    return (long long)(end - out) + (long long)DATA_GZIP_END;
}

// the gids of `args` as base64 into its output, their count into `length_out`: the answer
static unsigned int data_base64_put(const Reddo2dMapDataCfg *args, unsigned int places)
{
    const unsigned int compression = args->data->compression;
    const unsigned long long raw = (unsigned long long)places * 4ULL;
    const unsigned long long packed = data_packed_bound(compression, raw);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)(raw + packed), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = cell + ((embed_word)place * 4u),
                         .val = args->gids[place], .width = MMGR_ENDIAN_32);
    }
    const int plain = compression == REDDO2D_MAP_PLAIN;
    // the room of the gids is far below the top of a long long
    const long long made = plain ? (long long)raw : data_packed(compression, cell, raw, cell + raw, packed);
    // a count that is not an error is not negative
    const long long encoded = (made < 0LL) ? ENGINE_BYTES_ERROR
                                           : base64_encode(&(EngineBytesRequest){.in = plain ? cell : (cell + raw),
                                                                                 .in_bytes = (unsigned long long)made,
                                                                                 .out = (unsigned char *)args->out,
                                                                                 .out_capacity = args->room});
    g_platform_guard->buf_release(cell, args->owner);
    if (encoded < 0LL)
    {
        // the bound of each compression holds, and thus its error is a cell that the pool did not have
        return (made < 0LL) ? REDDO2D_NO_CELL : REDDO2D_TOO_LARGE;
    }
    *args->length_out = (unsigned long long)encoded;
    return REDDO2D_READ;
}

// The `places` gids at `gids` in the place of the numbers of `word` onto `line`, with each byte between two numbers.
// `digits` holds the bytes of a number. The answer is REDDO2D_READ, REDDO2D_NUMBER for a place with no number, or
// REDDO2D_RANGE for another count of numbers
static unsigned int data_numbers_put(StatementWord word, const char *digits, const embed_u32 *gids, unsigned int places,
                                     VerbaLinea *line)
{
    unsigned int at = 0u;
    for (unsigned int place = 0u; place <= places; place += 1u)
    {
        // each span lies inside the data, whose length is an unsigned int
        const unsigned int between = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text + at,
                                                              .cap = word.length - at, .other = MAP_CSV_BETWEEN);
        (void)mmgr_line_put_n(line, word.text + at, between);
        at += between;
        if ((at == word.length) || (place == places))
        {
            return ((at == word.length) && (place == places)) ? REDDO2D_READ : REDDO2D_RANGE;
        }
        const unsigned int number = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text + at,
                                                             .cap = word.length - at, .other = digits);
        if (number == 0u)
        {
            return REDDO2D_NUMBER;
        }
        mmgr_line_decimal(line, gids[place], 1u);
        at += number;
    }
    return REDDO2D_READ;
}

// The gids of `args` as new CSV onto `line`, a line for each row of the map where `rows` is not 0. A JSON text can have
// no line end in it, and it gets one line
static void data_csv_put(const Reddo2dMapDataCfg *args, unsigned int places, int rows, VerbaLinea *line)
{
    if (rows)
    {
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        mmgr_line_decimal(line, args->gids[place], 1u);
        if ((place + 1u) < places)
        {
            mmgr_line_ch(line, ',');
        }
        if (rows && (((place + 1u) % args->data->columns) == 0u))
        {
            mmgr_line_ch(line, '\n');
        }
    }
}

// The `places` gids at `gids` into the `tile` elements `inside` onto `line`. A gid takes the place of the value of its
// element, or goes in as an attribute where the element has none. Each other byte stays. The places past the last
// element get an element each, up to the last one with a gid. The answer is REDDO2D_READ or a refusal
static unsigned int data_elements_put(StatementWord inside, const embed_u32 *gids, unsigned int places,
                                      const CellOwner *owner, VerbaLinea *line)
{
    MapParse parse;
    unsigned int place = 0u;
    unsigned int at = 0u;
    unsigned int end = 0u;
    unsigned int answer = data_elements_parsed(inside, &parse, owner);
    const Reddo2dXml *const xml = &parse.xml;
    for (unsigned int node = 0u; (answer == REDDO2D_READ) && (node < xml->nodes_count); node = xml->nodes[node].end)
    {
        const Reddo2dXmlNode *const element = &xml->nodes[node];
        if (!data_tmx_is(xml, node, "tile"))
        {
            continue;
        }
        if (place == places)
        {
            answer = REDDO2D_RANGE;
            break;
        }
        const unsigned int attribute =
            EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = xml, .node = node, .name = "gid");
        const int given = attribute != REDDO2D_NONE;
        if (given || (gids[place] != 0u))
        {
            const Reddo2dXmlPiece piece = given ? xml->attributes[attribute].value : element->name;
            const unsigned int before = given ? piece.at : (piece.at + piece.length);
            (void)mmgr_line_put_n(line, inside.text + at, before - at);
            mmgr_line_put(line, given ? "" : " gid=\"");
            mmgr_line_decimal(line, gids[place], 1u);
            mmgr_line_put(line, given ? "" : "\"");
            at = piece.at + piece.length;
        }
        place += 1u;
        end = element->end_at;
    }
    map_parse_ended(&parse, owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    (void)mmgr_line_put_n(line, inside.text + at, end - at);
    // the places with no gid at the end of the layer, from the bytes of 0 there
    const embed_word empty = EMBED_CALL(memor.run_last, MemoriaCfg, .src = gids,
                                        .bytes = (embed_word)places * EMBED_SIZEOF(*gids), .val = 0) /
                             EMBED_SIZEOF(*gids);
    // the empty places are `places` at most
    for (const unsigned int last = places - (unsigned int)empty; place < last; place += 1u)
    {
        mmgr_line_put(line, "<tile");
        if (gids[place] != 0u)
        {
            mmgr_line_put(line, " gid=\"");
            mmgr_line_decimal(line, gids[place], 1u);
            mmgr_line_ch(line, '"');
        }
        mmgr_line_put(line, "/>");
    }
    (void)mmgr_line_put_n(line, inside.text + end, inside.length - end);
    return REDDO2D_READ;
}

unsigned int reddo2d_map_data_put(const Reddo2dMapDataCfg *args)
{
    const Reddo2dMapData *const data = args->data;
    // the head of the map bounds the places of a layer by REDDO2D_MAP_PLACES
    const unsigned int places = data->columns * data->rows;
    const StatementWord word = data_word(args->text, data);
    *args->length_out = 0ULL;
    if (data->encoding == REDDO2D_MAP_BASE64)
    {
        return data_base64_put(args, places);
    }
    VerbaLinea line = mmgr_line_over(args->out, (embed_word)args->room);
    unsigned int answer = REDDO2D_READ;
    mmgr_line_put(&line, s_before[data->lacks]);
    if (data->encoding == REDDO2D_MAP_ELEMENTS)
    {
        answer = data_elements_put(word, args->gids, places, args->owner, &line);
    }
    else if ((data->lacks != 0u) || ((data->encoding == REDDO2D_MAP_CSV) && map_escaped(word)))
    {
        data_csv_put(args, places, data->lacks != 0u, &line);
    }
    else
    {
        const char *const digits = (data->encoding == REDDO2D_MAP_LIST) ? s_number : MAP_DIGITS;
        answer = data_numbers_put(word, digits, args->gids, places, &line);
    }
    mmgr_line_put(&line, s_after[data->lacks]);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the finish answers 0 for a full line and for an empty one, and `tile` elements with no byte are a text
    const embed_word length = mmgr_line_finish(&line);
    if (mmgr_line_ok(&line) == EMBED_FALSE)
    {
        return REDDO2D_TOO_LARGE;
    }
    *args->length_out = length;
    return REDDO2D_READ;
}
