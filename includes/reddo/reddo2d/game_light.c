// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_light.c: the lights of a game and the blend styles of their light, as the 2D lights of Unity have them
// (game_format.md). The walk reads each light, each blend style, and each point of a freeform or a mesh light. A point
// keeps the place of its line. After the sort of the names, that line reads again for the light that it names. Then
// each light takes its points, and the read checks its shape and its sprite. A key of a number can name a variable of
// the object that carries the light, and the light keeps the name
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// the kinds of a light, in the order of REDDO2D_LIGHT_*
static const char *const s_kinds[] = {"global", "spot", "freeform", "sprite", "mesh"};
static const StatementWords s_kind_words = {s_kinds, (unsigned int)(sizeof(s_kinds) / sizeof(s_kinds[0]))};

// the layers that a light lights or that a caster shadows, in the order of REDDO2D_LAYER_*
static const char *const s_layers[] = {"far", "near", "instances", "front"};
static const StatementWords s_layer_words = {s_layers, (unsigned int)(sizeof(s_layers) / sizeof(s_layers[0]))};

// the tables of words of the keys of a light: the overlaps, then the normal modes
static const char *const s_overlaps[] = {"additive", "alpha_blend"};
static const char *const s_normals[] = {"disabled", "fast", "accurate"};
static const StatementWords s_light_tables[2] = {
    {s_overlaps, (unsigned int)(sizeof(s_overlaps) / sizeof(s_overlaps[0]))},
    {s_normals, (unsigned int)(sizeof(s_normals) / sizeof(s_normals[0]))}};

// the modes of a blend style, and the channels of its mask after the first, which is none
static const char *const s_modes[] = {"multiply", "additive", "subtractive"};
static const StatementWords s_mode_words = {s_modes, (unsigned int)(sizeof(s_modes) / sizeof(s_modes[0]))};
static const char *const s_channels[] = {"r", "g", "b", "a"};
static const StatementWords s_channel_words = {s_channels, (unsigned int)(sizeof(s_channels) / sizeof(s_channels[0]))};

// The factor that multiplies the color and the factor that adds to it, for each mode, in 16.16. Unity gives these
// factors to its blend modes
static const embed_i32 s_mode_factors[3][2] = {{REDDO2D_FIXED(1), 0}, {0, REDDO2D_FIXED(1)}, {0, -REDDO2D_FIXED(1)}};

