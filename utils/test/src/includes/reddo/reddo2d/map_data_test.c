// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_data_test.c: the check of the data of a layer of tiles in the text of its file. The encode of base64 gives the
// texts of RFC 4648, and the decode gives their bytes again.
//
// Each form of the data of a layer gives its gids, and a put of other gids gives the text of the same form. The file
// with that text then reads back to those gids. The forms are CSV, a list of TMJ, base64 in each compression, and
// `tile` elements. A layer with no data gets data. Each data that a put cannot write is a refusal with its reason, and
// each cell goes back
#include "../../../../../../includes/codecs/base64/base64.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/map.h"
#include "../../../../../../includes/reddo/reddo2d/map_data.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of the output of an encode in the check
#define ENCODE_BYTES 16u

// the sides of the greatest map of the check in tiles, its places, and the bytes of a text of the check
#define WIDE_SIDE 64u
#define WIDE_PLACES (WIDE_SIDE * WIDE_SIDE)
#define TEXT_BYTES 131072u

// the start of a TMX map of 2 by 2 tiles, up to the data of its one layer, and its end
#define TMX_MAP "<map width=\"2\" height=\"2\" tilewidth=\"8\" tileheight=\"8\">"
#define TMX_LAYER TMX_MAP "<layer name=\"l\" width=\"2\" height=\"2\">"
#define TMX_END "</layer></map>"
// the same of a TMJ map
#define TMJ_MAP "{\"width\": 2, \"height\": 2, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": ["
#define TMJ_LAYER TMJ_MAP "{\"type\": \"tilelayer\", \"name\": \"l\", "
#define TMJ_END ", \"width\": 2, \"height\": 2}]}"

static Reddo2dMapData s_data;
static embed_u32 s_gids[WIDE_PLACES];
static char s_out[TEXT_BYTES];
static char s_text[TEXT_BYTES];
static unsigned long long s_length;

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = TEXT_BYTES);
}

// whether `count` bytes at `left` and `right` are the same
static int same(const void *left, const void *right, embed_word count)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = count) == 0;
}

// Whether the bytes of the terminated `text` encode to the terminated `expected` into an output of its exact size.
// The decode must then give the bytes of `text`, and an output one byte smaller must be an error
static int encodes(const char *text, const char *expected)
{
    unsigned char out[ENCODE_BYTES] = {0u};
    unsigned char back[ENCODE_BYTES] = {0u};
    const unsigned int bytes = length_of(text);
    const unsigned int length = length_of(expected);
    // Explicit cast reads the text as its bytes
    const EngineBytesRequest encode = {
        .in = (const unsigned char *)text, .in_bytes = bytes, .out = out, .out_capacity = length};
    const EngineBytesRequest decode = {.in = out, .in_bytes = length, .out = back, .out_capacity = EMBED_SIZEOF(back)};
    EngineBytesRequest small = encode;
    small.out_capacity = length - 1u;
    return (base64_encode_bound(bytes) == length) && (base64_encode(&encode) == (long long)length) &&
           same(out, expected, length) && (base64_decode(&decode) == (long long)bytes) && same(back, text, bytes) &&
           (base64_encode(&small) == ENGINE_BYTES_ERROR);
}

static void encode_checked(void)
{
    cli_check(encodes("f", "Zg==") && encodes("fo", "Zm8=") && encodes("foo", "Zm9v") && encodes("foob", "Zm9vYg==") &&
                  encodes("foobar", "Zm9vYmFy"),
              "the encode of base64 gives the texts of RFC 4648 with their pads, and no text into too small an output");
    static const unsigned char high[3] = {0xfbu, 0xffu, 0xbfu};
    unsigned char out[4] = {0u};
    cli_check((base64_encode(&(EngineBytesRequest){
                   .in = high, .in_bytes = EMBED_SIZEOF(high), .out = out, .out_capacity = EMBED_SIZEOF(out)}) == 4) &&
                  same(out, "+/+/", EMBED_SIZEOF(out)),
              "the encode of base64 gives the digits + and / for high bytes");
    cli_check(
        (base64_encode_bound(0ULL) == 0ULL) && (base64_encode_bound(16ULL) == 24ULL) &&
            (base64_encode(&(EngineBytesRequest){.in = high, .in_bytes = 0ULL, .out = out, .out_capacity = 0ULL}) == 0),
        "no byte gives no byte of base64, and 16 bytes give 24");
}

