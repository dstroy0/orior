// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_keys_test.c: the check of the keys of each layer in the text of its file. In TMX and in TMJ, a key that the file
// gives has its value and the bytes of its removal. A key that the file does not give has the place of its write. The
// layers count in the order of the read, through a group. Each layer has its bytes, and its place among the layers
// with the same parent. The places count from the first byte of the file, a byte order mark too
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/map.h"
#include "../../../ui/cli/cli_check.h"

// the keys, in the order of REDDO2D_MAP_KEYS
#define KEY_OFFSET_X 0u
#define KEY_OFFSET_Y 1u
#define KEY_PARALLAX_X 2u
#define KEY_OPACITY 4u
#define KEY_VISIBLE 5u
#define KEY_TINT 6u

static const char s_tmx[] = "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                            "<layer id=\"1\" name=\"back\"/>\n"
                            "<group name=\"g\" offsetx=\"4\">"
                            "<layer name=\"front\" offsetx=\"8\" opacity=\"0.5\"><data/></layer></group>\n"
                            "<objectgroup name=\"o\" visible=\"0\" tintcolor=\"#ff8040\"/>\n"
                            "<imagelayer/>\n"
                            "</map>\n";

static const char s_tmj[] = "{\"layers\": [{\"type\": \"tilelayer\", \"name\": \"back\", \"opacity\": 0.5},\n"
                            " {\"type\": \"group\", \"layers\": [{\"type\": \"objectgroup\", \"offsetx\": 8, "
                            "\"tintcolor\": \"#ff8040\", \"name\": \"o\"}]},\n"
                            " {\"type\": \"imagelayer\", \"visible\": false, \"name\": \"i\", \"parallaxx\": 0.25}]}\n";

static Reddo2dMapKey s_keys[REDDO2D_MAP_LAYERS * REDDO2D_MAP_KEYS];
static Reddo2dMapLayerPlace s_places[REDDO2D_MAP_LAYERS];
static unsigned int s_layers;

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 8192u);
}

// the keys of each layer of `text` into s_keys, and their count into s_layers: the answer
static unsigned int keys_of(const char *text)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_keys, .val = 0, .bytes = EMBED_SIZEOF(s_keys));
    return EMBED_CALL(reddo2d_map.keys, Reddo2dMapCfg, .text = text, .length = length_of(text), .keys_out = s_keys,
                      .places_out = s_places, .layers_out = &s_layers, .owner = g_view_owner);
}

// the key `key` of the layer `layer` in s_keys
static const Reddo2dMapKey *key_of(unsigned int layer, unsigned int key)
{
    return &s_keys[(layer * REDDO2D_MAP_KEYS) + key];
}

// whether the bytes of `text` from `from` to the byte before `to` are the terminated `expected`
static int span_is(const char *text, unsigned int from, unsigned int to, const char *expected)
{
    const unsigned int length = length_of(expected);
    return ((to - from) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + from, .other = expected, .bytes = length) == 0);
}

// whether `text` gives the key `key` of the layer `layer`, with the value `value` and the removal `removal`
static int given(const char *text, unsigned int layer, unsigned int key, const char *value, const char *removal)
{
    const Reddo2dMapKey *const found = key_of(layer, key);
    return (found->given == 1u) && span_is(text, found->at, found->at + found->length, value) &&
           span_is(text, found->from, found->to, removal);
}

// whether `text` does not give the key `key` of the layer `layer`, and its write goes between the bytes `before` and
// `next` of `text`
static int absent(const char *text, unsigned int layer, unsigned int key, char before, char next)
{
    const Reddo2dMapKey *const found = key_of(layer, key);
    return (found->given == 0u) && (found->from == found->to) && (text[found->from - 1u] == before) &&
           (text[found->from] == next);
}

// whether the layer `layer` of `text` has the bytes `bytes` and the place `place` among its siblings
static int placed(const char *text, unsigned int layer, const char *bytes, unsigned int place)
{
    const Reddo2dMapLayerPlace *const found = &s_places[layer];
    return span_is(text, found->from, found->to, bytes) && (found->place == place);
}

