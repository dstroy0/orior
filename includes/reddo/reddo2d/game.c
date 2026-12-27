// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game.c: the count, the lay and the read of a game, and its find. The count and the walk jump from one line end to
// the next, as the walk of a skeleton does (skeleton.c). The walk gives the statements of the top to
// game_statement.c, and keeps the place of each other line as a rule. Then the read sorts the names once, and
// game_statement.c finds what the objects, the variables and the instances name.
//
// Last, game_rule.c reads each rule against the sorted names, and the read sorts the rules once by their event. Each
// find is a binary search (chain.c)
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// the names of the targets, which the table of names holds beside the objects, the atlases, the maps, the sounds and
// the lights
static const char *const s_targets[2] = {"self", "other"};

// The blend styles of a game whose lines give none, those of a new 2D renderer of Unity. They are multiply, additive,
// and each of the two with the red mask
static const Reddo2dStyle s_styles[REDDO2D_STYLES] = {
    {REDDO2D_FIXED(1), 0, REDDO2D_CHANNEL_NONE, 0u},
    {0, REDDO2D_FIXED(1), REDDO2D_CHANNEL_NONE, 0u},
    {REDDO2D_FIXED(1), 0, REDDO2D_CHANNEL_RED, 0u},
    {0, REDDO2D_FIXED(1), REDDO2D_CHANNEL_RED, 0u},
};

// the room of a table at its count, at most its bound
static unsigned int game_room(unsigned int count, unsigned int bound)
{
    return (count < bound) ? count : bound;
}

unsigned int reddo2d_game_counted(const Reddo2dGameCfg *args)
{
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = args->length) != args->length)
    {
        return REDDO2D_NOT_TEXT;
    }
    unsigned int counts[GAME_STATEMENTS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts, .val = 0, .bytes = EMBED_SIZEOF(counts));
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        unsigned int code = GAME_STATEMENTS;
        // a line past its bound or its words gives no count, and the read refuses it
        if ((line.length != 0u) && (line.length < REDDO2D_STATEMENT) &&
            (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count != 0u) &&
            (words[0].text[0] != ';'))
        {
            code = (statement_code(words[0], game_statements(), &code) == REDDO2D_READ) ? code : GAME_STATEMENTS;
            counts[code] += 1u;
        }
        at = line.next;
    }
    Reddo2dGameCounts room;
    room.objects = game_room(counts[GAME_STATEMENT_OBJECT], REDDO2D_OBJECTS);
    room.variables = game_room(counts[GAME_STATEMENT_VARIABLE], REDDO2D_OBJECTS * REDDO2D_VARIABLES);
    room.placements = game_room(counts[GAME_STATEMENT_INSTANCE], REDDO2D_INSTANCES);
    room.atlases = game_room(counts[GAME_STATEMENT_ATLAS], REDDO2D_MAPS);
    room.maps = game_room(counts[GAME_STATEMENT_MAP], REDDO2D_MAPS);
    room.sounds = game_room(counts[GAME_STATEMENT_SOUND], REDDO2D_SOUNDS);
    room.rules = game_room(counts[GAME_STATEMENTS], REDDO2D_EVENTS);
    room.lights = game_room(counts[GAME_STATEMENT_LIGHT], REDDO2D_LIGHTS);
    // each light may take the four points of the square of Unity, after the points of the lines
    room.light_points = counts[GAME_STATEMENT_LIGHT_POINT] + (room.lights * REDDO2D_LIGHT_SQUARE);
    room.caster_points = counts[GAME_STATEMENT_CASTER_POINT];
    room.tilemaps = counts[GAME_STATEMENT_TILEMAP];
    room.names = room.objects + room.atlases + room.maps + room.sounds + room.lights + 2u;
    *args->counts_out = room;
    return REDDO2D_READ;
}

// the bytes of `count` records of `size` bytes, up to the alignment of a double
static unsigned long long game_table_bytes(unsigned int count, unsigned long long size)
{
    return (((unsigned long long)count * size) + 7ULL) & ~7ULL;
}