// the place of the data of the layer `layer` of `text` into s_data: the answer
static unsigned int found(const char *text, unsigned int layer)
{
    s_data = (Reddo2dMapData){0u};
    return EMBED_CALL(reddo2d_map_data.found, Reddo2dMapDataCfg, .text = text, .length = length_of(text),
                      .layer = layer, .data_out = &s_data, .owner = g_view_owner);
}

// the gids of s_data in `text` into s_gids: the answer
static unsigned int read_back(const char *text)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_gids, .val = 0xa5, .bytes = EMBED_SIZEOF(s_gids));
    return EMBED_CALL(reddo2d_map_data.read, Reddo2dMapDataCfg, .text = text, .data = &s_data, .gids_out = s_gids,
                      .owner = g_view_owner);
}

// The gids at `gids` put as the data s_data of `text` into `room` bytes of s_out, their count into s_length: the
// answer
static unsigned int put(const char *text, const embed_u32 *gids, unsigned long long room)
{
    s_length = TEXT_BYTES;
    return EMBED_CALL(reddo2d_map_data.put, Reddo2dMapDataCfg, .text = text, .data = &s_data, .gids = gids,
                      .out = s_out, .room = room, .length_out = &s_length, .owner = g_view_owner);
}

// whether the layer `layer` of `text` has the `places` gids at `gids`
static int holds(const char *text, unsigned int layer, const embed_u32 *gids, unsigned int places)
{
    return (found(text, layer) == REDDO2D_READ) && (read_back(text) == REDDO2D_READ) &&
           ((s_data.columns * s_data.rows) == places) &&
           same(s_gids, gids, (embed_word)places * EMBED_SIZEOF(embed_u32));
}

// Whether the layer `layer` of `text` has the `places` gids `before`, and a put of the gids `after` gives a text inside
// the bytes that the module counts. The file with that text in its place goes into s_text, and it must have those gids.
// An output with no room for the text must be a refusal, and each cell must go back
static int changed(const char *text, unsigned int layer, const embed_u32 *before, const embed_u32 *after,
                   unsigned int places)
{
    const embed_word in_use = mmgr_owner_in_use(g_view_owner);
    const unsigned int length = length_of(text);
    int right = holds(text, layer, before, places);
    const Reddo2dMapData data = s_data;
    const unsigned long long bytes = EMBED_CALL(reddo2d_map_data.bytes, Reddo2dMapDataCfg, .data = &data);
    right = right && (bytes <= TEXT_BYTES) && (put(text, after, bytes) == REDDO2D_READ) && (s_length <= bytes);
    if (right)
    {
        VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
        (void)mmgr_line_put_n(&line, text, data.from);
        (void)mmgr_line_put_n(&line, s_out, (embed_word)s_length);
        (void)mmgr_line_put_n(&line, text + data.to, length - data.to);
        right = (mmgr_line_finish(&line) != 0u) && holds(s_text, layer, after, places);
    }
    s_data = data;
    right = right && (put(text, after, s_length / 2ULL) == REDDO2D_TOO_LARGE) && (s_length == 0ULL);
    return right && (mmgr_owner_in_use(g_view_owner) == in_use);
}

// Whether the text s_text of the last change is the terminated `start`, `data` and `end` one after the other
static int whole_is(const char *start, const char *data, const char *end)
{
    VerbaLinea line = mmgr_line_over(s_out, EMBED_SIZEOF(s_out));
    mmgr_line_put(&line, start);
    mmgr_line_put(&line, data);
    mmgr_line_put(&line, end);
    const embed_word length = mmgr_line_finish(&line);
    return (length != 0u) && same(s_text, s_out, length + 1u);
}

// the gids 1 to 4, the gids of most maps of the check
static const embed_u32 s_four[4] = {1u, 2u, 3u, 4u};
static const embed_u32 s_none[4] = {0u, 0u, 0u, 0u};