static void tmx_checked(void)
{
    const char *const text = s_tmx;
    cli_check((keys_of(text) == REDDO2D_READ) && (s_layers == 4u),
              "each layer of TMX counts, through a group, and an object layer counts as a layer");
    cli_check(absent(text, 0u, KEY_OFFSET_X, '"', '/') && (key_of(0u, KEY_OFFSET_X)->json == 0u),
              "a TMX key that the layer does not give goes after its last attribute");
    cli_check(given(text, 1u, KEY_OFFSET_X, "8", " offsetx=\"8\"") &&
                  given(text, 1u, KEY_OPACITY, "0.5", " opacity=\"0.5\"") && absent(text, 1u, KEY_OFFSET_Y, '"', '>'),
              "a TMX layer inside a group gives its own keys, and a removal takes the blank before each");
    cli_check(given(text, 2u, KEY_VISIBLE, "0", " visible=\"0\""), "an object layer of TMX gives its keys");
    cli_check(given(text, 2u, KEY_TINT, "#ff8040", " tintcolor=\"#ff8040\"") && (key_of(2u, KEY_TINT)->quoted == 0u) &&
                  (key_of(0u, KEY_TINT)->quoted == 0u),
              "a tint of TMX has its color with no quotes, and its write takes none");
    cli_check(absent(text, 3u, KEY_PARALLAX_X, 'r', '/'),
              "a TMX key of an element with no attributes goes after its name");
    cli_check(placed(text, 0u, "<layer id=\"1\" name=\"back\"/>", 0u) &&
                  placed(text, 2u, "<objectgroup name=\"o\" visible=\"0\" tintcolor=\"#ff8040\"/>", 1u) &&
                  placed(text, 3u, "<imagelayer/>", 2u) && (s_places[0].parent == s_places[3].parent) &&
                  (s_places[0].before == REDDO2D_NONE) && (s_places[2].before == 0u) && (s_places[3].before == 2u),
              "a TMX layer has the bytes of its element and its place among the layers of its parent");
    cli_check(placed(text, 1u, "<layer name=\"front\" offsetx=\"8\" opacity=\"0.5\"><data/></layer>", 0u) &&
                  (s_places[1].parent != s_places[0].parent) && (s_places[1].before == REDDO2D_NONE),
              "a TMX layer inside a group counts its place in the group, and its bytes end at its end tag");
}

static void tmj_checked(void)
{
    const char *const text = s_tmj;
    cli_check((keys_of(text) == REDDO2D_READ) && (s_layers == 3u), "each layer of TMJ counts, through a group");
    cli_check(given(text, 0u, KEY_OPACITY, "0.5", ", \"opacity\": 0.5") && absent(text, 0u, KEY_OFFSET_X, '{', '"') &&
                  (key_of(0u, KEY_OFFSET_X)->json == 1u),
              "a TMJ removal of the last member takes the comma before it, and a write goes after the open brace");
    cli_check(given(text, 1u, KEY_OFFSET_X, "8", "\"offsetx\": 8, "),
              "a TMJ layer inside a group gives its own keys, and a removal takes the comma after a member");
    cli_check(given(text, 1u, KEY_TINT, "#ff8040", "\"tintcolor\": \"#ff8040\", ") &&
                  (key_of(1u, KEY_TINT)->quoted == 0u),
              "a tint of TMJ has its color with no quotes, and a write of the color keeps those of the file");
    cli_check((key_of(0u, KEY_TINT)->given == 0u) && (key_of(0u, KEY_TINT)->quoted == 1u) &&
                  (key_of(0u, KEY_OFFSET_X)->quoted == 0u),
              "a write of a tint that a layer of TMJ does not give puts it in quotes, and a number takes none");
    cli_check(given(text, 2u, KEY_VISIBLE, "false", "\"visible\": false, ") &&
                  given(text, 2u, KEY_PARALLAX_X, "0.25", ", \"parallaxx\": 0.25"),
              "an image layer of TMJ gives its keys");
    cli_check(placed(text, 0u, "{\"type\": \"tilelayer\", \"name\": \"back\", \"opacity\": 0.5}", 0u) &&
                  placed(text, 2u,
                         "{\"type\": \"imagelayer\", \"visible\": false, \"name\": \"i\", \"parallaxx\": 0.25}", 1u) &&
                  (s_places[0].parent == s_places[2].parent) && (s_places[2].before == 0u),
              "a TMJ layer has the bytes of its object and its place among the layers of its array");
    cli_check(placed(text, 1u,
                     "{\"type\": \"objectgroup\", \"offsetx\": 8, \"tintcolor\": \"#ff8040\", \"name\": \"o\"}", 0u) &&
                  (s_places[1].parent != s_places[0].parent),
              "a TMJ layer inside a group counts its place in the array of the group");
    cli_check((keys_of("hello") == REDDO2D_MARKUP) && (s_layers == 0u),
              "a text that is not XML or JSON is refused with no layers");
}