// the bytes of each table of `counts`, in the order that the lay gives them their places
#define GAME_TABLES 12u
static void game_tables_measured(const Reddo2dGameCounts *counts, unsigned long long *bytes)
{
    bytes[11] = game_table_bytes(counts->tilemaps, EMBED_SIZEOF(Reddo2dTilemap));
    bytes[10] = game_table_bytes(counts->caster_points, EMBED_SIZEOF(Reddo2dCasterPoint));
    bytes[8] = game_table_bytes(counts->lights, EMBED_SIZEOF(Reddo2dLight));
    bytes[9] = game_table_bytes(counts->light_points, EMBED_SIZEOF(Reddo2dLightPoint));
    bytes[0] = game_table_bytes(counts->objects, EMBED_SIZEOF(Reddo2dObject));
    bytes[1] = game_table_bytes(counts->variables, EMBED_SIZEOF(Reddo2dVariable));
    bytes[2] = game_table_bytes(counts->placements, EMBED_SIZEOF(Reddo2dPlacement));
    bytes[3] = game_table_bytes(counts->atlases, EMBED_SIZEOF(Reddo2dGameFile));
    bytes[4] = game_table_bytes(counts->maps, EMBED_SIZEOF(Reddo2dGameFile));
    bytes[5] = game_table_bytes(counts->rules, EMBED_SIZEOF(Reddo2dRule));
    bytes[6] = game_table_bytes(counts->names, EMBED_SIZEOF(Reddo2dNameKey));
    bytes[7] = game_table_bytes(counts->sounds, EMBED_SIZEOF(Reddo2dGameFile));
}

unsigned long long reddo2d_game_bytes(const Reddo2dGameCfg *args)
{
    unsigned long long bytes[GAME_TABLES];
    game_tables_measured(args->counts, bytes);
    unsigned long long whole = 0ULL;
    for (unsigned int at = 0u; at < GAME_TABLES; at += 1u)
    {
        whole += bytes[at];
    }
    return whole;
}

void reddo2d_game_laid(const Reddo2dGameCfg *args)
{
    Reddo2dGame *const game = args->game;
    unsigned long long bytes[GAME_TABLES];
    game_tables_measured(args->counts, bytes);
    unsigned char *place = (unsigned char *)args->cell;
    void *tables[GAME_TABLES];
    for (unsigned int at = 0u; at < GAME_TABLES; at += 1u)
    {
        tables[at] = place;
        place += bytes[at];
    }
    game->objects = (Reddo2dObject *)tables[0];
    game->variables = (Reddo2dVariable *)tables[1];
    game->placements = (Reddo2dPlacement *)tables[2];
    game->atlases = (Reddo2dGameFile *)tables[3];
    game->maps = (Reddo2dGameFile *)tables[4];
    game->rules = (Reddo2dRule *)tables[5];
    game->names = (Reddo2dNameKey *)tables[6];
    game->sounds = (Reddo2dGameFile *)tables[7];
    game->lights = (Reddo2dLight *)tables[8];
    game->light_points = (Reddo2dLightPoint *)tables[9];
    game->caster_points = (Reddo2dCasterPoint *)tables[10];
    game->tilemaps = (Reddo2dTilemap *)tables[11];
    game->room = *args->counts;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &game->count, .val = 0, .bytes = EMBED_SIZEOF(game->count));
}

// The place of the line of the rule that the walk keeps, at `at` and the line `line`. The answer is REDDO2D_READ,
// REDDO2D_NO_HEAD before the head, or REDDO2D_TABLE_FULL
static unsigned int game_rule_kept(GameRead *read, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (!read->headed)
    {
        return REDDO2D_NO_HEAD;
    }
    if (game->count.rules == game->room.rules)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dRule *const rule = &game->rules[game->count.rules];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rule, .val = 0, .bytes = EMBED_SIZEOF(*rule));
    rule->at = at;
    rule->line = read->line;
    game->count.rules += 1u;
    return REDDO2D_READ;
}

// The lines of the `length` bytes of the text, each a statement of the top or a rule kept. The answer is
// REDDO2D_READ, or the refusal of a line at `read->line`
static unsigned int game_walked(GameRead *read, unsigned int length)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < length);)
    {
        const StatementLine line = statement_line(read->text, length, at);
        StatementWord words[REDDO2D_WORDS];
        unsigned int count = 0u;
        unsigned int code = 0u;
        read->line += 1u;
        at = line.next;
        if (line.length == 0u)
        {
            continue;
        }
        answer = (line.length >= REDDO2D_STATEMENT) ? REDDO2D_TEXT_LONG
                                                    : statement_words_split(line.text, line.length, words, &count);
        if ((answer != REDDO2D_READ) || (words[0].text[0] == ';'))
        {
            continue;
        }
        answer = (statement_code(words[0], game_statements(), &code) == REDDO2D_READ)
                     ? game_statement_read(read, words, count, line.at)
                     : game_rule_kept(read, line.at);
    }
    return answer;
}

