// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_keys.c: the keys of one statement of a game, as an editor shows them (game.h). The words that a statement holds
// by their place come first, each with its name. The rows of the table of keys of the statement follow in the order
// of the table. Each row has its value where the line gives one.
//
// Each key of a game takes one word as its value, and no key of a game is a list. A blend style holds `mask` with one
// word, and `inverted` as a word alone
#include "game_internal.h"

_Static_assert(REDDO2D_GAME_KEYS >= STATEMENT_KEYS_MOST + 3u, "a statement holds three words by place and a table");

// The names of the words that each statement holds by their place, in the order of the codes of the statements. Then
// the count of those words, and the place of the first word of its keys, 0 for a statement with no keys
typedef struct
{
    const char *names[3];
    unsigned int count;
    unsigned int keys_first;
} GameKeysShape;

static const GameKeysShape s_shapes[GAME_STATEMENTS] = {
    {{"name", EMBED_NULL, EMBED_NULL}, 1u, 0u},  {{"width", "height", EMBED_NULL}, 2u, 0u},
    {{"speed", EMBED_NULL, EMBED_NULL}, 1u, 0u}, {{"name", "path", EMBED_NULL}, 2u, 0u},
    {{"name", "path", EMBED_NULL}, 2u, 0u},      {{"name", EMBED_NULL, EMBED_NULL}, 1u, 2u},
    {{"object", "name", "value"}, 3u, 0u},       {{"object", "x", "y"}, 3u, 4u},
    {{"path", "size", EMBED_NULL}, 2u, 0u},      {{"name", "path", EMBED_NULL}, 2u, 0u},
    {{"name", "kind", EMBED_NULL}, 2u, 3u},      {{"light", "x", "y"}, 3u, 0u},
    {{"index", "mode", EMBED_NULL}, 2u, 3u},     {{"object", "x", "y"}, 3u, 0u},
    {{"scale", EMBED_NULL, EMBED_NULL}, 1u, 0u}, {{"scale", EMBED_NULL, EMBED_NULL}, 1u, 0u},
    {{"map", "layer", EMBED_NULL}, 2u, 3u},      {{"mode", EMBED_NULL, EMBED_NULL}, 1u, 0u},
    {{"mode", EMBED_NULL, EMBED_NULL}, 1u, 0u},  {{"mode", EMBED_NULL, EMBED_NULL}, 1u, 0u}};

// the keys of a blend style after its mode: a mask of one word, and a word alone
static const StatementKey s_style_keys[] = {{"mask", 0u, STATEMENT_WORD, 0u}, {"inverted", 0u, STATEMENT_TRUTH, 0u}};

// the place of the word `word` in the text `text`, which holds it
static unsigned int keys_place(const char *text, StatementWord word)
{
    // the word lies inside the text, which is below REDDO2D_FILE_BYTES
    return (unsigned int)(word.text - text);
}

// the row of the table at `rows` of `count` rows whose word is `word`, REDDO2D_NONE where none
static unsigned int keys_row(const Reddo2dGameKey *rows, unsigned int count, StatementWord word)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (statement_word_is(word, rows[at].key))
        {
            return at;
        }
    }
    return REDDO2D_NONE;
}

// The rows of the `count` keys at `keys` laid at `rows`, each with no value. A row of a key writes its word before
// its value, and `alone` names the type of a word that stands alone
static void keys_laid(Reddo2dGameKey *rows, const StatementKey *keys, unsigned int count, unsigned int alone)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        rows[at] = (Reddo2dGameKey){.key = keys[at].word,
                                    .at = REDDO2D_NONE,
                                    .length = 0u,
                                    .from = REDDO2D_NONE,
                                    .keyed = (keys[at].type != alone) ? 1u : 0u,
                                    .spaced = (keys[at].type == STATEMENT_TEXT) ? 1u : 0u};
    }
}

// The words from `first` of the `count` words at `words` read as the keys of the rows at `rows`. A key takes the next
// word as its value, and a word alone is its own value. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN, REDDO2D_TWICE
// or REDDO2D_WORD_COUNT as the read of the keys gives them
static unsigned int keys_walk(const char *text, const StatementWord *words, unsigned int count, unsigned int first,
                              Reddo2dGameKey *rows, unsigned int rows_count)
{
    unsigned int at = first;
    while (at < count)
    {
        const unsigned int row = keys_row(rows, rows_count, words[at]);
        if (row == REDDO2D_NONE)
        {
            return REDDO2D_UNKNOWN;
        }
        if (rows[row].from != REDDO2D_NONE)
        {
            return REDDO2D_TWICE;
        }
        const unsigned int value = at + rows[row].keyed;
        if (value >= count)
        {
            return REDDO2D_WORD_COUNT;
        }
        rows[row].from = keys_place(text, words[at]);
        rows[row].at = keys_place(text, words[value]);
        rows[row].length = words[value].length;
        at = value + 1u;
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_game_keys(const Reddo2dGameCfg *args)
{
    *args->keys_count_out = 0u;
    const StatementLine line = statement_line(args->text, args->length, args->at);
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const unsigned int split = statement_words_split(line.text, line.length, words, &count);
    if (split != REDDO2D_READ)
    {
        return split;
    }
    unsigned int statement = 0u;
    if ((count == 0u) || (statement_code(words[0], game_statements(), &statement) != REDDO2D_READ))
    {
        return REDDO2D_UNKNOWN;
    }
    const GameKeysShape *const shape = &s_shapes[statement];
    Reddo2dGameKey *const rows = args->keys_out;
    for (unsigned int at = 0u; at < shape->count; at += 1u)
    {
        const unsigned int given = (at + 1u) < count;
        rows[at] = (Reddo2dGameKey){.key = shape->names[at],
                                    .at = given ? keys_place(args->text, words[at + 1u]) : REDDO2D_NONE,
                                    .length = given ? words[at + 1u].length : 0u,
                                    .from = REDDO2D_NONE,
                                    .keyed = 0u};
    }
    const StatementKey *keys = EMBED_NULL;
    unsigned int keys_count = 0u;
    unsigned int alone = STATEMENT_KEYS_MOST;
    if (statement == GAME_STATEMENT_OBJECT)
    {
        keys = game_object_keys(&keys_count);
    }
    if (statement == GAME_STATEMENT_INSTANCE)
    {
        keys = game_instance_keys(&keys_count);
    }
    if (statement == GAME_STATEMENT_LIGHT)
    {
        keys = game_light_keys(&keys_count);
    }
    if (statement == GAME_STATEMENT_TILEMAP)
    {
        keys = game_tilemap_keys(&keys_count);
    }
    if (statement == GAME_STATEMENT_BLEND_STYLE)
    {
        keys = s_style_keys;
        keys_count = (unsigned int)(EMBED_SIZEOF(s_style_keys) / EMBED_SIZEOF(s_style_keys[0]));
        alone = STATEMENT_TRUTH;
    }
    keys_laid(rows + shape->count, keys, keys_count, alone);
    *args->keys_count_out = shape->count + keys_count;
    if ((keys_count == 0u) || (count <= shape->keys_first))
    {
        return ((keys_count == 0u) && (count > (shape->count + 1u))) ? REDDO2D_WORD_COUNT : REDDO2D_READ;
    }
    return keys_walk(args->text, words, count, shape->keys_first, rows + shape->count, keys_count);
}
