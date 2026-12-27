// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tilemap.c: the tilemaps of a game, each with the keys of a Tilemap and its Tilemap Renderer of Unity
// (game_format.md). A `tilemap` names a map of the game and a layer of its tiles. The walk reads its keys, and the
// record keeps the place of its line. After the sort of the names, that line reads again for the map that it names. The
// make of a scene finds the layer, as the game does not hold the maps
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// The tables of words of the keys of a tilemap. First come the sort orders, in the order of REDDO2D_SORT_*. Then come
// the materials, in the order of REDDO2D_MATERIAL_*, and the bounds, in the order of REDDO2D_CHUNK_CULLING_*
static const char *const s_orders[] = {"bottom_left", "bottom_right", "top_left", "top_right"};
static const char *const s_materials[] = {"lit", "unlit"};
static const char *const s_bounds[] = {"auto", "manual"};
static const StatementWords s_tilemap_tables[3] = {
    {s_orders, (unsigned int)(EMBED_SIZEOF(s_orders) / EMBED_SIZEOF(s_orders[0]))},
    {s_materials, (unsigned int)(EMBED_SIZEOF(s_materials) / EMBED_SIZEOF(s_materials[0]))},
    {s_bounds, (unsigned int)(EMBED_SIZEOF(s_bounds) / EMBED_SIZEOF(s_bounds[0]))}};

// The keys of a tilemap. The rendering layers are a text, and each other key is a value of REDDO2D_TILEMAP_*
static const StatementKey s_tilemap_keys[] = {
    {"animation_frame_rate", REDDO2D_TILEMAP_ANIMATION_FRAME_RATE, STATEMENT_NUMBER, 0u},
    {"tile_anchor_x", REDDO2D_TILEMAP_TILE_ANCHOR_X, STATEMENT_NUMBER, 0u},
    {"tile_anchor_y", REDDO2D_TILEMAP_TILE_ANCHOR_Y, STATEMENT_NUMBER, 0u},
    {"sort_order", REDDO2D_TILEMAP_SORT_ORDER, STATEMENT_WORD, 0u},
    {"material", REDDO2D_TILEMAP_MATERIAL, STATEMENT_WORD, 1u},
    {"rendering_layers", 0u, STATEMENT_TEXT, 0u},
    {"detect_chunk_culling_bounds", REDDO2D_TILEMAP_DETECT_CHUNK_CULLING_BOUNDS, STATEMENT_WORD, 2u},
    {"chunk_culling_bounds_x", REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_X, STATEMENT_NUMBER, 0u},
    {"chunk_culling_bounds_y", REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_Y, STATEMENT_NUMBER, 0u},
};

const StatementKey *game_tilemap_keys(unsigned int *count)
{
    *count = (unsigned int)(EMBED_SIZEOF(s_tilemap_keys) / EMBED_SIZEOF(s_tilemap_keys[0]));
    return s_tilemap_keys;
}

// The values of a tilemap that its line leaves out. The animations play at the rate of the map file, and each tile
// stands at the middle of its cell. The order is that of a layer of Tiled, the material is lit, and the scene finds the
// bounds
static const double s_tilemap_defaults[REDDO2D_TILEMAP_VALUES] = {
    1.0, 0.5, 0.5, (double)REDDO2D_SORT_TOP_LEFT, (double)REDDO2D_MATERIAL_LIT, (double)REDDO2D_CHUNK_CULLING_AUTO,
    0.0, 0.0};

unsigned int game_tilemap_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at)
{
    Reddo2dGame *const game = read->game;
    if (count < 3u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if (game->count.tilemaps == game->room.tilemaps)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dTilemap *const tilemap = &game->tilemaps[game->count.tilemaps];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tilemap, .val = 0, .bytes = EMBED_SIZEOF(*tilemap));
    unsigned int answer = statement_name_set(tilemap->layer, words[2]);
    double number[REDDO2D_TILEMAP_VALUES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = s_tilemap_defaults, .bytes = EMBED_SIZEOF(number));
    unsigned int text[2] = {0u, 0u};
    StatementRecord record = statement_record(STATEMENT_KEYS(s_tilemap_keys), number, &tilemap->given);
    record.text = text;
    answer = (answer == REDDO2D_READ)
                 ? statement_keys_read(read->text, s_tilemap_tables, words + 3u, count - 3u, &record)
                 : answer;
    tilemap->rendering = REDDO2D_RENDERING_DEFAULT;
    answer = ((answer == REDDO2D_READ) && (text[1] != 0u))
                 ? game_rendering_read((StatementWord){read->text + text[0], text[1]}, &tilemap->rendering)
                 : answer;
    const int below = (number[REDDO2D_TILEMAP_ANIMATION_FRAME_RATE] < 0.0) ||
                      (number[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_X] < 0.0) ||
                      (number[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_Y] < 0.0);
    answer = ((answer == REDDO2D_READ) && below) ? REDDO2D_RANGE : answer;
    for (unsigned int value = 0u; (answer == REDDO2D_READ) && (value < REDDO2D_TILEMAP_VALUES); value += 1u)
    {
        answer = statement_fixed(number[value], &tilemap->value[value]);
    }
    tilemap->map = REDDO2D_NONE;
    tilemap->line = read->line;
    tilemap->at = at;
    game->count.tilemaps += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int game_tilemaps_resolved(Reddo2dGame *game, const char *text, unsigned int length, unsigned int *line_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.tilemaps); at += 1u)
    {
        Reddo2dTilemap *const tilemap = &game->tilemaps[at];
        *line_out = tilemap->line;
        answer = game_line_named(game, text, length, tilemap->at, REDDO2D_GAME_MAP, &tilemap->map);
    }
    return answer;
}