// the order of two keys by their names
static int game_name_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const Reddo2dNameKey *)left)->name,
                           .other = ((const Reddo2dNameKey *)right)->name, .bytes = REDDO2D_CHAIN_BYTES);
}

// the name of the record of the place `place`, and its line, 0 for a target
static const char *game_place_name(const Reddo2dGame *game, unsigned int place, unsigned int *line)
{
    const unsigned int index = REDDO2D_GAME_INDEX(place);
    switch (REDDO2D_GAME_KIND(place))
    {
    case REDDO2D_GAME_OBJECT:
        *line = game->objects[index].line;
        return game->objects[index].name;
    case REDDO2D_GAME_ATLAS:
        *line = game->atlases[index].line;
        return game->atlases[index].name;
    case REDDO2D_GAME_MAP:
        *line = game->maps[index].line;
        return game->maps[index].name;
    case REDDO2D_GAME_SOUND:
        *line = game->sounds[index].line;
        return game->sounds[index].name;
    case REDDO2D_GAME_LIGHT:
        *line = game->lights[index].line;
        return game->lights[index].name;
    default:
        *line = 0u;
        return s_targets[index];
    }
}

// The names of the records and of the targets put in the table of names, and sorted. Two of one name are a refusal at
// the later line. The answer is REDDO2D_READ, or a refusal at `line_out`
static unsigned int game_names_sorted(Reddo2dGame *game, const CellOwner *owner, unsigned int *line_out)
{
    const unsigned int kinds[6][2] = {
        {REDDO2D_GAME_OBJECT, game->count.objects}, {REDDO2D_GAME_ATLAS, game->count.atlases},
        {REDDO2D_GAME_MAP, game->count.maps},       {REDDO2D_GAME_SOUND, game->count.sounds},
        {REDDO2D_GAME_LIGHT, game->count.lights},   {REDDO2D_GAME_TARGET, 2u}};
    unsigned int at = 0u;
    for (unsigned int kind = 0u; kind < 6u; kind += 1u)
    {
        for (unsigned int each = 0u; each < kinds[kind][1]; each += 1u)
        {
            unsigned int line = 0u;
            const unsigned int place = REDDO2D_GAME_PLACE(kinds[kind][0], each);
            const char *const name = game_place_name(game, place, &line);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = game->names[at].name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = game->names[at].name, .src = name,
                       .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
            game->names[at].place = place;
            game->names[at].scope = 0u;
            at += 1u;
        }
    }
    game->count.names = at;
    const unsigned int twice = statement_sorted(game->names, at, EMBED_SIZEOF(Reddo2dNameKey), game_name_order, owner);
    if (twice == 0u)
    {
        return REDDO2D_READ;
    }
    if (twice == REDDO2D_NONE)
    {
        *line_out = 0u;
        return REDDO2D_NO_CELL;
    }
    unsigned int one = 0u;
    unsigned int other = 0u;
    (void)game_place_name(game, game->names[twice - 1u].place, &one);
    (void)game_place_name(game, game->names[twice].place, &other);
    // the sort can put either of the two first, and the refusal names the later line
    *line_out = (one > other) ? one : other;
    return REDDO2D_TWICE;
}

// the order of two numbers
static int game_number_order(unsigned int one, unsigned int other)
{
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The order of two rules: by event, object, other object, detail, state, then key. The sort keeps the order of the
// file inside one of each
static int game_rule_order(const void *left, const void *right)
{
    const Reddo2dRule *const one = (const Reddo2dRule *)left;
    const Reddo2dRule *const other = (const Reddo2dRule *)right;
    const int orders[5] = {game_number_order(one->event, other->event), game_number_order(one->object, other->object),
                           game_number_order(one->other, other->other), game_number_order(one->detail, other->detail),
                           game_number_order(one->state, other->state)};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (orders[at] != 0)
        {
            return orders[at];
        }
    }
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->key, .other = other->key, .bytes = REDDO2D_CHAIN_BYTES);
}