// The keys of a light. The layers, the sprite, the cookie and the rendering layers are texts, and each other key is a
// value of REDDO2D_LIGHT_*. A key of a number takes a number or the name of a variable
const StatementKey g_game_light_keys[] = {
    {"color", REDDO2D_LIGHT_COLOR, STATEMENT_DARK, 0u},
    {"alpha", REDDO2D_LIGHT_ALPHA, STATEMENT_BOUND, 0u},
    {"intensity", REDDO2D_LIGHT_INTENSITY, STATEMENT_BOUND, 0u},
    {"layers", 0u, STATEMENT_TEXT, 0u},
    {"rendering_layers", 3u, STATEMENT_TEXT, 0u},
    {"blend_style", REDDO2D_LIGHT_BLEND_STYLE, STATEMENT_BOUND, 0u},
    {"order", REDDO2D_LIGHT_ORDER, STATEMENT_BOUND, 0u},
    {"overlap", REDDO2D_LIGHT_OVERLAP, STATEMENT_WORD, 0u},
    {"inner_radius", REDDO2D_LIGHT_INNER_RADIUS, STATEMENT_BOUND, 0u},
    {"outer_radius", REDDO2D_LIGHT_OUTER_RADIUS, STATEMENT_BOUND, 0u},
    {"inner_angle", REDDO2D_LIGHT_INNER_ANGLE, STATEMENT_BOUND, 0u},
    {"outer_angle", REDDO2D_LIGHT_OUTER_ANGLE, STATEMENT_BOUND, 0u},
    {"direction", REDDO2D_LIGHT_DIRECTION, STATEMENT_BOUND, 0u},
    {"falloff", REDDO2D_LIGHT_FALLOFF, STATEMENT_BOUND, 0u},
    {"falloff_strength", REDDO2D_LIGHT_FALLOFF_STRENGTH, STATEMENT_BOUND, 0u},
    {"sprite", 1u, STATEMENT_TEXT, 0u},
    {"cookie", 2u, STATEMENT_TEXT, 0u},
    {"shadows", REDDO2D_LIGHT_SHADOWS, STATEMENT_TRUTH, 0u},
    {"shadow_strength", REDDO2D_LIGHT_SHADOW_STRENGTH, STATEMENT_BOUND, 0u},
    {"shadow_softness", REDDO2D_LIGHT_SHADOW_SOFTNESS, STATEMENT_BOUND, 0u},
    {"shadow_falloff", REDDO2D_LIGHT_SHADOW_FALLOFF, STATEMENT_BOUND, 0u},
    {"shadow_color", REDDO2D_LIGHT_SHADOW_COLOR, STATEMENT_DARK, 0u},
    {"shadow_length", REDDO2D_LIGHT_SHADOW_LENGTH, STATEMENT_BOUND, 0u},
    {"shadow_angle", REDDO2D_LIGHT_SHADOW_ANGLE, STATEMENT_BOUND, 0u},
    {"shadow_side_softness", REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS, STATEMENT_BOUND, 0u},
    {"shadow_back_softness", REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS, STATEMENT_BOUND, 0u},
    {"shadow_alpha", REDDO2D_LIGHT_SHADOW_ALPHA, STATEMENT_BOUND, 0u},
    {"volume", REDDO2D_LIGHT_VOLUME, STATEMENT_BOUND, 0u},
    {"volume_shadow", REDDO2D_LIGHT_VOLUME_SHADOW, STATEMENT_BOUND, 0u},
    {"volume_color", REDDO2D_LIGHT_VOLUME_COLOR, STATEMENT_DARK, 0u},
    {"normals", REDDO2D_LIGHT_NORMALS, STATEMENT_WORD, 1u},
    {"normal_distance", REDDO2D_LIGHT_NORMAL_DISTANCE, STATEMENT_BOUND, 0u},
};
const unsigned int g_game_light_keys_count = (unsigned int)(sizeof(g_game_light_keys) / sizeof(g_game_light_keys[0]));

// The values of a light that its line leaves out. They are those of a new light of Unity, at 100 pixels to a unit:
// - white at full alpha and an intensity of 1, in the first blend style and order 0, and the lights add.
// - an outer radius of 100 and an inner radius of 0, all round, with its middle up, a band of 50, and a falloff
//   strength of half.
// - shadows on, at a strength of 0.75, a softness of 0.3, and a falloff of half.
// - no light in empty space, no normal map, and a light 300 pixels over the plane.
// - shadows to the end of the light, away from it, with the whole softness at the sides, none at the back, and the
//   whole strength.
// - black in the shadow. The light in empty space takes the color of the light where its line names no volume color
static const double s_light_defaults[REDDO2D_LIGHT_VALUES] = {
    1.0, 1.0, 0.0, 0.0, 0.0,   0.0, 100.0, 360.0, 360.0, 90.0, 50.0, 0.5,        1.0, 0.75,      0.3,
    0.5, 0.0, 0.0, 0.0, 300.0, 0.0, 0.0,   0.0,   1.0,   0.0,  1.0,  16777215.0, 0.0, 16777215.0};

// The shape of a freeform light with no points. It is a square 100 pixels on a side about the place of the light, as
// the shape of a new freeform light of Unity is
static const embed_i32 s_square[REDDO2D_LIGHT_SQUARE][2] = {{REDDO2D_FIXED(-50), REDDO2D_FIXED(-50)},
                                                            {REDDO2D_FIXED(50), REDDO2D_FIXED(-50)},
                                                            {REDDO2D_FIXED(50), REDDO2D_FIXED(50)},
                                                            {REDDO2D_FIXED(-50), REDDO2D_FIXED(50)}};

