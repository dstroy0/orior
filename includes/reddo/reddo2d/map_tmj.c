// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_tmj.c: the read of TMJ and TSJ. The walk goes through the members `tilesets` and `layers` of the map in the order
// of the file. A layer of the type `group` holds its own `layers`, and the walk goes into them with what the group
// gives. The depth of a group is the depth of its JSON, which the parse holds to CFG_JSON_DEPTH. The data of a layer
// of tiles is a list of gids or a text of base64
#include "map_internal.h"

// the member `name` of the object `node`, 0 where the object has no such member
static unsigned int tmj_member(const MapSource *source, unsigned int node, const char *name)
{
    return cfg_json_member(source->text, source->tokens, node, name);
}

// the count of the elements of the member `name` of `node` where it is an array, else 0
static unsigned int tmj_count(const char *text, const CfgJsonToken *tokens, unsigned int node, const char *name)
{
    const unsigned int member = cfg_json_member(text, tokens, node, name);
    return ((member != 0u) && (tokens[member].type == CFG_JSON_ARRAY)) ? tokens[member].count : 0u;
}

// The counts of the tiles of the tileset `node` added to `tiles`: the properties, the animations that have a frame, and
// the frames
static void tmj_tiles_counted(const char *text, const CfgJsonToken *tokens, unsigned int node, MapTileCounts *tiles)
{
    const unsigned int count = tmj_count(text, tokens, node, "tiles");
    unsigned int tile = cfg_json_member(text, tokens, node, "tiles") + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int frames = tmj_count(text, tokens, tile, "animation");
        tiles->flags += tmj_count(text, tokens, tile, "properties");
        tiles->animations += (frames != 0u) ? 1u : 0u;
        tiles->frames += frames;
        tile = tokens[tile].next;
    }
}

// The counts of the layers of the array `layers` into `counts`, and of the layers of each group inside them
static void tmj_layers_counted(const char *text, const CfgJsonToken *tokens, unsigned int layers, MapCounts *counts)
{
    unsigned int layer = layers + 1u;
    for (unsigned int at = 0u; (layers != 0u) && (tokens[layers].type == CFG_JSON_ARRAY) && (at < tokens[layers].count);
         at += 1u)
    {
        const unsigned int type = cfg_json_member(text, tokens, layer, "type");
        const int group = (type != 0u) && cfg_json_names(text, &tokens[type], "group");
        const int tiles = (type != 0u) && cfg_json_names(text, &tokens[type], "tilelayer");
        counts->layers += group ? 0u : 1u;
        counts->tile_layers += tiles ? 1u : 0u;
        counts->objects += tmj_count(text, tokens, layer, "objects");
        if (group)
        {
            tmj_layers_counted(text, tokens, cfg_json_member(text, tokens, layer, "layers"), counts);
        }
        layer = tokens[layer].next;
    }
}

unsigned int map_tmj_counted(const char *text, const CfgJsonToken *tokens, MapCounts *counts)
{
    *counts = (MapCounts){0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u}};
    if (tokens[0].type != CFG_JSON_OBJECT)
    {
        return REDDO2D_MARKUP;
    }
    tmj_layers_counted(text, tokens, cfg_json_member(text, tokens, 0u, "layers"), counts);
    const unsigned int tilesets = cfg_json_member(text, tokens, 0u, "tilesets");
    counts->tilesets = tmj_count(text, tokens, 0u, "tilesets");
    unsigned int tileset = tilesets + 1u;
    for (unsigned int at = 0u; at < counts->tilesets; at += 1u)
    {
        tmj_tiles_counted(text, tokens, tileset, &counts->tiles);
        tileset = tokens[tileset].next;
    }
    return REDDO2D_READ;
}

