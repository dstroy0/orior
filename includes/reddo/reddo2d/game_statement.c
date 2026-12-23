// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_statement.c: the statements of the top of a game, and the names that they give found after the sort of the
// names. The walk reads the head, the atlases, the maps, the sounds and the objects. It keeps the place of the line of
// each variable and each instance. After the sort, each of those lines reads again for the object that it names
#include "../../arith/arith.h"
#include "../../font/font_program.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// the words of the statements, in the order of their codes
static const char *const s_statements[GAME_STATEMENTS] = {"game",
                                                          "view",
                                                          "speed",
                                                          "atlas",
                                                          "map",
                                                          "object",
                                                          "variable",
                                                          "instance",
                                                          "font",
                                                          "sound",
                                                          "light",
                                                          "light_point",
                                                          "blend_style",
                                                          "caster_point",
                                                          "hdr_emulation_scale",
                                                          "light_render_scale"};
const StatementWords g_game_statements = {s_statements, GAME_STATEMENTS};

// the words that the name of an object must not begin with
static const char *const s_kept[] = {"self", "other", "instance", "view", "room", "game", "layer", "draw_text"};
static const StatementWords s_kept_words = {s_kept, (unsigned int)(sizeof(s_kept) / sizeof(s_kept[0]))};

// The tables of words of the keys of an object. First come the sources of the shape of a caster, in the order of
// REDDO2D_CASTER_*. Then come the casting options, in the order of REDDO2D_CASTING_*, and the materials, in the order
// of REDDO2D_MATERIAL_*
static const char *const s_casters[] = {"none", "shape_editor", "sprite_renderer", "collider_2d", "sprite_skin"};
static const char *const s_castings[] = {"self_shadow", "cast_shadow", "cast_and_self_shadow", "none"};
static const char *const s_materials[] = {"lit", "unlit"};
static const StatementWords s_object_tables[3] = {
    {s_casters, (unsigned int)(sizeof(s_casters) / sizeof(s_casters[0]))},
    {s_castings, (unsigned int)(sizeof(s_castings) / sizeof(s_castings[0]))},
    {s_materials, (unsigned int)(sizeof(s_materials) / sizeof(s_materials[0]))}};

