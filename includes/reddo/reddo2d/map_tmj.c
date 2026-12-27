// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_tmj.c: the read of TMJ and TSJ. The walk goes through the members `tilesets` and `layers` of the map in the order
// of the file. A layer of the type `group` holds its own `layers`, and the walk goes into them with what the group
// gives. Each group that is open has a record in one table, and no call calls itself. Thus a group can lie at any
// depth. The data of a layer of tiles is a list of gids or a text of base64
#include "map_internal.h"

// A group in the walk of the layers. It holds the group that holds it, REDDO2D_NONE for the top. Then it holds the
// array of its layers, its next layer, and the count of the layers from there on. Last is what it gives its layers
typedef struct
{
    unsigned int parent;
    unsigned int layers;
    unsigned int layer;
    unsigned int left;
    MapGroup given;
} MapGroupOpen;

// The walk of the layers of a map: the source, the table of its groups and their count, and the group that is open. The
// first group is the map itself. The table is one cell of the temporary tier, which the walk takes when it begins
typedef struct
{
    const MapSource *source;
    MapGroupOpen *groups;
    unsigned int count;
    unsigned int open;
} TmjWalk;

// what the map gives the layers that no group holds
static const MapGroup s_top = {0.0, 0.0, 1.0, 1.0, 1.0, 1u, MAP_TINT_NONE};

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

// The `layers` of the object `node` put last in the groups of the walk, and open, with what `given` gives them. An
// object with no such array holds no layer, and the walk goes on past it
static void tmj_group_opened(TmjWalk *walk, unsigned int node, const MapGroup *given)
{
    const CfgJsonToken *const tokens = walk->source->tokens;
    const unsigned int layers = tmj_member(walk->source, node, "layers");
    if ((layers == 0u) || (tokens[layers].type != CFG_JSON_ARRAY))
    {
        return;
    }
    walk->groups[walk->count] = (MapGroupOpen){
        .parent = walk->open, .layers = layers, .layer = layers + 1u, .left = tokens[layers].count, .given = *given};
    walk->open = walk->count;
    walk->count += 1u;
}

// The walk of the layers of the map of `source` begun, with the layers of the map open. Its table has room for each
// member `layers` that is an array. The answer is REDDO2D_READ, or REDDO2D_NO_CELL with no table
static unsigned int tmj_walk_begun(TmjWalk *walk, const MapSource *source, const CellOwner *owner)
{
    const CfgJsonToken *const tokens = source->tokens;
    // the first token spans the file, and thus the token after it is the count of the tokens
    const unsigned int last = tokens[0].next;
    unsigned long long groups = 1ULL;
    for (unsigned int token = 1u; (token + 1u) < last; token += 1u)
    {
        groups +=
            ((tokens[token + 1u].type == CFG_JSON_ARRAY) && cfg_json_names(source->text, &tokens[token], "layers"))
                ? 1ULL
                : 0ULL;
    }
    *walk = (TmjWalk){.source = source, .count = 0u, .open = REDDO2D_NONE};
    // the groups are fewer than the tokens, whose cell fits a size
    walk->groups =
        (MapGroupOpen *)g_platform_guard->temporary_buf_alloc((embed_word)(groups * EMBED_SIZEOF(MapGroupOpen)), owner);
    if (walk->groups == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    tmj_group_opened(walk, 0u, &s_top);
    return REDDO2D_READ;
}

// The next layer of the walk, REDDO2D_NONE past the last one. The group that is open then holds that layer. A group is
// a layer here too, and the caller opens it to go into it
static unsigned int tmj_layer_next(TmjWalk *walk)
{
    while ((walk->open != REDDO2D_NONE) && (walk->groups[walk->open].left == 0u))
    {
        walk->open = walk->groups[walk->open].parent;
    }
    if (walk->open == REDDO2D_NONE)
    {
        return REDDO2D_NONE;
    }
    MapGroupOpen *const group = &walk->groups[walk->open];
    const unsigned int layer = group->layer;
    group->layer = walk->source->tokens[layer].next;
    group->left -= 1u;
    return layer;
}

unsigned int map_tmj_counted(const MapSource *source, const CellOwner *owner, MapCounts *counts)
{
    const char *const text = source->text;
    const CfgJsonToken *const tokens = source->tokens;
    *counts = (MapCounts){0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u}};
    if (tokens[0].type != CFG_JSON_OBJECT)
    {
        return REDDO2D_MARKUP;
    }
    TmjWalk walk;
    const unsigned int answer = tmj_walk_begun(&walk, source, owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    for (unsigned int layer = tmj_layer_next(&walk); layer != REDDO2D_NONE; layer = tmj_layer_next(&walk))
    {
        const StatementWord type = map_word(source, layer, "type");
        const int group = statement_word_is(type, "group");
        counts->layers += group ? 0u : 1u;
        counts->tile_layers += statement_word_is(type, "tilelayer") ? 1u : 0u;
        counts->objects += tmj_count(text, tokens, layer, "objects");
        if (group)
        {
            tmj_group_opened(&walk, layer, &s_top);
        }
    }
    g_platform_guard->buf_release(walk.groups, owner);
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
        const CfgJsonToken *const token = &source->tokens[gid];
        // a token of a map file lies inside its text, whose length is an unsigned int
        const StatementWord word = {source->text + token->start, (unsigned int)(token->end - token->start)};
        const unsigned int answer = (token->type == CFG_JSON_NUMBER)
                                        ? map_whole(word, MAP_GID_TOP, &map->gids[layer->first + place])
                                        : REDDO2D_NUMBER;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        gid = token->next;
    }
    return REDDO2D_READ;
}