unsigned int game_layers_read(StatementWord word, unsigned int *layers)
{
    *layers = 0u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < word.length);)
    {
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = word.text + at, .cap = word.length - at, .byte = ',');
        // the comma, where found, lies inside the word
        const unsigned int end = (comma != NULL) ? (unsigned int)(comma - word.text) : word.length;
        unsigned int layer = 0u;
        answer = statement_code((StatementWord){word.text + at, end - at}, &s_layer_words, &layer);
        const unsigned int bit = 1u << layer;
        answer = ((answer == REDDO2D_READ) && ((*layers & bit) != 0u)) ? REDDO2D_TWICE : answer;
        *layers |= bit;
        at = end + 1u;
    }
    // a comma at the end names an empty layer
    return ((answer == REDDO2D_READ) && (word.text[word.length - 1u] == ',')) ? REDDO2D_UNKNOWN : answer;
}

unsigned int game_rendering_read(StatementWord word, unsigned int *rendering)
{
    *rendering = 0u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < word.length);)
    {
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = word.text + at, .cap = word.length - at, .byte = ',');
        // the comma, where found, lies inside the word
        const unsigned int end = (comma != NULL) ? (unsigned int)(comma - word.text) : word.length;
        unsigned int layer = 0u;
        answer =
            game_whole((StatementWord){word.text + at, end - at}, 0.0, (double)(REDDO2D_RENDERING_LAYERS - 1u), &layer);
        // a layer that the read refuses takes no bit
        const unsigned int bit = (answer == REDDO2D_READ) ? (1u << layer) : 0u;
        answer = ((answer == REDDO2D_READ) && ((*rendering & bit) != 0u)) ? REDDO2D_TWICE : answer;
        *rendering |= bit;
        at = end + 1u;
    }
    // a comma at the end names an empty layer
    return ((answer == REDDO2D_READ) && (word.text[word.length - 1u] == ',')) ? REDDO2D_UNKNOWN : answer;
}

// whether `number` is whole and from -32768 to 32767. The range test comes first and keeps the cast inside its range
static int light_whole(double number)
{
    return (number >= -32768.0) && (number <= 32767.0) && (number == (double)(embed_i32)number);
}

// The values of a light, as the read of its keys put them in `number`, put in 16.16. An alpha, a falloff strength, the
// strength, the softness and the falloff of a shadow, and the shares of a volume are from 0 to 1. The side softness,
// the back softness and the alpha of a shadow are from 0 to 1 too. An intensity, a band, a height and the length of a
// shadow are not below 0. The inner radius is from 0 to the outer, and the inner angle from 0 to the outer, at
// most 360. A blend style is a whole number below REDDO2D_STYLES, and an order is whole.
//
// The bits `given` name the keys that the line gives. A volume color that the line does not give is the color. A
// shadow angle that the line gives sets the truth REDDO2D_LIGHT_SHADOW_AIMED. The answer is REDDO2D_READ, or
// REDDO2D_RANGE
static unsigned int light_values(Reddo2dLight *light, const double *number, unsigned int given)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < REDDO2D_LIGHT_COLOR); at += 1u)
    {
        answer = statement_fixed(number[at], &light->value[at]);
    }
    // a color of 6 hex digits is below 2 to the power 24, and it keeps its bits
    light->value[REDDO2D_LIGHT_COLOR] = (embed_i32)number[REDDO2D_LIGHT_COLOR];
    light->value[REDDO2D_LIGHT_SHADOW_COLOR] = (embed_i32)number[REDDO2D_LIGHT_SHADOW_COLOR];
    const int volume_given = (given & (1u << REDDO2D_LIGHT_VOLUME_COLOR)) != 0u;
    light->value[REDDO2D_LIGHT_VOLUME_COLOR] =
        (embed_i32)number[volume_given ? REDDO2D_LIGHT_VOLUME_COLOR : REDDO2D_LIGHT_COLOR];
    const int aimed = (given & (1u << REDDO2D_LIGHT_SHADOW_ANGLE)) != 0u;
    light->value[REDDO2D_LIGHT_SHADOW_AIMED] = aimed ? REDDO2D_FIXED(1) : 0;
    const unsigned int shares[10] = {
        REDDO2D_LIGHT_ALPHA,           REDDO2D_LIGHT_FALLOFF_STRENGTH,     REDDO2D_LIGHT_SHADOW_STRENGTH,
        REDDO2D_LIGHT_SHADOW_SOFTNESS, REDDO2D_LIGHT_SHADOW_FALLOFF,       REDDO2D_LIGHT_VOLUME,
        REDDO2D_LIGHT_VOLUME_SHADOW,   REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS, REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS,
        REDDO2D_LIGHT_SHADOW_ALPHA};
    int fits = number[REDDO2D_LIGHT_SHADOW_LENGTH] >= 0.0;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        fits = fits && (number[shares[at]] >= 0.0) && (number[shares[at]] <= 1.0);
    }
    const double inner_radius = number[REDDO2D_LIGHT_INNER_RADIUS];
    const double inner_angle = number[REDDO2D_LIGHT_INNER_ANGLE];
    const double style = number[REDDO2D_LIGHT_BLEND_STYLE];
    fits = fits && (number[REDDO2D_LIGHT_INTENSITY] >= 0.0) && (number[REDDO2D_LIGHT_FALLOFF] >= 0.0) &&
           (number[REDDO2D_LIGHT_NORMAL_DISTANCE] >= 0.0);
    fits = fits && (inner_radius >= 0.0) && (inner_radius <= number[REDDO2D_LIGHT_OUTER_RADIUS]);
    fits = fits && (inner_angle >= 0.0) && (inner_angle <= number[REDDO2D_LIGHT_OUTER_ANGLE]) &&
           (number[REDDO2D_LIGHT_OUTER_ANGLE] <= 360.0);
    fits = fits && light_whole(style) && (style >= 0.0) && (style < (double)REDDO2D_STYLES) &&
           light_whole(number[REDDO2D_LIGHT_ORDER]);
    return ((answer == REDDO2D_READ) && !fits) ? REDDO2D_RANGE : answer;
}