// The flags and the animation of the tile `node` put next in `tileset`. The answer is REDDO2D_READ, or a refusal. It is
// REDDO2D_RANGE for a tile past those of the tileset that has any of them
static unsigned int tmj_tile_read(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    const CfgJsonToken *const tokens = read->source->tokens;
    const unsigned int listed = tmj_count(read->source->text, tokens, node, "properties");
    const unsigned int frames = tmj_count(read->source->text, tokens, node, "animation");
    unsigned int id = 0u;
    read->node = node;
    unsigned int answer = map_whole(map_word(read->source, node, "id"), (double)REDDO2D_MAP_GID, &id);
    answer = ((answer == REDDO2D_READ) && ((listed != 0u) || (frames != 0u)) && (id >= tileset->tiles)) ? REDDO2D_RANGE
                                                                                                        : answer;
    unsigned int property = tmj_member(read->source, node, "properties") + 1u;
    for (unsigned int place = 0u; (answer == REDDO2D_READ) && (place < listed); place += 1u)
    {
        unsigned int kept = 0u;
        answer = map_flag_filled(read, property, id, &tileset->flags[tileset->flags_count], &kept);
        tileset->flags_count += kept;
        property = tokens[property].next;
    }
    if ((answer != REDDO2D_READ) || (frames == 0u))
    {
        return answer;
    }
    tileset->animations[tileset->animations_count] = (Reddo2dMapAnimation){id, tileset->frames_count, 0u, 0u};
    tileset->animations_count += 1u;
    unsigned int frame = tmj_member(read->source, node, "animation") + 1u;
    for (unsigned int place = 0u; (answer == REDDO2D_READ) && (place < frames); place += 1u)
    {
        answer = map_frame_filled(read, frame, tileset);
        frame = tokens[frame].next;
    }
    return answer;
}

// The image, the offset, the flags and the animations of the tileset `node` into `tileset`, each in the tables that
// `tileset` has. The answer is REDDO2D_READ, or a refusal
static unsigned int tmj_tileset_read(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    static const char *const names[3] = {"image", "imagewidth", "imageheight"};
    const CfgJsonToken *const tokens = read->source->tokens;
    const unsigned int tiles = tmj_member(read->source, node, "tiles");
    const unsigned int count = tmj_count(read->source->text, tokens, node, "tiles");
    const unsigned int offset = tmj_member(read->source, node, "tileoffset");
    unsigned int answer = map_image_filled(read, node, names, tileset);
    answer = ((answer == REDDO2D_READ) && (offset != 0u)) ? map_offset_filled(read, offset, tileset) : answer;
    unsigned int tile = tiles + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        answer = tmj_tile_read(read, tile, tileset);
        tile = tokens[tile].next;
    }
    return answer;
}

// The data of the layer of tiles `node`: a list of gids, or a text with its encoding and its compression. The
// answer is as for the read
static unsigned int tmj_data_read(MapRead *read, unsigned int node)
{
    const MapSource *const source = read->source;
    Reddo2dMap *const map = read->map;
    const Reddo2dMapLayer *const layer = &map->layers[map->layers_count - 1u];
    const unsigned int data = tmj_member(source, node, "data");
    read->node = node;
    if ((data != 0u) && (source->tokens[data].type == CFG_JSON_STRING))
    {
        return map_data_read(read, map_word(source, node, "data"), map_word(source, node, "encoding"),
                             map_word(source, node, "compression"));
    }
    if ((data == 0u) || (source->tokens[data].type != CFG_JSON_ARRAY))
    {
        return REDDO2D_UNKNOWN;
    }
    if (source->tokens[data].count != layer->count)
    {
        return REDDO2D_RANGE;
    }
    unsigned int gid = data + 1u;
    for (unsigned int place = 0u; place < layer->count; place += 1u)
    {
        unsigned long long value = 0ULL;
        if (!cfg_json_unsigned(source->text, &source->tokens[gid], &value) || (value > 0xffffffffULL))
        {
            return REDDO2D_NUMBER;
        }
        // a value inside 32 bits
        map->gids[layer->first + place] = (embed_u32)value;
        gid = source->tokens[gid].next;
    }
    return REDDO2D_READ;
}

// The layers of the array `layers` inside `group`, each put next in the map, and the layers of each group inside
// them. The answer is as for the read
static unsigned int tmj_layers_read(MapRead *read, unsigned int layers, const MapGroup *group)
{
    const MapSource *const source = read->source;
    const unsigned int count =
        ((layers != 0u) && (source->tokens[layers].type == CFG_JSON_ARRAY)) ? source->tokens[layers].count : 0u;
    unsigned int answer = REDDO2D_READ;
    unsigned int layer = layers + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const StatementWord type = map_word(source, layer, "type");
        read->node = layer;
        if (statement_word_is(type, "group"))
        {
            MapGroup inner;
            answer = map_group_filled(read, layer, group, &inner);
            answer =
                (answer == REDDO2D_READ) ? tmj_layers_read(read, tmj_member(source, layer, "layers"), &inner) : answer;
        }
        else if (statement_word_is(type, "tilelayer"))
        {
            answer = map_layer_put(read, layer, REDDO2D_MAP_TILE_LAYER, group);
            answer = (answer == REDDO2D_READ) ? tmj_data_read(read, layer) : answer;
        }
        else if (statement_word_is(type, "objectgroup") || statement_word_is(type, "imagelayer"))
        {
            const int objects = statement_word_is(type, "objectgroup");
            answer = map_layer_put(read, layer, objects ? REDDO2D_MAP_OBJECT_LAYER : REDDO2D_MAP_IMAGE_LAYER, group);
            const unsigned int list = tmj_member(source, layer, "objects");
            const unsigned int listed = objects ? tmj_count(source->text, source->tokens, layer, "objects") : 0u;
            unsigned int object = list + 1u;
            for (unsigned int place = 0u; (answer == REDDO2D_READ) && (place < listed); place += 1u)
            {
                answer = map_object_put(read, object);
                object = source->tokens[object].next;
            }
        }
        else
        {
            answer = REDDO2D_UNKNOWN;
        }
        layer = source->tokens[layer].next;
    }
    return answer;
}