// Each rule read against the names, then the rules sorted. The answer is REDDO2D_READ, or a refusal at `line_out`
static unsigned int game_rules_read(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                    unsigned int *line_out)
{
    for (unsigned int at = 0u; at < game->count.rules; at += 1u)
    {
        Reddo2dRule *const rule = &game->rules[at];
        const unsigned int answer = game_rule_read(game, text, length, rule->at, rule);
        if (answer != REDDO2D_READ)
        {
            *line_out = rule->line;
            return answer;
        }
        const unsigned int verb = rule->action.verb;
        const int sizes = (verb == REDDO2D_VERB_VIEW_SIZE_SET) || (verb == REDDO2D_VERB_VIEW_SIZE_ADD);
        game->view_sized = sizes ? 1u : game->view_sized;
    }
    *line_out = 0u;
    return (statement_sorted(game->rules, game->count.rules, EMBED_SIZEOF(Reddo2dRule), game_rule_order, owner) ==
            REDDO2D_NONE)
               ? REDDO2D_NO_CELL
               : REDDO2D_READ;
}

unsigned int reddo2d_game_read(const Reddo2dGameCfg *args)
{
    Reddo2dGame *const game = args->game;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &game->count, .val = 0, .bytes = EMBED_SIZEOF(game->count));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = game->name, .val = 0, .bytes = EMBED_SIZEOF(game->name));
    game->view_width = 320u;
    game->view_height = 180u;
    game->speed = 60u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = game->font, .val = 0, .bytes = EMBED_SIZEOF(game->font));
    game->font_size = 0u;
    game->font_line = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = game->style, .src = s_styles, .bytes = EMBED_SIZEOF(game->style));
    game->styles_given = 0u;
    game->hdr_scale = 0;
    game->light_scale = 0;
    // a game with no statement of the camera shows its view at a whole scale in a window box, with no snap
    game->crop_frame = REDDO2D_CROP_WINDOWBOX;
    game->grid_snapping = REDDO2D_SNAPPING_NONE;
    game->filter_mode = REDDO2D_FILTER_RETRO_AA;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = game->head, .val = 0, .bytes = EMBED_SIZEOF(game->head));
    game->view_sized = 0u;
    GameRead read = {.game = game, .text = args->text};
    unsigned int answer = game_verbs_sorted() ? REDDO2D_READ : REDDO2D_UNKNOWN;
    answer = (answer == REDDO2D_READ) ? game_walked(&read, args->length) : answer;
    unsigned int line = read.line;
    if ((answer == REDDO2D_READ) && !read.headed)
    {
        answer = REDDO2D_NO_HEAD;
        line = 0u;
    }
    answer = (answer == REDDO2D_READ) ? game_names_sorted(game, args->owner, &line) : answer;
    answer =
        (answer == REDDO2D_READ) ? game_objects_resolved(game, args->text, args->length, args->owner, &line) : answer;
    answer =
        (answer == REDDO2D_READ) ? game_lights_resolved(game, args->text, args->length, args->owner, &line) : answer;
    answer = (answer == REDDO2D_READ) ? game_rules_read(game, args->text, args->length, args->owner, &line) : answer;
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &game->count, .val = 0, .bytes = EMBED_SIZEOF(game->count));
        if (args->line_out != EMBED_NULL)
        {
            *args->line_out = line;
        }
    }
    return answer;
}

unsigned int reddo2d_game_found(const Reddo2dGameCfg *args)
{
    return EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = args->game_read->names,
                      .names_count = args->game_read->count.names, .name = args->name);
}

unsigned int reddo2d_game_checked(const Reddo2dGameCfg *args)
{
    Reddo2dGameCounts counts;
    unsigned int answer = EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = args->text, .length = args->length,
                                     .counts_out = &counts);
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) : 0ULL;
    void *const cell =
        (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc(bytes, args->owner) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (cell == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer != REDDO2D_READ)
    {
        *args->line_out = 0u;
        return answer;
    }
    Reddo2dGame game;
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = cell, .game = &game);
    *args->line_out = 0u;
    answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = args->text, .length = args->length, .game = &game,
                        .owner = args->owner, .line_out = args->line_out);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