// The keys of an object. The sprite, the mask, the light, the caster layers and the rendering layers are texts. Each
// other key is a value of REDDO2D_OBJECT_*
const StatementKey g_game_object_keys[] = {
    {"sprite_index", 0u, STATEMENT_TEXT, 0u},
    {"mask_index", 1u, STATEMENT_TEXT, 0u},
    {"light", 2u, STATEMENT_TEXT, 0u},
    {"caster_layers", 3u, STATEMENT_TEXT, 0u},
    {"rendering_layers", 4u, STATEMENT_TEXT, 0u},
    {"light_x", REDDO2D_OBJECT_LIGHT_X, STATEMENT_NUMBER, 0u},
    {"light_y", REDDO2D_OBJECT_LIGHT_Y, STATEMENT_NUMBER, 0u},
    {"shadow_caster", REDDO2D_OBJECT_SHADOW_CASTER, STATEMENT_WORD, 0u},
    {"casting_option", REDDO2D_OBJECT_CASTING_OPTION, STATEMENT_WORD, 1u},
    {"alpha_cutoff", REDDO2D_OBJECT_ALPHA_CUTOFF, STATEMENT_NUMBER, 0u},
    {"trim_edge", REDDO2D_OBJECT_TRIM_EDGE, STATEMENT_NUMBER, 0u},
    {"composite", REDDO2D_OBJECT_COMPOSITE, STATEMENT_NUMBER, 0u},
    {"depth", REDDO2D_OBJECT_DEPTH, STATEMENT_NUMBER, 0u},
    {"visible", REDDO2D_OBJECT_VISIBLE, STATEMENT_TRUTH, 0u},
    {"solid", REDDO2D_OBJECT_SOLID, STATEMENT_TRUTH, 0u},
    {"image_speed", REDDO2D_OBJECT_IMAGE_SPEED, STATEMENT_NUMBER, 0u},
    {"image_xscale", REDDO2D_OBJECT_IMAGE_XSCALE, STATEMENT_NUMBER, 0u},
    {"image_yscale", REDDO2D_OBJECT_IMAGE_YSCALE, STATEMENT_NUMBER, 0u},
    {"image_angle", REDDO2D_OBJECT_IMAGE_ANGLE, STATEMENT_NUMBER, 0u},
    {"image_alpha", REDDO2D_OBJECT_IMAGE_ALPHA, STATEMENT_NUMBER, 0u},
    {"hspeed", REDDO2D_OBJECT_HSPEED, STATEMENT_NUMBER, 0u},
    {"vspeed", REDDO2D_OBJECT_VSPEED, STATEMENT_NUMBER, 0u},
    {"gravity", REDDO2D_OBJECT_GRAVITY, STATEMENT_NUMBER, 0u},
    {"gravity_direction", REDDO2D_OBJECT_GRAVITY_DIRECTION, STATEMENT_NUMBER, 0u},
    {"friction", REDDO2D_OBJECT_FRICTION, STATEMENT_NUMBER, 0u},
    {"pushbox", REDDO2D_OBJECT_PUSHBOX, STATEMENT_NUMBER, 0u},
    {"root_motion", REDDO2D_OBJECT_ROOT_MOTION, STATEMENT_TRUTH, 0u},
    {"ragdoll", REDDO2D_OBJECT_RAGDOLL, STATEMENT_TRUTH, 0u},
    {"strength", REDDO2D_OBJECT_STRENGTH, STATEMENT_NUMBER, 0u},
    {"damping", REDDO2D_OBJECT_DAMPING, STATEMENT_NUMBER, 0u},
    {"falloff", REDDO2D_OBJECT_FALLOFF, STATEMENT_NUMBER, 0u},
    {"density", REDDO2D_OBJECT_DENSITY, STATEMENT_NUMBER, 0u},
    {"static_friction", REDDO2D_OBJECT_STATIC_FRICTION, STATEMENT_NUMBER, 0u},
    {"dynamic_friction", REDDO2D_OBJECT_DYNAMIC_FRICTION, STATEMENT_NUMBER, 0u},
    {"restitution", REDDO2D_OBJECT_RESTITUTION, STATEMENT_NUMBER, 0u},
    {"slack", REDDO2D_OBJECT_SLACK, STATEMENT_NUMBER, 0u},
    {"material", REDDO2D_OBJECT_MATERIAL, STATEMENT_WORD, 2u},
    {"image_blend", REDDO2D_OBJECT_IMAGE_BLEND, STATEMENT_DARK, 0u},
};
const unsigned int g_game_object_keys_count =
    (unsigned int)(sizeof(g_game_object_keys) / sizeof(g_game_object_keys[0]));

// The keys of an instance, each a value of REDDO2D_PLACEMENT_*. Then the value of the object that each of them takes
// the place of
const StatementKey g_game_instance_keys[] = {
    {"depth", REDDO2D_PLACEMENT_DEPTH, STATEMENT_NUMBER, 0u},
    {"visible", REDDO2D_PLACEMENT_VISIBLE, STATEMENT_TRUTH, 0u},
    {"image_speed", REDDO2D_PLACEMENT_IMAGE_SPEED, STATEMENT_NUMBER, 0u},
    {"image_xscale", REDDO2D_PLACEMENT_IMAGE_XSCALE, STATEMENT_NUMBER, 0u},
    {"image_yscale", REDDO2D_PLACEMENT_IMAGE_YSCALE, STATEMENT_NUMBER, 0u},
    {"image_angle", REDDO2D_PLACEMENT_IMAGE_ANGLE, STATEMENT_NUMBER, 0u},
    {"image_alpha", REDDO2D_PLACEMENT_IMAGE_ALPHA, STATEMENT_NUMBER, 0u},
};
const unsigned int g_game_instance_keys_count =
    (unsigned int)(sizeof(g_game_instance_keys) / sizeof(g_game_instance_keys[0]));