unsigned int map_tmj_read(MapRead *read)
{
    const MapSource *const source = read->source;
    Reddo2dMap *const map = read->map;
    const unsigned int tilesets = tmj_member(source, 0u, "tilesets");
    const unsigned int count = tmj_count(source->text, source->tokens, 0u, "tilesets");
    unsigned int answer = REDDO2D_READ;
    unsigned int node = tilesets + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        Reddo2dMapTileset *const tileset = &map->tilesets[map->tilesets_count];
        map->tilesets_count += 1u;
        map_tiles_begun(map, tileset);
        answer = map_tileset_filled(read, node, tileset);
        answer = (answer == REDDO2D_READ)
                     ? map_whole(map_word(source, node, "firstgid"), (double)REDDO2D_MAP_GID, &tileset->first_gid)
                     : answer;
        answer = (answer == REDDO2D_READ) ? map_text(source, node, "source", tileset->source, REDDO2D_MAP_PATH_BYTES)
                                          : answer;
        answer = (answer == REDDO2D_READ) ? tmj_tileset_read(read, node, tileset) : answer;
        tileset->read = (tileset->source[0] == '\0') ? 1u : 0u;
        map_tiles_ended(map, tileset);
        node = source->tokens[node].next;
    }
    const MapGroup top = {0.0, 0.0, 1.0, 1.0, 1.0, 1u, MAP_TINT_NONE};
    return (answer == REDDO2D_READ) ? tmj_layers_read(read, tmj_member(source, 0u, "layers"), &top) : answer;
}

unsigned int map_tsj_counted(const char *text, const CfgJsonToken *tokens, MapTileCounts *tiles)
{
    if (tokens[0].type != CFG_JSON_OBJECT)
    {
        return REDDO2D_MARKUP;
    }
    *tiles = (MapTileCounts){0u, 0u, 0u};
    tmj_tiles_counted(text, tokens, 0u, tiles);
    return REDDO2D_READ;
}

unsigned int map_tsj_read(MapRead *read, Reddo2dMapTileset *tileset)
{
    const unsigned int answer = map_tileset_filled(read, 0u, tileset);
    return (answer == REDDO2D_READ) ? tmj_tileset_read(read, 0u, tileset) : answer;
}

// The layer that `left` counts down to in the array `layers` and the groups inside it. Each layer that passes takes one
// from `left`. The answer is its node, or REDDO2D_NONE where the array ends first. The array that holds the layer goes
// into `parent_out`
static unsigned int tmj_layer_found(const MapSource *source, unsigned int layers, unsigned int *left,
                                    unsigned int *parent_out)
{
    const unsigned int count =
        ((layers != 0u) && (source->tokens[layers].type == CFG_JSON_ARRAY)) ? source->tokens[layers].count : 0u;
    unsigned int layer = layers + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const StatementWord type = map_word(source, layer, "type");
        const unsigned int inner = statement_word_is(type, "group")
                                       ? tmj_layer_found(source, tmj_member(source, layer, "layers"), left, parent_out)
                                       : REDDO2D_NONE;
        if (inner != REDDO2D_NONE)
        {
            return inner;
        }
        const int kept = statement_word_is(type, "tilelayer") || statement_word_is(type, "objectgroup") ||
                         statement_word_is(type, "imagelayer");
        if (kept && (*left == 0u))
        {
            *parent_out = layers;
            return layer;
        }
        *left -= kept ? 1u : 0u;
        layer = source->tokens[layer].next;
    }
    return REDDO2D_NONE;
}

unsigned int map_tmj_layer_node(const MapSource *source, unsigned int layer, unsigned int *parent_out)
{
    unsigned int left = layer;
    return tmj_layer_found(source, tmj_member(source, 0u, "layers"), &left, parent_out);
}