// A global light alone in its blend style on each of its layers, as Unity uses one global light there. The answer is
// REDDO2D_READ, or REDDO2D_TWICE where a global light of the game before it shares the blend style and a layer
static unsigned int light_global_alone(const Reddo2dGame *game, const Reddo2dLight *light)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int before = 0u; (light->kind == REDDO2D_LIGHT_GLOBAL) && (before < game->count.lights); before += 1u)
    {
        const Reddo2dLight *const other = &game->lights[before];
        const int shared = (other->kind == REDDO2D_LIGHT_GLOBAL) && ((other->layers & light->layers) != 0u) &&
                           (other->value[REDDO2D_LIGHT_BLEND_STYLE] == light->value[REDDO2D_LIGHT_BLEND_STYLE]);
        answer = shared ? REDDO2D_TWICE : answer;
    }
    return answer;
}

// The keys of the light that name a variable, from the places and lengths `bound` of the read of its keys. A key of a
// global light names no variable, since no instance carries the light. A bound shadow angle aims the shadows as a
// given one does. The answer is REDDO2D_READ, REDDO2D_NUMBER for a global light, REDDO2D_TABLE_FULL past
// REDDO2D_LIGHT_BINDS, or REDDO2D_TEXT_LONG
static unsigned int light_bound_read(const char *text, Reddo2dLight *light, const unsigned int *bound)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < REDDO2D_LIGHT_VALUES); at += 1u)
    {
        const unsigned int length = bound[(2u * at) + 1u];
        if (length == 0u)
        {
            continue;
        }
        if ((light->kind == REDDO2D_LIGHT_GLOBAL) || (light->binds == REDDO2D_LIGHT_BINDS))
        {
            return (light->kind == REDDO2D_LIGHT_GLOBAL) ? REDDO2D_NUMBER : REDDO2D_TABLE_FULL;
        }
        light->bound_key[light->binds] = at;
        answer = statement_name_set(light->bound[light->binds], (StatementWord){text + bound[2u * at], length});
        light->value[REDDO2D_LIGHT_SHADOW_AIMED] =
            (at == REDDO2D_LIGHT_SHADOW_ANGLE) ? REDDO2D_FIXED(1) : light->value[REDDO2D_LIGHT_SHADOW_AIMED];
        light->binds += 1u;
    }
    return answer;
}

