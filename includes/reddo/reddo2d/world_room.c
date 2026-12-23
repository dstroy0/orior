// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_room.c: the rooms of a world, each a map of its game. The begin checks each map once, and so the entry to a
// room cannot fail. An entry takes the size that the grid of the map gives, and the solid tiles of the map. It takes
// the bit in the map of the flag of each tile rule. Then each object of the map whose type names an object of the game
// comes, with its create event
#include "cellularum_laboro/cellularum_laboro.h"
#include "map_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

// the most pixels across or down of a room in 16.16
#define WORLD_ROOM_MOST ((embed_i64)32767 << REDDO2D_FIXED_SHIFT)

// the object of the game that the type of `object` names, REDDO2D_NONE where the type is empty or names no object
static unsigned int room_object(const Reddo2dGame *game, const Reddo2dMapObject *object)
{
    if (object->type[0] == '\0')
    {
        return REDDO2D_NONE;
    }
    const unsigned int place = EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = game, .name = object->type);
    return ((place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_OBJECT)) ? REDDO2D_GAME_INDEX(place)
                                                                                          : REDDO2D_NONE;
}

unsigned int world_rooms_checked(const Reddo2dGame *game, const Reddo2dMap *const *maps, unsigned int *line_out)
{
    for (unsigned int room = 0u; room < game->count.maps; room += 1u)
    {
        const Reddo2dMap *const map = maps[room];
        Reddo2dGridForm form;
        EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
        if ((form.width > WORLD_ROOM_MOST) || (form.height > WORLD_ROOM_MOST))
        {
            return REDDO2D_RANGE;
        }
        for (unsigned int at = 0u; at < map->objects_count; at += 1u)
        {
            const Reddo2dMapObject *const object = &map->objects[at];
            if ((object->type[0] != '\0') && (room_object(game, object) == REDDO2D_NONE))
            {
                *line_out = object->line;
                return REDDO2D_NAME_UNKNOWN;
            }
        }
    }
    return REDDO2D_READ;
}

// The places and the speeds of the layers of the room of `map` at 0, and the layer that each action of a layer
// names. An action whose layer the map does not hold names none, and moves nothing in the room
static void room_layers_begun(Reddo2dWorld *world, const Reddo2dMap *map)
{
    const Reddo2dGame *const game = world->game;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_x, .val = 0, .bytes = sizeof(world->layer_x));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_y, .val = 0, .bytes = sizeof(world->layer_y));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_xprevious, .val = 0, .bytes = sizeof(world->layer_xprevious));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_yprevious, .val = 0, .bytes = sizeof(world->layer_yprevious));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_hspeed, .val = 0, .bytes = sizeof(world->layer_hspeed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->layer_vspeed, .val = 0, .bytes = sizeof(world->layer_vspeed));
    for (unsigned int rule = 0u; rule < game->count.rules; rule += 1u)
    {
        const Reddo2dAction *const action = &game->rules[rule].action;
        const int layer = (action->verb == REDDO2D_VERB_LAYER_SET) || (action->verb == REDDO2D_VERB_LAYER_ADD);
        world->rule_layer[rule] = REDDO2D_NONE;
        for (unsigned int at = 0u; layer && (at < map->layers_count); at += 1u)
        {
            const int named = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = map->layers[at].name, .other = action->name,
                                         .cap = REDDO2D_CHAIN_BYTES);
            world->rule_layer[rule] =
                (named && (world->rule_layer[rule] == REDDO2D_NONE)) ? at : world->rule_layer[rule];
        }
    }
}

void world_room_entered(Reddo2dWorld *world, unsigned int room)
{
    const Reddo2dGame *const game = world->game;
    const Reddo2dMap *const map = world->maps[room];
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    world->room = room;
    world->room_next = REDDO2D_NONE;
    world->tiles = &map->tiles;
    // a room of 32767 pixels at most, as the begin checks
    world->room_width = (embed_i32)form.width;
    world->room_height = (embed_i32)form.height;
    room_layers_begun(world, map);
    for (unsigned int rule = 0u; rule < game->count.rules; rule += 1u)
    {
        world->rule_flag[rule] =
            (game->rules[rule].event == REDDO2D_EVENT_TILE)
                ? EMBED_CALL(reddo2d_map.flag, Reddo2dMapCfg, .map_read = map, .name = game->rules[rule].key)
                : REDDO2D_NONE;
    }
    for (unsigned int at = 0u; at < map->objects_count; at += 1u)
    {
        const Reddo2dMapObject *const object = &map->objects[at];
        const unsigned int made = room_object(game, object);
        if (made != REDDO2D_NONE)
        {
            (void)EMBED_CALL(reddo2d_world_created, Reddo2dWorldCfg, .world = world, .object = made, .x = object->x,
                             .y = object->y);
        }
    }
}

void world_room_left(Reddo2dWorld *world)
{
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        world->flags[row] &= ~REDDO2D_ALIVE;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->number, .val = 0, .bytes = sizeof(world->number));
    world_compacted(world);
}