static const unsigned int s_placement_objects[REDDO2D_PLACEMENT_VALUES] = {
    REDDO2D_OBJECT_DEPTH,        REDDO2D_OBJECT_VISIBLE,     REDDO2D_OBJECT_IMAGE_SPEED, REDDO2D_OBJECT_IMAGE_XSCALE,
    REDDO2D_OBJECT_IMAGE_YSCALE, REDDO2D_OBJECT_IMAGE_ANGLE, REDDO2D_OBJECT_IMAGE_ALPHA};

// The values of an object with no parent, in 16.16: visible, an image speed of 1, a scale of 1, full opacity, and a
// gravity that goes down. An object has no pushbox, and its root motion and its ragdoll are off. The drives of a
// ragdoll close a quarter of their gap in each step and have the critical damping. Each joint keeps half of the
// strength of the joint above it.
//
// The density is half a mass for each square pixel, as GameMaker gives a fixture. A contact holds by a static friction
// of 0.8, rubs by a dynamic friction of 0.5, and gives back a tenth of its speed. A joint bends 0.26 radians past its
// frames. Its light is at its place, and it has no shadow caster.
//
// A caster casts its shadow and cuts at an alpha of 0.1, as a Shadow Caster 2D of Unity does. It has no trim edge and
// no composite group. The sprite is lit, the tint is white, and the sprite has no turn
static const embed_i32 s_object_defaults[REDDO2D_OBJECT_VALUES] = {0,
                                                                   REDDO2D_FIXED(1),
                                                                   0,
                                                                   REDDO2D_FIXED(1),
                                                                   REDDO2D_FIXED(1),
                                                                   REDDO2D_FIXED(1),
                                                                   REDDO2D_FIXED(1),
                                                                   0,
                                                                   0,
                                                                   0,
                                                                   REDDO2D_FIXED(270),
                                                                   0,
                                                                   0,
                                                                   0,
                                                                   0,
                                                                   REDDO2D_FIXED(1) / 4,
                                                                   REDDO2D_FIXED(1),
                                                                   REDDO2D_FIXED(1) / 2,
                                                                   REDDO2D_FIXED(1) / 2,
                                                                   (REDDO2D_FIXED(1) * 4) / 5,
                                                                   REDDO2D_FIXED(1) / 2,
                                                                   REDDO2D_FIXED(1) / 10,
                                                                   (REDDO2D_FIXED(1) * 26) / 100,
                                                                   0,
                                                                   0,
                                                                   0,
                                                                   REDDO2D_FIXED(REDDO2D_CASTING_CAST),
                                                                   REDDO2D_FIXED(1) / 10,
                                                                   0,
                                                                   0,
                                                                   REDDO2D_FIXED(REDDO2D_MATERIAL_LIT),
                                                                   0x00ffffff,
                                                                   0};

unsigned int game_whole(StatementWord word, double low, double high, unsigned int *value)
{
    double number = 0.0;
    const unsigned int answer = statement_number(word, &number);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((number < low) || (number > high) || (number != arith_floor(number)))
    {
        return REDDO2D_RANGE;
    }
    // a whole number from `low` to `high` lies inside 32 bits
    *value = (unsigned int)number;
    return REDDO2D_READ;
}

// An atlas or a map: its name and its path into the next record of `files`. The answer is REDDO2D_READ, or a refusal
static unsigned int game_file_read(const GameRead *read, const StatementWord *words, unsigned int count,
                                   Reddo2dGameFile *files, unsigned int *files_count, unsigned int room)
{
    if (count != 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (*files_count == room)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dGameFile *const file = &files[*files_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .val = 0, .bytes = sizeof(*file));
    if ((statement_name_set(file->name, words[1]) != REDDO2D_READ) || (words[2].length >= REDDO2D_PATH_BYTES))
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->path, .src = words[2].text, .bytes = words[2].length);
    file->line = read->line;
    *files_count += 1u;
    return REDDO2D_READ;
}