static void numbers_checked(void)
{
    static const embed_u32 seven[4] = {1u, 7u, 3u, 4u};
    static const embed_u32 flipped[4] = {2147483649u, 2u, 3u, 4u};
    static const embed_u32 last[4] = {1u, 2u, 3u, 0u};
    static const char csv[] = TMX_LAYER "<data encoding=\"csv\">\n1,2,\n3,4\n</data>" TMX_END;
    static const char list[] = TMJ_LAYER "\"data\": [1, 2, 3, 4]" TMJ_END;
    cli_check(changed(csv, 0u, s_four, seven, 4u) &&
                  whole_is(TMX_LAYER "<data encoding=\"csv\">", "\n1,7,\n3,4\n", "</data>" TMX_END),
              "a put into CSV writes the gid and keeps each byte between two numbers");
    cli_check(changed(csv, 0u, s_four, flipped, 4u) &&
                  whole_is(TMX_LAYER "<data encoding=\"csv\">", "\n2147483649,2,\n3,4\n", "</data>" TMX_END),
              "a put into CSV writes a gid with a flip in its 10 digits");
    cli_check(changed(list, 0u, s_four, last, 4u) && whole_is(TMJ_LAYER "\"data\": [", "1, 2, 3, 0", "]" TMJ_END),
              "a put into a list of TMJ writes the gid and keeps the blanks of the list");
    cli_check(changed(TMJ_LAYER "\"data\": [1e0,2.0,\n3 ,4]" TMJ_END, 0u, s_four, seven, 4u) &&
                  whole_is(TMJ_LAYER "\"data\": [", "1,7,\n3 ,4", "]" TMJ_END),
              "a list of TMJ with an exponent and a point reads as the read of a map reads it, and a put replaces it");
    cli_check(changed(TMJ_LAYER "\"encoding\": \"csv\", \"data\": \"1,2,3,4\"" TMJ_END, 0u, s_four, seven, 4u) &&
                  whole_is(TMJ_LAYER "\"encoding\": \"csv\", \"data\": \"", "1,7,3,4", "\"" TMJ_END),
              "a text of CSV in TMJ reads, and a put keeps its quotes");
}

static void base64_checked(void)
{
    static const embed_u32 flipped[4] = {1u, 2u, 2147483649u, 4u};
    static const char *const compressions[2] = {"", " compression=\"\""};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        static char start[512];
        VerbaLinea line = mmgr_line_over(start, EMBED_SIZEOF(start));
        mmgr_line_put(&line, TMX_LAYER "<data encoding=\"base64\"");
        mmgr_line_put(&line, compressions[at]);
        mmgr_line_put(&line, ">\n   ");
        static char text[512];
        VerbaLinea whole = mmgr_line_over(text, EMBED_SIZEOF(text));
        const embed_word written = mmgr_line_finish(&line);
        mmgr_line_put(&whole, start);
        mmgr_line_put(&whole, "AQAAAAIAAAADAAAABAAAAA==\n  </data>" TMX_END);
        cli_check((written != 0u) && (mmgr_line_finish(&whole) != 0u) && changed(text, 0u, s_four, flipped, 4u) &&
                      whole_is(start, "AQAAAAIAAAABAACABAAAAA==", "\n  </data>" TMX_END),
                  "a put into base64 with no compression writes the gids, and keeps the blanks round the text");
    }
    cli_check(changed(TMJ_LAYER
                      "\"encoding\": \"base64\", \"compression\": \"\", \"data\": \"AQAAAAIAAAADAAAABAAAAA==\"" TMJ_END,
                      0u, s_four, flipped, 4u) &&
                  whole_is(TMJ_LAYER "\"encoding\": \"base64\", \"compression\": \"\", \"data\": \"",
                           "AQAAAAIAAAABAACABAAAAA==", "\"" TMJ_END),
              "a put into the base64 of TMJ keeps its quotes");
}