unsigned int game_light_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count < 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (game->count.lights == game->room.lights)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dLight *const light = &game->lights[game->count.lights];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = light, .val = 0, .bytes = sizeof(*light));
    unsigned int answer = statement_name_set(light->name, words[1]);
    answer = (answer == REDDO2D_READ) ? statement_code(words[2], &s_kind_words, &light->kind) : answer;
    double number[REDDO2D_LIGHT_VALUES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = s_light_defaults, .bytes = sizeof(number));
    unsigned int given = 0u;
    unsigned int text[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    unsigned int bound[2u * REDDO2D_LIGHT_VALUES] = {0u};
    StatementRecord record = statement_record(STATEMENT_KEYS(g_game_light_keys), number, &given);
    record.text = text;
    record.bound = bound;
    answer = (answer == REDDO2D_READ) ? statement_keys_read(read->text, s_light_tables, words + 3u, count - 3u, &record)
                                      : answer;
    light->layers = REDDO2D_LAYERS_ALL;
    answer = ((answer == REDDO2D_READ) && (text[1] != 0u))
                 ? game_layers_read((StatementWord){read->text + text[0], text[1]}, &light->layers)
                 : answer;
    answer = ((answer == REDDO2D_READ) && (text[3] != 0u))
                 ? statement_name_set(light->sprite, (StatementWord){read->text + text[2], text[3]})
                 : answer;
    answer = ((answer == REDDO2D_READ) && (text[5] != 0u))
                 ? statement_name_set(light->cookie, (StatementWord){read->text + text[4], text[5]})
                 : answer;
    light->rendering = REDDO2D_RENDERING_DEFAULT;
    answer = ((answer == REDDO2D_READ) && (text[7] != 0u))
                 ? game_rendering_read((StatementWord){read->text + text[6], text[7]}, &light->rendering)
                 : answer;
    answer = (answer == REDDO2D_READ) ? light_values(light, number, given) : answer;
    answer = (answer == REDDO2D_READ) ? light_bound_read(read->text, light, bound) : answer;
    answer = (answer == REDDO2D_READ) ? light_global_alone(game, light) : answer;
    light->line = read->line;
    light->at = at;
    game->count.lights += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int game_light_point_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count != 4u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (game->count.light_points == game->room.light_points)
    {
        return REDDO2D_TABLE_FULL;
    }
    double numbers[2] = {0.0, 0.0};
    unsigned int answer = statement_number(words[2], &numbers[0]);
    answer = (answer == REDDO2D_READ) ? statement_number(words[3], &numbers[1]) : answer;
    Reddo2dLightPoint *const point = &game->light_points[game->count.light_points];
    answer = (answer == REDDO2D_READ) ? statement_fixed(numbers[0], &point->x) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(numbers[1], &point->y) : answer;
    point->light = REDDO2D_NONE;
    point->line = read->line;
    point->at = at;
    game->count.light_points += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int game_style_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if ((count < 3u) || (count > 6u))
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int index = 0u;
    unsigned int mode = 0u;
    unsigned int answer = game_whole(words[1], 0.0, (double)(REDDO2D_STYLES - 1u), &index);
    answer = (answer == REDDO2D_READ) ? statement_code(words[2], &s_mode_words, &mode) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((game->styles_given & (1u << index)) != 0u)
    {
        return REDDO2D_TWICE;
    }
    Reddo2dStyle style = {.multiplicative = s_mode_factors[mode][0],
                          .additive = s_mode_factors[mode][1],
                          .channel = REDDO2D_CHANNEL_NONE,
                          .inverted = 0u};
    unsigned int next = 3u;
    if (((next + 1u) < count) && statement_word_is(words[next], "mask"))
    {
        unsigned int channel = 0u;
        answer = statement_code(words[next + 1u], &s_channel_words, &channel);
        style.channel = channel + 1u;
        next += 2u;
    }
    if ((answer == REDDO2D_READ) && (next < count) && (style.channel != REDDO2D_CHANNEL_NONE) &&
        statement_word_is(words[next], "inverted"))
    {
        style.inverted = 1u;
        next += 1u;
    }
    answer = ((answer == REDDO2D_READ) && (next != count)) ? REDDO2D_UNKNOWN : answer;
    if (answer == REDDO2D_READ)
    {
        game->style[index] = style;
        game->styles_given |= 1u << index;
        game->head[index] = (Reddo2dHeadPlace){.line = read->line, .at = at};
    }
    return answer;
}

