// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_instance.c: the instances at the start of a game (game_format.md). The walk reads the place, the values and the
// name of each instance. The instance keeps the place of its line and of the word of its parent. After the sort of the
// names, the line reads again for its object. Then the names of the instances sort once, and each parent is a binary
// search.
//
// Last, each instance takes from its object each value that its line does not give
#include "../../platform/platform_pool.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// The keys of an instance, each a value of REDDO2D_PLACEMENT_*, then its name and its parent. Then the value of the
// object that each of the values takes the place of
#define INSTANCE_TEXT_NAME 0u
#define INSTANCE_TEXT_PARENT 1u
static const StatementKey s_instance_keys[] = {
    {"depth", REDDO2D_PLACEMENT_DEPTH, STATEMENT_NUMBER, 0u},
    {"visible", REDDO2D_PLACEMENT_VISIBLE, STATEMENT_TRUTH, 0u},
    {"image_speed", REDDO2D_PLACEMENT_IMAGE_SPEED, STATEMENT_NUMBER, 0u},
    {"image_xscale", REDDO2D_PLACEMENT_IMAGE_XSCALE, STATEMENT_NUMBER, 0u},
    {"image_yscale", REDDO2D_PLACEMENT_IMAGE_YSCALE, STATEMENT_NUMBER, 0u},
    {"image_angle", REDDO2D_PLACEMENT_IMAGE_ANGLE, STATEMENT_NUMBER, 0u},
    {"image_alpha", REDDO2D_PLACEMENT_IMAGE_ALPHA, STATEMENT_NUMBER, 0u},
    {"active_self", REDDO2D_PLACEMENT_ACTIVE, STATEMENT_TRUTH, 0u},
    {"name", INSTANCE_TEXT_NAME, STATEMENT_TEXT, 0u},
    {"parent", INSTANCE_TEXT_PARENT, STATEMENT_TEXT, 0u},
};

const StatementKey *game_instance_keys(unsigned int *count)
{
    *count = (unsigned int)(EMBED_SIZEOF(s_instance_keys) / EMBED_SIZEOF(s_instance_keys[0]));
    return s_instance_keys;
}
_Static_assert((EMBED_SIZEOF(s_instance_keys) / EMBED_SIZEOF(s_instance_keys[0])) == REDDO2D_PLACEMENT_KEYS,
               "an instance has a row for each of its keys");
static const unsigned int s_placement_objects[REDDO2D_PLACEMENT_VALUES] = {
    REDDO2D_OBJECT_DEPTH,        REDDO2D_OBJECT_VISIBLE,     REDDO2D_OBJECT_IMAGE_SPEED, REDDO2D_OBJECT_IMAGE_XSCALE,
    REDDO2D_OBJECT_IMAGE_YSCALE, REDDO2D_OBJECT_IMAGE_ANGLE, REDDO2D_OBJECT_IMAGE_ALPHA, REDDO2D_OBJECT_ACTIVE};

unsigned int game_instance_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count < 4u)
    {
        return REDDO2D_WORD_COUNT;
    }
    double place[2] = {0.0, 0.0};
    unsigned int answer = statement_number(words[2], &place[0]);
    answer = (answer == REDDO2D_READ) ? statement_number(words[3], &place[1]) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (game->count.placements == game->room.placements)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dPlacement *const placement = &game->placements[game->count.placements];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = placement, .val = 0, .bytes = EMBED_SIZEOF(*placement));
    placement->object = REDDO2D_NONE;
    placement->line = read->line;
    placement->at = at;
    double number[REDDO2D_PLACEMENT_VALUES] = {0.0};
    unsigned int text[4] = {0u, 0u, 0u, 0u};
    StatementRecord record = statement_record(STATEMENT_KEYS(s_instance_keys), number, &placement->given);
    record.text = text;
    answer = statement_fixed(place[0], &placement->x);
    answer = (answer == REDDO2D_READ) ? statement_fixed(place[1], &placement->y) : answer;
    // no key of an instance takes a word of a table
    answer = (answer == REDDO2D_READ) ? statement_keys_read(read->text, EMBED_NULL, words + 4u, count - 4u, &record)
                                      : answer;
    for (unsigned int value = 0u; (answer == REDDO2D_READ) && (value < REDDO2D_PLACEMENT_VALUES); value += 1u)
    {
        answer = statement_fixed(number[value], &placement->value[value]);
    }
    const unsigned int *const name = &text[2u * INSTANCE_TEXT_NAME];
    answer = (answer == REDDO2D_READ)
                 ? statement_name_set(placement->name, (StatementWord){read->text + name[0], name[1]})
                 : answer;
    // A word of the text has a place past 0, as the word of the statement comes first. The word of the parent stays as
    // its place in the text, until each instance has its name
    const unsigned int parent = text[2u * INSTANCE_TEXT_PARENT];
    placement->given |= (name[0] != 0u) ? (1u << REDDO2D_PLACEMENT_NAME) : 0u;
    placement->given |= (parent != 0u) ? (1u << REDDO2D_PLACEMENT_PARENT) : 0u;
    placement->parent = (parent != 0u) ? parent : REDDO2D_NONE;
    const double alpha = number[REDDO2D_PLACEMENT_IMAGE_ALPHA];
    answer = ((answer == REDDO2D_READ) && ((alpha < 0.0) || (alpha > 1.0))) ? REDDO2D_RANGE : answer;
    game->count.placements += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// the order of two names of instances by their bytes