// A JSON text can have an escape for a slash of base64 and for a line end of CSV. The read of the data and the read of
// the map take both, and a put writes a text with no escape
static void escapes_checked(void)
{
    static const embed_u32 before[4] = {1u, 1073741823u, 2164260863u, 4u};
    static const char slashes[] =
        TMJ_LAYER "\"encoding\": \"base64\", \"data\": \"AQAAAP\\/\\/\\/z\\/\\/\\/\\/+ABAAAAA==\"" TMJ_END;
    static const char lines[] = TMJ_LAYER "\"encoding\": \"csv\", \"data\": \"1,2,\\n3,4\"" TMJ_END;
    static const char broken[] = TMJ_LAYER "\"encoding\": \"base64\", \"data\": \"AQAA\\u0021AIA\"" TMJ_END;
    static Reddo2dMap map;
    unsigned int line_number = 0u;
    cli_check(changed(slashes, 0u, before, s_four, 4u), "a base64 text of TMJ with an escape before each slash reads");
    cli_check((EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = slashes, .length = length_of(slashes), .map = &map,
                          .owner = g_view_owner, .line_out = &line_number) == REDDO2D_READ) &&
                  same(map.gids, before, EMBED_SIZEOF(before)),
              "a map with such a text reads");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &map, .owner = g_view_owner);
    cli_check(changed(lines, 0u, s_four, before, 4u), "a text of CSV of TMJ with an escape for its line end reads");
    const embed_word in_use = mmgr_owner_in_use(g_view_owner);
    cli_check((found(broken, 0u) == REDDO2D_READ) && (read_back(broken) == REDDO2D_NUMBER) &&
                  (mmgr_owner_in_use(g_view_owner) == in_use),
              "an escape that is no digit of base64 is a refusal, with its cells back");
}

// The gids of a map of 4 by 3 in each compression, as other programs wrote them. A put must give a text that the read
// of the data and the read of the map both give back
static void compressions_checked(void)
{
    static const embed_u32 before[12] = {0u, 0u, 3u | REDDO2D_MAP_FLIP_ACROSS, 0u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 4u};
    static const embed_u32 after[12] = {1u, 2u, 2147483649u, 4u, 5u, 0u, 0u, 0u, 0u, 9u, 0u, 4u};
    static const char *const forms[3][2] = {
        {"zlib", "eJxjYIAAZgaGBhDNCuVjAywMDAwAE9gAjQ=="},
        {"gzip", "H4sIAAAAAAAC/2NggABmBoYGEM3KgBuwMDAwAACgYgZwMAAAAA=="},
        {"zstd", "KLUv/SAwtQAAYAAAAwAAgAUABAAAAAMAOMMsjGAACw=="},
    };
    static Reddo2dMap map;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        static char text[1024];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "<map width=\"4\" height=\"3\" tilewidth=\"8\" tileheight=\"8\"><layer name=\"l\">"
                             "<data encoding=\"base64\" compression=\"");
        mmgr_line_put(&line, forms[at][0]);
        mmgr_line_put(&line, "\">");
        mmgr_line_put(&line, forms[at][1]);
        mmgr_line_put(&line, "</data></layer></map>");
        unsigned int line_number = 0u;
        const int right = (mmgr_line_finish(&line) != 0u) && changed(text, 0u, before, after, 12u) &&
                          (EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = s_text, .length = length_of(s_text),
                                      .map = &map, .owner = g_view_owner, .line_out = &line_number) == REDDO2D_READ) &&
                          same(map.gids, after, EMBED_SIZEOF(after));
        cli_check(right, "a put into zlib, gzip and zstd gives a text that reads back to its gids");
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &map, .owner = g_view_owner);
    }
}