// 1 where the kind `kind` of a light takes points: a freeform light or a mesh light
static int light_pointed(unsigned int kind)
{
    return (kind == REDDO2D_LIGHT_FREEFORM) || (kind == REDDO2D_LIGHT_MESH);
}

// The light of the point `point` found. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a light that takes no points
static unsigned int light_point_found(Reddo2dGame *game, const char *text, unsigned int length,
                                      Reddo2dLightPoint *point)
{
    unsigned int index = 0u;
    const unsigned int answer = game_line_named(game, text, length, point->at, REDDO2D_GAME_LIGHT, &index);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    point->light = index;
    return light_pointed(game->lights[index].kind) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// the order of two light points by the place of their light, then by the place of their line in the text
static int light_point_order(const void *left, const void *right)
{
    const Reddo2dLightPoint *const one = (const Reddo2dLightPoint *)left;
    const Reddo2dLightPoint *const other = (const Reddo2dLightPoint *)right;
    const int same = one->light == other->light;
    const int before = (one->light < other->light) || (same && (one->at < other->at));
    const int after = (one->light > other->light) || (same && (one->at > other->at));
    return before ? -1 : (after ? 1 : 0);
}

// The shape, the sprite and the cookie of the light `index` checked. A freeform light with no points takes the square
// of Unity, after the points of the lines, and one with 1 or 2 points is a refusal. The points of a mesh light are
// whole triangles, one at least. A sprite light names a sprite of an atlas, and no other light names one. A cookie
// names a sprite of an atlas, and only a spot, a freeform or a mesh light has one. The answer is REDDO2D_READ, or a
// refusal
static unsigned int light_checked(Reddo2dGame *game, unsigned int index)
{
    Reddo2dLight *const light = &game->lights[index];
    if ((light->kind == REDDO2D_LIGHT_FREEFORM) && (light->points == 0u))
    {
        // the count of the game keeps room for the square of each light
        light->point_first = game->count.light_points;
        for (unsigned int at = 0u; at < REDDO2D_LIGHT_SQUARE; at += 1u)
        {
            game->light_points[game->count.light_points] =
                (Reddo2dLightPoint){index, s_square[at][0], s_square[at][1], light->line, 0u};
            game->count.light_points += 1u;
        }
        light->points = REDDO2D_LIGHT_SQUARE;
    }
    if (light_pointed(light->kind) && (light->points < 3u))
    {
        return REDDO2D_RANGE;
    }
    if ((light->kind == REDDO2D_LIGHT_MESH) && ((light->points % 3u) != 0u))
    {
        return REDDO2D_RANGE;
    }
    const int sprited = light->sprite[0] != '\0';
    if ((light->kind == REDDO2D_LIGHT_SPRITE) != sprited)
    {
        return sprited ? REDDO2D_UNKNOWN : REDDO2D_NAME_UNKNOWN;
    }
    const unsigned int answer = game_sprite_found(game, light->sprite);
    if ((answer != REDDO2D_READ) || (light->cookie[0] == '\0'))
    {
        return answer;
    }
    const int cookied = (light->kind == REDDO2D_LIGHT_SPOT) || light_pointed(light->kind);
    return cookied ? game_sprite_found(game, light->cookie) : REDDO2D_UNKNOWN;
}

unsigned int game_lights_resolved(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                  unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.light_points); at += 1u)
    {
        *line_out = game->light_points[at].line;
        answer = light_point_found(game, text, length, &game->light_points[at]);
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (statement_sorted(game->light_points, game->count.light_points, sizeof(Reddo2dLightPoint), light_point_order,
                         owner) == REDDO2D_NONE)
    {
        *line_out = 0u;
        return REDDO2D_NO_CELL;
    }
    // The walk goes from the last point to the first. Thus the first point of each light is the last that it puts
    for (unsigned int at = game->count.light_points; at > 0u; at -= 1u)
    {
        Reddo2dLight *const light = &game->lights[game->light_points[at - 1u].light];
        light->point_first = at - 1u;
        light->points += 1u;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.lights); at += 1u)
    {
        *line_out = game->lights[at].line;
        answer = light_checked(game, at);
    }
    return answer;
}