static int instance_name_order(const void *left, const void *right)
{
    // a compare gives its sign alone, which an int holds
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const Reddo2dNameKey *)left)->name,
                           .other = ((const Reddo2dNameKey *)right)->name, .bytes = REDDO2D_CHAIN_BYTES);
}

// The parent of the instance `at`, whose word begins at its `parent` in the text, among the `count` sorted names at
// `names`. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or REDDO2D_NAME_UNKNOWN for a name of no instance before it
static unsigned int instance_parented(Reddo2dGame *game, const char *text, unsigned int length, unsigned int at,
                                      const Reddo2dNameKey *names, unsigned int count)
{
    Reddo2dPlacement *const placement = &game->placements[at];
    const unsigned int word_at = placement->parent;
    // a word in quotes has its quote before it, and the split needs both quotes
    const int quoted = text[word_at - 1u] == '"';
    const StatementLine line = statement_line(text, length, quoted ? (word_at - 1u) : word_at);
    StatementWord words[REDDO2D_WORDS];
    unsigned int words_count = 0u;
    char name[REDDO2D_CHAIN_BYTES];
    placement->parent = REDDO2D_NONE;
    // the walk split the line whole, and thus the rest of the line splits too
    (void)statement_words_split(line.text, line.length, words, &words_count);
    if ((words_count == 0u) || (statement_name_set(name, words[0]) != REDDO2D_READ))
    {
        return REDDO2D_TEXT_LONG;
    }
    const unsigned int place =
        EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = names, .names_count = count, .name = name);
    if ((place == REDDO2D_NONE) || (place >= at))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    placement->parent = place;
    return REDDO2D_READ;
}

// The later line of the two instances that share the name before `twice` in the sorted names
static unsigned int instance_twice_line(const Reddo2dGame *game, const Reddo2dNameKey *names, unsigned int twice)
{
    const unsigned int one = game->placements[names[twice - 1u].place].line;
    const unsigned int other = game->placements[names[twice].place].line;
    return (one > other) ? one : other;
}

// Each parent of the instances found by the name that its line gives. The names take a cell from `owner` at their
// count, which goes back before the answer. The answer is REDDO2D_READ, or a refusal at the line in `line_out`
static unsigned int instances_parented(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                       unsigned int *line_out)
{
    unsigned int count = 0u;
    unsigned int parents = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        count += (game->placements[at].name[0] != '\0') ? 1u : 0u;
        parents += (game->placements[at].parent != REDDO2D_NONE) ? 1u : 0u;
    }
    if ((count == 0u) && (parents == 0u))
    {
        return REDDO2D_READ;
    }
    // a game whose lines name a parent and no instance still takes one record, as a cell of no byte is no cell
    Reddo2dNameKey *const names = (Reddo2dNameKey *)g_platform_guard->temporary_buf_alloc(
        ((embed_word)count + 1u) * EMBED_SIZEOF(Reddo2dNameKey), owner);
    if (names == EMBED_NULL)
    {
        *line_out = 0u;
        return REDDO2D_NO_CELL;
    }
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->placements[at].name;
        if (name[0] != '\0')
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names[named].name, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
            names[named].place = at;
            names[named].scope = 0u;
            named += 1u;
        }
    }
    const unsigned int twice = statement_sorted(names, count, EMBED_SIZEOF(Reddo2dNameKey), instance_name_order, owner);
    unsigned int answer = (twice == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((twice != 0u) ? REDDO2D_TWICE : REDDO2D_READ);
    *line_out = (answer == REDDO2D_TWICE) ? instance_twice_line(game, names, twice) : 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        *line_out = game->placements[at].line;
        answer = (game->placements[at].parent != REDDO2D_NONE) ? instance_parented(game, text, length, at, names, count)
                                                               : REDDO2D_READ;
    }
    g_platform_guard->buf_release(names, owner);
    return answer;
}

unsigned int game_instances_found(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                  unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        answer = game_line_named(game, text, length, game->placements[at].at, REDDO2D_GAME_OBJECT,
                                 &game->placements[at].object);
        *line_out = game->placements[at].line;
    }
    return (answer == REDDO2D_READ) ? instances_parented(game, text, length, owner, line_out) : answer;
}

void game_instances_filled(Reddo2dGame *game)
{
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        Reddo2dPlacement *const placement = &game->placements[at];
        const embed_i32 *const from = game->objects[placement->object].value;
        for (unsigned int value = 0u; value < REDDO2D_PLACEMENT_VALUES; value += 1u)
        {
            const int given = ((placement->given >> value) & 1u) != 0u;
            placement->value[value] = given ? placement->value[value] : from[s_placement_objects[value]];
        }
    }
}