// The font of the texts of the game: the path of its `.pen` file and its size in pixels. The answer is REDDO2D_READ,
// or a refusal
static unsigned int game_font_read(const GameRead *read, const StatementWord *words, unsigned int count)
{
    Reddo2dGame *const game = read->game;
    if (count != 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (game->font_line != 0u)
    {
        return REDDO2D_TWICE;
    }
    if (words[1].length >= REDDO2D_PATH_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = game->font, .src = words[1].text, .bytes = words[1].length);
    game->font_line = read->line;
    return game_whole(words[2], (double)FONT_PROGRAM_PIXELS_MIN, (double)FONT_PROGRAM_PIXELS_MAX, &game->font_size);
}

// The values of the keys that an object gives, as the read of the keys put them in `number`, put in 16.16. A scale and
// a turn are each number of 16.16. An opacity, a strength, a damping, a falloff, an alpha cutoff, a friction and a
// restitution are from 0 to 1. A pushbox is not below 0. A density is from 0 to REDDO2D_DENSITY_MOST, and a slack from
// 0 to pi. The answer is REDDO2D_READ, or REDDO2D_RANGE
static unsigned int game_object_values(Reddo2dObject *object, const double *number)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < REDDO2D_OBJECT_VALUES); at += 1u)
    {
        const int fixed = game_given(object, at) && (at != REDDO2D_OBJECT_IMAGE_BLEND);
        answer = fixed ? statement_fixed(number[at], &object->value[at]) : REDDO2D_READ;
    }
    // a color of 6 hex digits is below 2 to the power 24, and it keeps its bits
    object->value[REDDO2D_OBJECT_IMAGE_BLEND] =
        game_given(object, REDDO2D_OBJECT_IMAGE_BLEND) ? (embed_i32)number[REDDO2D_OBJECT_IMAGE_BLEND] : 0;
    const double alpha = number[REDDO2D_OBJECT_IMAGE_ALPHA];
    const int pushes = number[REDDO2D_OBJECT_PUSHBOX] >= 0.0;
    const double strength = number[REDDO2D_OBJECT_STRENGTH];
    const double damping = number[REDDO2D_OBJECT_DAMPING];
    const double falloff = number[REDDO2D_OBJECT_FALLOFF];
    const double density = number[REDDO2D_OBJECT_DENSITY];
    const double cutoff = number[REDDO2D_OBJECT_ALPHA_CUTOFF];
    const int shares = (alpha >= 0.0) && (alpha <= 1.0) && (strength >= 0.0) && (strength <= 1.0) && (damping >= 0.0) &&
                       (damping <= 1.0) && (falloff >= 0.0) && (falloff <= 1.0) && (cutoff >= 0.0) && (cutoff <= 1.0);
    const int weighs = (density >= 0.0) && (density <= (double)REDDO2D_DENSITY_MOST);
    int contacts = 1;
    for (unsigned int at = REDDO2D_OBJECT_STATIC_FRICTION; at <= REDDO2D_OBJECT_RESTITUTION; at += 1u)
    {
        contacts = contacts && (number[at] >= 0.0) && (number[at] <= 1.0);
    }
    const double slack = number[REDDO2D_OBJECT_SLACK];
    const int bends = (slack >= 0.0) && (slack <= 3.14159265358979);
    const double group = number[REDDO2D_OBJECT_COMPOSITE];
    // a group from 0 to REDDO2D_COMPOSITE_MOST holds in an embed_i32, and the cast drops no part of a whole number
    const int groups =
        (group >= 0.0) && (group <= (double)REDDO2D_COMPOSITE_MOST) && ((double)(embed_i32)group == group);
    const int trims = number[REDDO2D_OBJECT_TRIM_EDGE] >= 0.0;
    const int fits = pushes && shares && weighs && contacts && bends && groups && trims;
    return ((answer == REDDO2D_READ) && !fits) ? REDDO2D_RANGE : answer;
}