static void elements_checked(void)
{
    static const embed_u32 before[4] = {1u, 0u, 3u, 2147483652u};
    static const embed_u32 after[4] = {1u, 5u, 0u, 2147483652u};
    static const embed_u32 one[4] = {1u, 0u, 0u, 0u};
    static const embed_u32 third[4] = {1u, 0u, 9u, 0u};
    static const char all[] = TMX_LAYER
        "<data>\n <tile gid=\"1\"/><tile/>\n <!-- 3 --><tile gid='3'/><tile gid=\"2147483652\"/>\n</data>" TMX_END;
    cli_check(
        changed(all, 0u, before, after, 4u) &&
            whole_is(TMX_LAYER "<data>",
                     "\n <tile gid=\"1\"/><tile gid=\"5\"/>\n <!-- 3 --><tile gid='0'/><tile gid=\"2147483652\"/>\n",
                     "</data>" TMX_END),
        "a tile element with no gid is 0, and a put writes each gid into its element and keeps the rest");
    cli_check(changed(TMX_LAYER "<data><tile gid=\"1\"/>\n</data>" TMX_END, 0u, one, third, 4u) &&
                  whole_is(TMX_LAYER "<data>", "<tile gid=\"1\"/><tile/><tile gid=\"9\"/>\n", "</data>" TMX_END),
              "a layer of fewer tile elements than its places is empty in the rest, and a put adds up to its last gid");
    cli_check(changed(TMX_LAYER "<data><tile gid=\"1\"/></data>" TMX_END, 0u, one, s_none, 4u) &&
                  whole_is(TMX_LAYER "<data>", "<tile gid=\"0\"/>", "</data>" TMX_END),
              "a put of no gid adds no tile element");
    cli_check(changed(TMX_LAYER "<data></data>" TMX_END, 0u, s_none, third, 4u) &&
                  whole_is(TMX_LAYER "<data>", "<tile gid=\"1\"/><tile/><tile gid=\"9\"/>", "</data>" TMX_END),
              "a put into data with no tile element adds them");
    cli_check(changed(TMX_LAYER "<data/>" TMX_END, 0u, s_none, third, 4u) &&
                  whole_is(TMX_LAYER "<data", "><tile gid=\"1\"/><tile/><tile gid=\"9\"/></data>", TMX_END),
              "a put into a data element that closes itself opens it");
}

static void empties_checked(void)
{
    cli_check(
        changed(TMX_MAP "<layer name=\"a/\"/></map>", 0u, s_none, s_four, 4u) &&
            whole_is(TMX_MAP "<layer name=\"a/\"", "><data encoding=\"csv\">\n1,2,\n3,4\n</data></layer>", "</map>"),
        "a layer element that closes itself is empty, and a put gives it data in CSV");
    cli_check(changed(TMX_LAYER "<properties/>" TMX_END, 0u, s_none, s_four, 4u) &&
                  whole_is(TMX_LAYER "<properties/>", "<data encoding=\"csv\">\n1,2,\n3,4\n</data>", TMX_END),
              "a layer with no data element is empty, and a put gives it one after the others");
}

// the layers count in the order of the read of a map, through a group, and a file can start with a byte order mark
static void layers_checked(void)
{
    static const embed_u32 other[4] = {4u, 3u, 2u, 1u};
    static const char tmx[] = "\xef\xbb\xbf" TMX_MAP "<objectgroup/><group><layer><data encoding=\"csv\">1,2,3,4</data>"
                              "</layer></group><imagelayer/></map>";
    static const char tmj[] = "\xef\xbb\xbf" TMJ_MAP "{\"type\": \"objectgroup\"}, {\"type\": \"group\", \"layers\": "
                              "[{\"type\": \"tilelayer\", \"data\": [1,2,3,4]}]}, {\"type\": \"imagelayer\"}]}";
    static const char *const texts[2] = {tmx, tmj};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        cli_check(changed(texts[at], 1u, s_four, other, 4u),
                  "a layer of tiles in a group has its data, in a file that starts with a byte order mark");
        cli_check((found(texts[at], 0u) == REDDO2D_NAME_UNKNOWN) && (found(texts[at], 2u) == REDDO2D_NAME_UNKNOWN) &&
                      (found(texts[at], 3u) == REDDO2D_NAME_UNKNOWN),
                  "a layer of objects or of an image, and a layer past the last, has no data of tiles");
    }
}

