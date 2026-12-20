// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_keys_test.c: the check of the keys of a layer in the text of its file. In TMX and in TMJ, a key that the file
// gives has its value and the bytes of its removal. A key that the file does not give has the place of its write. The
// layers count in the order of the read, through a group, and the call refuses a layer past the last
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/map.h"
#include "../../../ui/cli/cli_check.h"

// the keys, in the order of REDDO2D_MAP_KEYS
#define KEY_OFFSET_X 0u
#define KEY_OFFSET_Y 1u
#define KEY_PARALLAX_X 2u
#define KEY_OPACITY 4u
#define KEY_VISIBLE 5u

static const char s_tmx[] = "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                            "<layer id=\"1\" name=\"back\"/>\n"
                            "<group name=\"g\" offsetx=\"4\">"
                            "<layer name=\"front\" offsetx=\"8\" opacity=\"0.5\"><data/></layer></group>\n"
                            "<objectgroup name=\"o\" visible=\"0\"/>\n"
                            "<imagelayer/>\n"
                            "</map>\n";

static const char s_tmj[] = "{\"layers\": [{\"type\": \"tilelayer\", \"name\": \"back\", \"opacity\": 0.5},\n"
                            " {\"type\": \"group\", \"layers\": [{\"type\": \"objectgroup\", \"offsetx\": 8, \"name\": "
                            "\"o\"}]},\n"
                            " {\"type\": \"imagelayer\", \"visible\": false, \"name\": \"i\", \"parallaxx\": 0.25}]}\n";

static Reddo2dMapKey s_keys[REDDO2D_MAP_KEYS];

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the keys of the layer `layer` of `text` into s_keys: the answer
static unsigned int keys_of(const char *text, unsigned int layer)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_keys, .val = 0, .bytes = sizeof(s_keys));
    return EMBED_CALL(reddo2d_map.keys, Reddo2dMapCfg, .text = text, .length = length_of(text), .layer = layer,
                      .keys_out = s_keys, .owner = g_view_owner);
}

// whether the bytes of `text` from `from` to the byte before `to` are the terminated `expected`
static int span_is(const char *text, unsigned int from, unsigned int to, const char *expected)
{
    const unsigned int length = length_of(expected);
    return ((to - from) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + from, .other = expected, .bytes = length) == 0);
}

// whether `text` gives the key `key` of s_keys, with the value `value` and the removal `removal`
static int given(const char *text, unsigned int key, const char *value, const char *removal)
{
    const Reddo2dMapKey *const found = &s_keys[key];
    return (found->given == 1u) && span_is(text, found->at, found->at + found->length, value) &&
           span_is(text, found->from, found->to, removal);
}

// whether `text` does not give the key `key` of s_keys, and its write goes before the byte `next` of `text`
static int absent(const char *text, unsigned int key, char next)
{
    const Reddo2dMapKey *const found = &s_keys[key];
    return (found->given == 0u) && (found->from == found->to) && (text[found->from] == next);
}

static void tmx_checked(void)
{
    const char *const text = s_tmx;
    cli_check((keys_of(text, 0u) == REDDO2D_READ) && absent(text, KEY_OFFSET_X, '/') &&
                  (text[s_keys[KEY_OFFSET_X].from - 1u] == '"') && (s_keys[KEY_OFFSET_X].json == 0u),
              "a TMX key that the layer does not give goes after its last attribute");
    cli_check((keys_of(text, 1u) == REDDO2D_READ) && given(text, KEY_OFFSET_X, "8", " offsetx=\"8\"") &&
                  given(text, KEY_OPACITY, "0.5", " opacity=\"0.5\"") && absent(text, KEY_OFFSET_Y, '>'),
              "a TMX layer inside a group gives its own keys, and a removal takes the blank before each");
    cli_check((keys_of(text, 2u) == REDDO2D_READ) && given(text, KEY_VISIBLE, "0", " visible=\"0\""),
              "an object layer of TMX counts as a layer");
    cli_check((keys_of(text, 3u) == REDDO2D_READ) && absent(text, KEY_PARALLAX_X, '/') &&
                  (text[s_keys[KEY_PARALLAX_X].from - 1u] == 'r'),
              "a TMX key of an element with no attributes goes after its name");
    cli_check(keys_of(text, 4u) == REDDO2D_RANGE, "a TMX layer past the last is refused");
}

static void tmj_checked(void)
{
    const char *const text = s_tmj;
    cli_check((keys_of(text, 0u) == REDDO2D_READ) && given(text, KEY_OPACITY, "0.5", ", \"opacity\": 0.5") &&
                  absent(text, KEY_OFFSET_X, '"') && (text[s_keys[KEY_OFFSET_X].from - 1u] == '{') &&
                  (s_keys[KEY_OFFSET_X].json == 1u),
              "a TMJ removal of the last member takes the comma before it, and a write goes after the open brace");
    cli_check((keys_of(text, 1u) == REDDO2D_READ) && given(text, KEY_OFFSET_X, "8", "\"offsetx\": 8, "),
              "a TMJ layer inside a group gives its own keys, and a removal takes the comma after a member");
    cli_check((keys_of(text, 2u) == REDDO2D_READ) && given(text, KEY_VISIBLE, "false", "\"visible\": false, ") &&
                  given(text, KEY_PARALLAX_X, "0.25", ", \"parallaxx\": 0.25"),
              "an image layer of TMJ gives its keys");
    cli_check(keys_of(text, 3u) == REDDO2D_RANGE, "a TMJ layer past the last is refused");
    cli_check(keys_of("hello", 0u) == REDDO2D_MARKUP, "a text that is not XML or JSON is refused");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    tmx_checked();
    tmj_checked();
    return cli_on_check();
}