// An object: its chain and its keys, and `at`, the place of its line in the text. The answer is REDDO2D_READ, or a
// refusal
static unsigned int game_object_read(const GameRead *read, const StatementWord *words, unsigned int count,
                                     unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (game->count.objects == game->room.objects)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dObject *const object = &game->objects[game->count.objects];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = object, .val = 0, .bytes = sizeof(*object));
    unsigned int answer = statement_named(words, count, object->name);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the first link of the chain must not be a word of the game
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = words[1].text, .cap = words[1].length, .byte = '.');
    // the dot, where found, lies inside the word
    const StatementWord first = {words[1].text, (dot != NULL) ? (unsigned int)(dot - words[1].text) : words[1].length};
    unsigned int kept = 0u;
    if (statement_code(first, &s_kept_words, &kept) == REDDO2D_READ)
    {
        return REDDO2D_UNKNOWN;
    }
    double number[REDDO2D_OBJECT_VALUES] = {0.0,  1.0, 0.0, 1.0, 1.0,  1.0, 1.0, 0.0, 0.0, 0.0,        270.0,
                                            0.0,  0.0, 0.0, 0.0, 0.25, 1.0, 0.5, 0.5, 0.8, 0.5,        0.1,
                                            0.26, 0.0, 0.0, 0.0, 1.0,  0.1, 0.0, 0.0, 0.0, 16777215.0, 0.0};
    unsigned int text[10] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    StatementRecord record = statement_record(STATEMENT_KEYS(g_game_object_keys), number, object->given);
    record.text = text;
    answer = statement_keys_read(read->text, s_object_tables, words + 2u, count - 2u, &record);
    char *const names[3] = {object->sprite, object->mask, object->light};
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 3u); at += 1u)
    {
        char *const name = names[at];
        answer = (text[(2u * at) + 1u] == 0u)
                     ? REDDO2D_READ
                     : statement_name_set(name, (StatementWord){read->text + text[2u * at], text[(2u * at) + 1u]});
    }
    answer = ((answer == REDDO2D_READ) && (text[7] != 0u))
                 ? game_layers_read((StatementWord){read->text + text[6], text[7]}, &object->caster_layers)
                 : answer;
    answer = ((answer == REDDO2D_READ) && (text[9] != 0u))
                 ? game_rendering_read((StatementWord){read->text + text[8], text[9]}, &object->rendering)
                 : answer;
    answer = (answer == REDDO2D_READ) ? game_object_values(object, number) : answer;
    object->lamp = REDDO2D_NONE;
    object->parent = REDDO2D_NONE;
    object->line = read->line;
    object->at = at;
    game->count.objects += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// An instance: its place, its keys, and the place of its line. After the sort of the names, the read reads that line
// again for its object. The answer is REDDO2D_READ, or a refusal
static unsigned int game_instance_read(const GameRead *read, const StatementWord *words, unsigned int count,
                                       unsigned int at)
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
    *placement = (Reddo2dPlacement){.object = REDDO2D_NONE, .line = read->line, .at = at};
    double number[REDDO2D_PLACEMENT_VALUES] = {0.0};
    const StatementRecord record = statement_record(STATEMENT_KEYS(g_game_instance_keys), number, &placement->given);
    answer = statement_fixed(place[0], &placement->x);
    answer = (answer == REDDO2D_READ) ? statement_fixed(place[1], &placement->y) : answer;
    // no key of an instance takes a word of a table
    answer = (answer == REDDO2D_READ) ? statement_keys_read(read->text, NULL, words + 4u, count - 4u, &record) : answer;
    for (unsigned int value = 0u; (answer == REDDO2D_READ) && (value < REDDO2D_PLACEMENT_VALUES); value += 1u)
    {
        answer = statement_fixed(number[value], &placement->value[value]);
    }
    const double alpha = number[REDDO2D_PLACEMENT_IMAGE_ALPHA];
    answer = ((answer == REDDO2D_READ) && ((alpha < 0.0) || (alpha > 1.0))) ? REDDO2D_RANGE : answer;
    game->count.placements += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// A variable: its value, and the place of its line. After the sort of the names, the read reads that line again for
// its object. The answer is REDDO2D_READ, or a refusal
static unsigned int game_variable_read(const GameRead *read, const StatementWord *words, unsigned int count,
                                       unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count != 4u)
    {
        return REDDO2D_WORD_COUNT;
    }
    double number = 0.0;
    unsigned int answer = statement_number(words[3], &number);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (game->count.variables == game->room.variables)
    {
        return REDDO2D_TABLE_FULL;
    }
    if (game_variable_kept(words[2]) != REDDO2D_NONE)
    {
        return REDDO2D_UNKNOWN;
    }
    Reddo2dVariable *const variable = &game->variables[game->count.variables];
    answer = statement_name_set(variable->name, words[2]);
    answer = (answer == REDDO2D_READ) ? statement_fixed(number, &variable->value) : answer;
    variable->object = REDDO2D_NONE;
    variable->line = read->line;
    variable->at = at;
    game->count.variables += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