// The two files after the three bytes of a byte order mark. Each place of a key and of a layer is 3 more
static void marks_checked(void)
{
    static const char *const texts[2] = {s_tmx, s_tmj};
    static Reddo2dMapKey keys[EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0])];
    static Reddo2dMapLayerPlace places[REDDO2D_MAP_LAYERS];
    static char text[1024];
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "\xef\xbb\xbf");
        mmgr_line_put(&line, texts[at]);
        int moved = (mmgr_line_finish(&line) != 0u) && (keys_of(texts[at]) == REDDO2D_READ);
        const unsigned int layers = s_layers;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys, .src = s_keys, .bytes = EMBED_SIZEOF(keys));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = places, .src = s_places, .bytes = EMBED_SIZEOF(places));
        moved = moved && (keys_of(text) == REDDO2D_READ) && (s_layers == layers) && (layers != 0u);
        for (unsigned int key = 0u; moved && (key < (layers * REDDO2D_MAP_KEYS)); key += 1u)
        {
            const unsigned int value = (keys[key].given == 1u) ? 3u : 0u;
            moved = (s_keys[key].given == keys[key].given) && (s_keys[key].at == (keys[key].at + value)) &&
                    (s_keys[key].length == keys[key].length) && (s_keys[key].from == (keys[key].from + 3u)) &&
                    (s_keys[key].to == (keys[key].to + 3u));
        }
        for (unsigned int layer = 0u; moved && (layer < layers); layer += 1u)
        {
            moved = (s_places[layer].from == (places[layer].from + 3u)) &&
                    (s_places[layer].to == (places[layer].to + 3u)) && (s_places[layer].place == places[layer].place) &&
                    (s_places[layer].before == places[layer].before);
        }
        cli_check(moved, "each key and each layer after a byte order mark has its place in the bytes of the file");
    }
}

// Groups of TMJ one in the other, each with a layer after its group. The layers count in the order of the read, the
// deepest one first, and each has the place 0 or 1 in its array
static void groups_checked(void)
{
    static char text[8192];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "{\"layers\": [");
    for (unsigned int group = 0u; group < 50u; group += 1u)
    {
        mmgr_line_put(&line, "{\"type\": \"group\", \"layers\": [");
    }
    for (unsigned int group = 0u; group < 50u; group += 1u)
    {
        mmgr_line_put(&line, "{\"type\": \"imagelayer\", \"offsetx\": 5}], \"name\": \"g\"}, ");
    }
    mmgr_line_put(&line, "{\"type\": \"objectgroup\", \"offsetx\": 7}]}");
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    cli_check((mmgr_line_finish(&line) != 0u) && (keys_of(text) == REDDO2D_READ) && (s_layers == 51u) &&
                  given(text, 0u, KEY_OFFSET_X, "5", ", \"offsetx\": 5") &&
                  given(text, 49u, KEY_OFFSET_X, "5", ", \"offsetx\": 5") &&
                  given(text, 50u, KEY_OFFSET_X, "7", ", \"offsetx\": 7") &&
                  (s_places[0].parent > s_places[1].parent) && (s_places[49].parent > s_places[50].parent),
              "each layer of 50 groups of TMJ, one in the other, gives its keys");
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of the walk of the groups goes back");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    tmx_checked();
    tmj_checked();
    marks_checked();
    groups_checked();
    return cli_on_check();
}
