// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_keys_test.c: the check of the keys of one statement of a game. An instance gives its object, x and y by their
// place. An object gives its name, then each row of the table of keys of an object, with a value where the line gives
// one. A key takes the next word as its value.
//
// A blend style gives its mask and the word `inverted` alone. A `tilemap` gives its map and its layer by their place,
// then its keys. A statement of the camera gives its mode by its place. A line that is not a statement, or a key that
// the table does not hold, is a refusal
#include "../../../../../../includes/reddo/reddo2d/game.h"
#include "../../../ui/cli/cli_check.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static const char s_text[] = "game keys\n"
                             "instance hero 16 12 image_angle 45\n"
                             "object hero sprite_index dot.move light torch light_x -4 caster_layers far depth 2\n"
                             "blend_style 1 additive mask r inverted\n"
                             "light torch spot color ff8000 intensity 2\n"
                             "; a comment\n"
                             "object hero wobble 3\n"
                             "tilemap one \"back wall\" tile_anchor_x 0 rendering_layers 2\n"
                             "crop_frame letterbox\n"
                             "grid_snapping pixel_snapping\n"
                             "filter_mode point\n";

static Reddo2dGameKey s_keys[REDDO2D_GAME_KEYS];
static unsigned int s_count;

// the place in the text of the line whose number is `line`, the first line 1
static unsigned int line_at(unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int seen = 1u; seen < line; seen += 1u)
    {
        const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_text + at,
                                           .cap = EMBED_SIZEOF(s_text) - 1u - at, .byte = '\n');
        // the line end lies inside the text
        at = (unsigned int)(end - s_text) + 1u;
    }
    return at;
}

// the keys of the line `line` read into the table of the check, and the answer of the read
static unsigned int keys_read(unsigned int line)
{
    return EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = s_text,
                      .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .at = line_at(line), .keys_out = s_keys,
                      .keys_count_out = &s_count);
}

// the row of the key `key`, EMBED_NULL where none
static const Reddo2dGameKey *row_of(const char *key)
{
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_keys[at].key, .other = key, .cap = 64u))
        {
            return &s_keys[at];
        }
    }
    return EMBED_NULL;
}

// whether the row of `key` holds the value `value`, keyed as `keyed`
static int row_holds(const char *key, const char *value, unsigned int keyed)
{
    const Reddo2dGameKey *const row = row_of(key);
    // a value of the check is below 64 bytes
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 64u);
    return (row != EMBED_NULL) && (row->at != REDDO2D_NONE) && (row->length == length) && (row->keyed == keyed) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_text + row->at, .other = value, .bytes = (embed_word)length) ==
            0);
}

// whether the row of `key` is there and holds no value
static int row_empty(const char *key)
{
    const Reddo2dGameKey *const row = row_of(key);
    return (row != EMBED_NULL) && (row->at == REDDO2D_NONE) && (row->from == REDDO2D_NONE);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check((keys_read(2u) == REDDO2D_READ) && (s_count == (3u + REDDO2D_PLACEMENT_KEYS)) &&
                  row_holds("object", "hero", 0u) && row_holds("x", "16", 0u) && row_holds("y", "12", 0u) &&
                  row_holds("image_angle", "45", 1u) && row_empty("active_self") && row_empty("image_xscale") &&
                  row_empty("name") && row_empty("parent"),
              "an instance gives its object, x and y by their place, then each key of its table");
    cli_check((keys_read(3u) == REDDO2D_READ) && row_holds("name", "hero", 0u) &&
                  row_holds("sprite_index", "dot.move", 1u) && row_holds("light_x", "-4", 1u) &&
                  row_holds("depth", "2", 1u) && row_empty("light_y") && row_empty("solid"),
              "an object gives its name, then each key of its table, with a value where the line gives one");
    cli_check(row_empty("image_alpha") && row_empty("image_blend") && row_empty("visible"),
              "an object gives a row for its alpha, its tint and its visibility where the line gives none");
    const Reddo2dGameKey *const layers = row_of("caster_layers");
    cli_check(row_holds("caster_layers", "far", 1u) && (layers->from + 14u == layers->at),
              "a key takes the next word as its value, and its row names the place of the key");
    cli_check((keys_read(4u) == REDDO2D_READ) && row_holds("index", "1", 0u) && row_holds("mode", "additive", 0u) &&
                  row_holds("mask", "r", 1u) && row_holds("inverted", "inverted", 0u),
              "a blend style gives its mask, and the word inverted alone as its own value");
    cli_check((keys_read(5u) == REDDO2D_READ) && row_holds("name", "torch", 0u) && row_holds("kind", "spot", 0u) &&
                  row_holds("color", "ff8000", 1u) && row_holds("intensity", "2", 1u) && row_empty("alpha"),
              "a light gives its name and its kind, then each key of the table of a light");
    cli_check((keys_read(6u) == REDDO2D_UNKNOWN) && (s_count == 0u), "a comment is not a statement, and has no keys");
    cli_check(keys_read(7u) == REDDO2D_UNKNOWN, "a key that the table of an object does not hold is a refusal");
    cli_check((keys_read(8u) == REDDO2D_READ) && (s_count == 11u) && row_holds("map", "one", 0u) &&
                  row_holds("layer", "back wall", 0u) && row_holds("tile_anchor_x", "0", 1u) &&
                  row_holds("rendering_layers", "2", 1u) && row_empty("sort_order") && row_empty("material"),
              "a tilemap gives its map and its layer by their place, then the nine keys of its table");
    static const char *const s_modes[3] = {"letterbox", "pixel_snapping", "point"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        cli_check((keys_read(9u + at) == REDDO2D_READ) && (s_count == 1u) && row_holds("mode", s_modes[at], 0u),
                  "a statement of the camera gives its mode by its place");
    }
    return cli_on_check();
}