// The number of a head statement of one number, from `low` to `high`, into `value` in 16.16. A value that is not 0
// comes from a line before it. The answer is REDDO2D_READ, REDDO2D_WORD_COUNT, REDDO2D_NUMBER, REDDO2D_RANGE or
// REDDO2D_TWICE
static unsigned int game_scale_read(const StatementWord *words, unsigned int count, double low, double high,
                                    embed_i32 *value)
{
    if (count != 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (*value != 0)
    {
        return REDDO2D_TWICE;
    }
    double number = 0.0;
    unsigned int answer = statement_number(words[1], &number);
    answer = ((answer == REDDO2D_READ) && ((number < low) || (number > high))) ? REDDO2D_RANGE : answer;
    return (answer == REDDO2D_READ) ? statement_fixed(number, value) : answer;
}

// The place of the head statement `head` kept, on the line of `read` at `at`, where `answer` is REDDO2D_READ. The
// answer is `answer`
static unsigned int game_head_kept(const GameRead *read, unsigned int head, unsigned int at, unsigned int answer)
{
    if (answer == REDDO2D_READ)
    {
        read->game->head[head] = (Reddo2dHeadPlace){.line = read->line, .at = at};
    }
    return answer;
}

unsigned int game_statement_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    unsigned int statement = 0u;
    (void)statement_code(words[0], &g_game_statements, &statement);
    if (statement == GAME_STATEMENT_GAME)
    {
        if (read->headed)
        {
            return REDDO2D_TWICE;
        }
        read->headed = 1;
        return game_head_kept(read, REDDO2D_HEAD_GAME, at,
                              (count == 2u) ? statement_name_set(game->name, words[1]) : REDDO2D_WORD_COUNT);
    }
    if (!read->headed)
    {
        return REDDO2D_NO_HEAD;
    }
    switch (statement)
    {
    case GAME_STATEMENT_VIEW: {
        unsigned int answer = (count == 3u) ? game_whole(words[1], 1.0, 4096.0, &game->view_width) : REDDO2D_WORD_COUNT;
        return (answer == REDDO2D_READ) ? game_whole(words[2], 1.0, 4096.0, &game->view_height) : answer;
    }
    case GAME_STATEMENT_SPEED:
        return (count == 2u) ? game_whole(words[1], 1.0, 240.0, &game->speed) : REDDO2D_WORD_COUNT;
    case GAME_STATEMENT_ATLAS:
        return game_file_read(read, words, count, game->atlases, &game->count.atlases, game->room.atlases);
    case GAME_STATEMENT_MAP:
        return game_file_read(read, words, count, game->maps, &game->count.maps, game->room.maps);
    case GAME_STATEMENT_SOUND:
        return game_file_read(read, words, count, game->sounds, &game->count.sounds, game->room.sounds);
    case GAME_STATEMENT_OBJECT:
        return game_object_read(read, words, count, at);
    case GAME_STATEMENT_INSTANCE:
        return game_instance_read(read, words, count, at);
    case GAME_STATEMENT_FONT:
        return game_font_read(read, words, count);
    case GAME_STATEMENT_LIGHT:
        return game_light_read(read, words, count, at);
    case GAME_STATEMENT_LIGHT_POINT:
        return game_light_point_read(read, words, count, at);
    case GAME_STATEMENT_BLEND_STYLE:
        return game_style_read(read, words, count, at);
    case GAME_STATEMENT_CASTER_POINT:
        return game_caster_point_read(read, words, count, at);
    case GAME_STATEMENT_HDR_SCALE:
        return game_head_kept(read, REDDO2D_HEAD_HDR, at,
                              game_scale_read(words, count, 1.0, 32767.0, &game->hdr_scale));
    case GAME_STATEMENT_LIGHT_SCALE:
        return game_head_kept(read, REDDO2D_HEAD_LIGHT_SCALE, at,
                              game_scale_read(words, count, 0.0625, 1.0, &game->light_scale));
    default:
        return game_variable_read(read, words, count, at);
    }
}