// gids with no pattern, which no compression makes smaller, in a map of WIDE_SIDE by WIDE_SIDE
static void sizes_checked(void)
{
    static const char *const compressions[4] = {"", "zlib", "gzip", "zstd"};
    static embed_u32 gids[WIDE_PLACES];
    static embed_u32 zeros[WIDE_PLACES];
    static char text[TEXT_BYTES];
    embed_u32 value = 1u;
    for (unsigned int place = 0u; place < WIDE_PLACES; place += 1u)
    {
        value = (value * 1664525u) + 1013904223u;
        gids[place] = value;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "<map width=\"64\" height=\"64\" tilewidth=\"8\" tileheight=\"8\"><layer>"
                             "<data encoding=\"base64\" compression=\"");
        mmgr_line_put(&line, compressions[at]);
        mmgr_line_put(&line, "\">AAAA</data></layer></map>");
        const int begun = (mmgr_line_finish(&line) != 0u) && (found(text, 0u) == REDDO2D_READ);
        const unsigned long long bytes = EMBED_CALL(reddo2d_map_data.bytes, Reddo2dMapDataCfg, .data = &s_data);
        int right = begun && (bytes <= TEXT_BYTES) && (put(text, gids, bytes) == REDDO2D_READ);
        if (right)
        {
            line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
            (void)mmgr_line_put_n(&line, text, s_data.from);
            (void)mmgr_line_put_n(&line, s_out, (embed_word)s_length);
            mmgr_line_put(&line, "</data></layer></map>");
            right = (mmgr_line_finish(&line) != 0u) && holds(s_text, 0u, gids, WIDE_PLACES);
        }
        cli_check(right, "gids with no pattern fit in the bytes that the module counts, in each compression");
    }
    cli_check(changed("<map width=\"64\" height=\"64\" tilewidth=\"8\" tileheight=\"8\"><layer/></map>", 0u, zeros,
                      gids, WIDE_PLACES),
              "a wide layer with no data gets its CSV inside the bytes that the module counts");
    cli_check(changed("<map width=\"64\" height=\"64\" tilewidth=\"8\" tileheight=\"8\"><layer><data/></layer></map>",
                      0u, zeros, gids, WIDE_PLACES),
              "a wide layer of tile elements fits inside the bytes that the module counts");
}

// Whether the layer 0 of `text` finds its data, and its read and its put both answer `refusal`. The put must give no
// byte, and each cell must go back
static int refused(const char *text, unsigned int refusal)
{
    const embed_word in_use = mmgr_owner_in_use(g_view_owner);
    const int right = (found(text, 0u) == REDDO2D_READ) && (read_back(text) == refusal) &&
                      (put(text, s_four, TEXT_BYTES) == refusal) && (s_length == 0ULL);
    return right && (mmgr_owner_in_use(g_view_owner) == in_use);
}

// whether the layer 0 of `text` gives the answer `refusal` for the place of its data, and each cell goes back
static int not_found(const char *text, unsigned int refusal)
{
    const embed_word in_use = mmgr_owner_in_use(g_view_owner);
    const unsigned int answer = found(text, 0u);
    return (answer == refusal) && (mmgr_owner_in_use(g_view_owner) == in_use);
}