// The layer `layer` of tiles, of objects or of an image inside `group` put next in the map, with its data or its
// objects. The answer is as for the read, and REDDO2D_UNKNOWN for a layer of another type
static unsigned int tmj_layer_read(MapRead *read, unsigned int layer, const MapGroup *group)
{
    const MapSource *const source = read->source;
    const StatementWord type = map_word(source, layer, "type");
    const int objects = statement_word_is(type, "objectgroup");
    if (statement_word_is(type, "tilelayer"))
    {
        const unsigned int put = map_layer_put(read, layer, REDDO2D_MAP_TILE_LAYER, group);
        return (put == REDDO2D_READ) ? tmj_data_read(read, layer) : put;
    }
    if (!objects && !statement_word_is(type, "imagelayer"))
    {
        return REDDO2D_UNKNOWN;
    }
    unsigned int answer =
        map_layer_put(read, layer, objects ? REDDO2D_MAP_OBJECT_LAYER : REDDO2D_MAP_IMAGE_LAYER, group);
    const unsigned int listed = objects ? tmj_count(source->text, source->tokens, layer, "objects") : 0u;
    unsigned int object = tmj_member(source, layer, "objects") + 1u;
    for (unsigned int place = 0u; (answer == REDDO2D_READ) && (place < listed); place += 1u)
    {
        answer = map_object_put(read, object);
        object = source->tokens[object].next;
    }
    return answer;
}

// The layers of the map put next in it, in the order of the file. The layers of a group come in the place of the group.
// The answer is as for the read
static unsigned int tmj_layers_read(MapRead *read)
{
    TmjWalk walk;
    unsigned int answer = tmj_walk_begun(&walk, read->source, read->owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    unsigned int layer = tmj_layer_next(&walk);
    while ((answer == REDDO2D_READ) && (layer != REDDO2D_NONE))
    {
        const MapGroup *const outer = &walk.groups[walk.open].given;
        read->node = layer;
        if (statement_word_is(map_word(read->source, layer, "type"), "group"))
        {
            MapGroup inner;
            answer = map_group_filled(read, layer, outer, &inner);
            tmj_group_opened(&walk, layer, &inner);
        }
        else
        {
            answer = tmj_layer_read(read, layer, outer);
        }
        layer = tmj_layer_next(&walk);
    }
    g_platform_guard->buf_release(walk.groups, read->owner);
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
    return (answer == REDDO2D_READ) ? tmj_layers_read(read) : answer;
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

unsigned int map_tmj_layer_node(const MapSource *source, unsigned int layer, const CellOwner *owner,
                                unsigned int *node_out, unsigned int *parent_out)
{
    TmjWalk walk;
    *node_out = REDDO2D_NONE;
    const unsigned int answer = tmj_walk_begun(&walk, source, owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    unsigned int left = layer;
    unsigned int node = tmj_layer_next(&walk);
    while ((node != REDDO2D_NONE) && (*node_out == REDDO2D_NONE))
    {
        const StatementWord type = map_word(source, node, "type");
        const int kept = statement_word_is(type, "tilelayer") || statement_word_is(type, "objectgroup") ||
                         statement_word_is(type, "imagelayer");
        if (kept && (left == 0u))
        {
            *node_out = node;
            *parent_out = walk.groups[walk.open].layers;
        }
        left -= (kept && (left != 0u)) ? 1u : 0u;
        if (statement_word_is(type, "group"))
        {
            tmj_group_opened(&walk, node, &s_top);
        }
        node = tmj_layer_next(&walk);
    }
    g_platform_guard->buf_release(walk.groups, owner);
    return REDDO2D_READ;
}