// The record of the kind `kind` that the word names, into `index`. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN
static unsigned int game_kind_named(const Reddo2dGame *game, StatementWord word, unsigned int kind, unsigned int *index)
{
    char name[REDDO2D_CHAIN_BYTES];
    if (statement_name_set(name, word) != REDDO2D_READ)
    {
        return REDDO2D_TEXT_LONG;
    }
    const unsigned int place = EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = name);
    if ((place == REDDO2D_NONE) || (REDDO2D_GAME_KIND(place) != kind))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    *index = REDDO2D_GAME_INDEX(place);
    return REDDO2D_READ;
}

unsigned int game_line_named(const Reddo2dGame *game, const char *text, unsigned int length, unsigned int at,
                             unsigned int kind, unsigned int *index)
{
    const StatementLine line = statement_line(text, length, at);
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the walk read the line whole, and it splits as it split there
    (void)statement_words_split(line.text, line.length, words, &count);
    return game_kind_named(game, words[1], kind, index);
}

unsigned int game_sprite_found(const Reddo2dGame *game, const char *sprite)
{
    const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = sprite);
    return ((sprite[0] == '\0') || ((place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_ATLAS)))
               ? REDDO2D_READ
               : REDDO2D_NAME_UNKNOWN;
}

// The parent of the object `at`, the values, the caster layers and the points that it takes from its parent, and the
// place of its light. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for an object before its parent, a sprite of
// no atlas, or a light of no name
static unsigned int game_object_parented(Reddo2dGame *game, unsigned int at)
{
    Reddo2dObject *const object = &game->objects[at];
    if ((game_sprite_found(game, object->sprite) != REDDO2D_READ) ||
        (game_sprite_found(game, object->mask) != REDDO2D_READ))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = object->name);
    const int parented = (place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_OBJECT);
    if (parented && (REDDO2D_GAME_INDEX(place) > at))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    object->parent = parented ? REDDO2D_GAME_INDEX(place) : REDDO2D_NONE;
    const embed_i32 *const from = parented ? game->objects[object->parent].value : s_object_defaults;
    for (unsigned int value = 0u; value < REDDO2D_OBJECT_VALUES; value += 1u)
    {
        object->value[value] = game_given(object, value) ? object->value[value] : from[value];
    }
    game_caster_parented(object, parented ? &game->objects[object->parent] : NULL);
    // an object that names no rendering layers takes those of its parent, or else the Default layer
    const unsigned int inherited = parented ? game->objects[object->parent].rendering : REDDO2D_RENDERING_DEFAULT;
    object->rendering = (object->rendering != 0u) ? object->rendering : inherited;
    if (parented)
    {
        const Reddo2dObject *const parent = &game->objects[object->parent];
        const char *const sprite = (object->sprite[0] == '\0') ? parent->sprite : object->sprite;
        const char *const mask_name = (object->mask[0] == '\0') ? parent->mask : object->mask;
        const char *const light = (object->light[0] == '\0') ? parent->light : object->light;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = object->sprite, .src = sprite, .bytes = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = object->mask, .src = mask_name, .bytes = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = object->light, .src = light, .bytes = REDDO2D_CHAIN_BYTES);
        object->variables = parent->variables;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = object->variable, .src = parent->variable,
                   .bytes = sizeof(object->variable));
    }
    if (object->light[0] == '\0')
    {
        return REDDO2D_READ;
    }
    // a name is shorter than REDDO2D_CHAIN_BYTES, and its length lies inside 32 bits
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = object->light, .cap = REDDO2D_CHAIN_BYTES);
    return game_kind_named(game, (StatementWord){object->light, length}, REDDO2D_GAME_LIGHT, &object->lamp);
}