static void refusals_checked(void)
{
    cli_check(refused(TMX_LAYER "<data encoding=\"csv\">1,2,3</data>" TMX_END, REDDO2D_RANGE) &&
                  refused(TMX_LAYER "<data encoding=\"csv\">1,2,3,4,5</data>" TMX_END, REDDO2D_RANGE) &&
                  refused(TMJ_LAYER "\"data\": [1, 2, 3]" TMJ_END, REDDO2D_RANGE) &&
                  refused(TMJ_LAYER "\"data\": [1, 2, 3, 4, 5]" TMJ_END, REDDO2D_RANGE) &&
                  refused(TMX_LAYER "<data><tile/><tile/><tile/><tile/><tile/></data>" TMX_END, REDDO2D_RANGE),
              "data of another count of tiles than the map is a refusal of the read and of the put");
    cli_check(refused(TMX_LAYER "<data encoding=\"csv\">1,2,x,4</data>" TMX_END, REDDO2D_NUMBER) &&
                  refused(TMJ_LAYER "\"data\": [1, 2, \"3\", 4]" TMJ_END, REDDO2D_NUMBER),
              "data with no number at a place is a refusal of the read and of the put");
    cli_check(
        not_found(TMX_LAYER "<data encoding=\"base64\" compression=\"lz4\">AAAA</data>" TMX_END, REDDO2D_UNKNOWN) &&
            not_found(TMX_LAYER "<data encoding=\"csv\" compression=\"zlib\">1,2,3,4</data>" TMX_END,
                      REDDO2D_UNKNOWN) &&
            not_found(TMX_LAYER "<data compression=\"zlib\"><tile/></data>" TMX_END, REDDO2D_UNKNOWN) &&
            not_found(TMX_LAYER "<data>1,2,3,4</data>" TMX_END, REDDO2D_UNKNOWN) &&
            not_found(TMJ_LAYER "\"data\": 5" TMJ_END, REDDO2D_UNKNOWN) &&
            not_found(TMJ_LAYER "\"encoding\": \"hex\", \"data\": \"00\"" TMJ_END, REDDO2D_UNKNOWN),
        "data in a form that Tiled does not write has no place");
    cli_check(not_found(TMX_LAYER "<data encoding=\"csv\"/>" TMX_END, REDDO2D_RANGE) &&
                  not_found(TMX_LAYER "<data encoding=\"base64\"> </data>" TMX_END, REDDO2D_RANGE) &&
                  not_found(TMX_MAP "<layer width=\"3\" height=\"2\"><data/></layer></map>", REDDO2D_RANGE),
              "data with an encoding and no text, and a layer of another size than the map, are past the bounds");
    cli_check(not_found("<map width=\"2\" height=\"2\" tilewidth=\"8\" tileheight=\"8\" infinite=\"1\"><layer>"
                        "<data encoding=\"csv\"><chunk x=\"0\" y=\"0\" width=\"2\" height=\"2\">1,2,3,4</chunk></data>"
                        "</layer></map>",
                        REDDO2D_UNKNOWN) &&
                  not_found(TMX_LAYER "<data><chunk x=\"0\" y=\"0\" width=\"2\" height=\"2\"/></data>" TMX_END,
                            REDDO2D_UNKNOWN) &&
                  not_found(TMJ_LAYER "\"chunks\": []" TMJ_END, REDDO2D_UNKNOWN),
              "the chunks of an infinite map have no place yet");
    cli_check(not_found("hello", REDDO2D_MARKUP) && not_found("<svg/>", REDDO2D_MARKUP) &&
                  not_found(TMX_LAYER "<data>", REDDO2D_MARKUP),
              "a text that is no map is a refusal of the parse");
}

// Each cut of a map file must be a refusal of the parse or of the head, with each cell back. The cut of its last line
// end alone reads
static void cuts_checked(void)
{
    static const char *const texts[3] = {TMX_LAYER "<data encoding=\"csv\">1,2,3,4</data>" TMX_END "\n",
                                         TMX_LAYER "<data><tile/></data>" TMX_END "\n",
                                         TMJ_LAYER "\"data\": [1, 2, 3, 4]" TMJ_END "\n"};
    const embed_word in_use = mmgr_owner_in_use(g_view_owner);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const unsigned int length = length_of(texts[at]);
        unsigned int refusals = 0u;
        unsigned int kept = 0u;
        for (unsigned int size = 0u; size < length; size += 1u)
        {
            const unsigned int answer = EMBED_CALL(reddo2d_map_data.found, Reddo2dMapDataCfg, .text = texts[at],
                                                   .length = size, .data_out = &s_data, .owner = g_view_owner);
            refusals += (answer != REDDO2D_READ) ? 1u : 0u;
            kept += (mmgr_owner_in_use(g_view_owner) == in_use) ? 1u : 0u;
        }
        cli_check((refusals == (length - 1u)) && (kept == length),
                  "each cut of a map file is a refusal but that of its last line end, and each cell goes back");
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    encode_checked();
    numbers_checked();
    base64_checked();
    compressions_checked();
    escapes_checked();
    elements_checked();
    empties_checked();
    layers_checked();
    sizes_checked();
    refusals_checked();
    cuts_checked();
    return cli_on_check();
}