// each value of the instance `placement` that its line does not give, taken from its object
static void game_placement_filled(const Reddo2dGame *game, Reddo2dPlacement *placement)
{
    const embed_i32 *const from = game->objects[placement->object].value;
    for (unsigned int value = 0u; value < REDDO2D_PLACEMENT_VALUES; value += 1u)
    {
        const int given = ((placement->given >> value) & 1u) != 0u;
        placement->value[value] = given ? placement->value[value] : from[s_placement_objects[value]];
    }
}

// the order of two variables by the place of their object
static int game_variable_order(const void *left, const void *right)
{
    const unsigned int one = ((const Reddo2dVariable *)left)->object;
    const unsigned int other = ((const Reddo2dVariable *)right)->object;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The first variable of the object `object` among the sorted variables, by a binary search
static unsigned int game_variables_first(const Reddo2dGame *game, unsigned int object)
{
    unsigned int low = 0u;
    unsigned int high = game->count.variables;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = game->variables[middle].object < object;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// The variables of the object `at`, after those that it takes from its parent. A variable of the name of one of its
// parent takes its place. The answer is REDDO2D_READ, REDDO2D_TWICE, or REDDO2D_TABLE_FULL at `line_out`
static unsigned int game_object_variables(Reddo2dGame *game, unsigned int at, unsigned int *line_out)
{
    Reddo2dObject *const object = &game->objects[at];
    const unsigned int inherited = object->variables;
    for (unsigned int each = game_variables_first(game, at);
         (each < game->count.variables) && (game->variables[each].object == at); each += 1u)
    {
        const Reddo2dVariable *const variable = &game->variables[each];
        unsigned int found = object->variables;
        for (unsigned int slot = 0u; slot < object->variables; slot += 1u)
        {
            const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = game->variables[object->variable[slot]].name,
                                        .other = variable->name, .bytes = REDDO2D_CHAIN_BYTES) == 0;
            found = same ? slot : found;
        }
        *line_out = variable->line;
        if ((found < object->variables) && (found >= inherited))
        {
            return REDDO2D_TWICE;
        }
        if ((found == object->variables) && (object->variables == REDDO2D_VARIABLES))
        {
            return REDDO2D_TABLE_FULL;
        }
        object->variable[found] = each;
        object->variables += (found == object->variables) ? 1u : 0u;
    }
    return REDDO2D_READ;
}

// The variable of the object `at` for each key of its light that names one. The object has the variable, or the world
// keeps it. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN at the line of the object
static unsigned int game_object_bound(Reddo2dGame *game, unsigned int at, unsigned int *line_out)
{
    Reddo2dObject *const object = &game->objects[at];
    *line_out = object->line;
    if (object->lamp == REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    const Reddo2dLight *const light = &game->lights[object->lamp];
    unsigned int answer = REDDO2D_READ;
    for (unsigned int bind = 0u; (answer == REDDO2D_READ) && (bind < light->binds); bind += 1u)
    {
        answer = game_variable_found(game, at, light->bound[bind], &object->light_variable[bind]);
    }
    return answer;
}

unsigned int game_objects_resolved(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                   unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.variables); at += 1u)
    {
        answer = game_line_named(game, text, length, game->variables[at].at, REDDO2D_GAME_OBJECT,
                                 &game->variables[at].object);
        *line_out = game->variables[at].line;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        answer = game_line_named(game, text, length, game->placements[at].at, REDDO2D_GAME_OBJECT,
                                 &game->placements[at].object);
        *line_out = game->placements[at].line;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (statement_sorted(game->variables, game->count.variables, sizeof(Reddo2dVariable), game_variable_order, owner) ==
        REDDO2D_NONE)
    {
        *line_out = 0u;
        return REDDO2D_NO_CELL;
    }
    answer = game_caster_points_resolved(game, text, length, owner, line_out);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.objects); at += 1u)
    {
        *line_out = game->objects[at].line;
        answer = game_object_parented(game, at);
        answer = (answer == REDDO2D_READ) ? game_object_variables(game, at, line_out) : answer;
        answer = (answer == REDDO2D_READ) ? game_object_bound(game, at, line_out) : answer;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        game_placement_filled(game, &game->placements[at]);
    }
    return (answer == REDDO2D_READ) ? game_casters_checked(game, line_out) : answer;
}
