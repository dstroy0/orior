// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_tmx.c: the read of TMX and TSX. The walk goes through the elements of the map in the order of the file. It goes
// into a group, and it passes over the rest of an element that it reads or that the map does not use. A tileset, a
// layer, an object layer and an image layer each read their own elements. A group gives each layer inside it what it
// holds, from each group that holds the layer
#include "map_internal.h"

// whether the node `node` of `xml` is an element whose name is the terminated `name`
static int tmx_is(const Reddo2dXml *xml, unsigned int node, const char *name)
{
    return (xml->nodes[node].kind == REDDO2D_XML_ELEMENT) &&
           EMBED_CALL(reddo2d_xml.is, Reddo2dXmlCfg, .xml_read = xml, .piece = xml->nodes[node].name, .name = name);
}

// the first element of `xml` with no parent, REDDO2D_NONE where the file has none
static unsigned int tmx_root(const Reddo2dXml *xml)
{
    for (unsigned int node = 0u; node < xml->nodes_count; node = xml->nodes[node].end)
    {
        if (xml->nodes[node].kind == REDDO2D_XML_ELEMENT)
        {
            return node;
        }
    }
    return REDDO2D_NONE;
}

// the first child of the node `node` whose name is `name`, REDDO2D_NONE where none
static unsigned int tmx_child(const Reddo2dXml *xml, unsigned int node, const char *name)
{
    for (unsigned int child = node + 1u; child < xml->nodes[node].end; child = xml->nodes[child].end)
    {
        if (tmx_is(xml, child, name))
        {
            return child;
        }
    }
    return REDDO2D_NONE;
}

// the count of the children of the node `node` whose name is `name`, 0 where `node` is REDDO2D_NONE
static unsigned int tmx_children(const Reddo2dXml *xml, unsigned int node, const char *name)
{
    unsigned int count = 0u;
    for (unsigned int child = node + 1u; (node != REDDO2D_NONE) && (child < xml->nodes[node].end);
         child = xml->nodes[child].end)
    {
        count += tmx_is(xml, child, name) ? 1u : 0u;
    }
    return count;
}

// The counts of the tiles of the tileset at `node` added to `tiles`: the properties, the animations that have a frame,
// and the frames. The walk passes over each element that is no tile
static void tmx_tiles_counted(const Reddo2dXml *xml, unsigned int node, MapTileCounts *tiles)
{
    for (unsigned int tile = node + 1u; tile < xml->nodes[node].end; tile = xml->nodes[tile].end)
    {
        const int is = tmx_is(xml, tile, "tile");
        const unsigned int properties = is ? tmx_child(xml, tile, "properties") : REDDO2D_NONE;
        const unsigned int frames = tmx_children(xml, is ? tmx_child(xml, tile, "animation") : REDDO2D_NONE, "frame");
        tiles->flags += tmx_children(xml, properties, "property");
        tiles->animations += (frames != 0u) ? 1u : 0u;
        tiles->frames += frames;
    }
}

// The flags and the animation of the tile at `node` put next in `tileset`. The answer is REDDO2D_READ, or a refusal. It
// is REDDO2D_RANGE for a tile past those of the tileset that has any of them
static unsigned int tmx_tile_read(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    const Reddo2dXml *const xml = read->source->xml;
    const unsigned int properties = tmx_child(xml, node, "properties");
    const unsigned int animation = tmx_child(xml, node, "animation");
    const unsigned int frames = tmx_children(xml, animation, "frame");
    unsigned int id = 0u;
    if ((properties == REDDO2D_NONE) && (frames == 0u))
    {
        return REDDO2D_READ;
    }
    read->node = node;
    unsigned int answer = map_whole(map_word(read->source, node, "id"), (double)REDDO2D_MAP_GID, &id);
    answer = ((answer == REDDO2D_READ) && (id >= tileset->tiles)) ? REDDO2D_RANGE : answer;
    for (unsigned int property = properties + 1u;
         (answer == REDDO2D_READ) && (properties != REDDO2D_NONE) && (property < xml->nodes[properties].end);
         property = xml->nodes[property].end)
    {
        unsigned int kept = 0u;
        answer = tmx_is(xml, property, "property")
                     ? map_flag_filled(read, property, id, &tileset->flags[tileset->flags_count], &kept)
                     : REDDO2D_READ;
        tileset->flags_count += kept;
    }
    if ((answer != REDDO2D_READ) || (frames == 0u))
    {
        return answer;
    }
    tileset->animations[tileset->animations_count] = (Reddo2dMapAnimation){id, tileset->frames_count, 0u, 0u};
    tileset->animations_count += 1u;
    for (unsigned int frame = animation + 1u; (answer == REDDO2D_READ) && (frame < xml->nodes[animation].end);
         frame = xml->nodes[frame].end)
    {
        answer = tmx_is(xml, frame, "frame") ? map_frame_filled(read, frame, tileset) : REDDO2D_READ;
    }
    return answer;
}

// The image, the offset, the flags and the animations of the tileset at `node` into `tileset`, each in the tables that
// `tileset` has. The answer is REDDO2D_READ, or a refusal
static unsigned int tmx_tileset_read(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    static const char *const names[3] = {"source", "width", "height"};
    const Reddo2dXml *const xml = read->source->xml;
    const unsigned int image = tmx_child(xml, node, "image");
    const unsigned int offset = tmx_child(xml, node, "tileoffset");
    unsigned int answer = (image != REDDO2D_NONE) ? map_image_filled(read, image, names, tileset) : REDDO2D_READ;
    answer = ((answer == REDDO2D_READ) && (offset != REDDO2D_NONE)) ? map_offset_filled(read, offset, tileset) : answer;
    for (unsigned int tile = node + 1u; (answer == REDDO2D_READ) && (tile < xml->nodes[node].end);
         tile = xml->nodes[tile].end)
    {
        answer = tmx_is(xml, tile, "tile") ? tmx_tile_read(read, tile, tileset) : REDDO2D_READ;
    }
    return answer;
}

// what the groups that hold the node `node` give it, from the root `root` of the map
static unsigned int tmx_groups(MapRead *read, unsigned int node, unsigned int root, MapGroup *group)
{
    const Reddo2dXml *const xml = read->source->xml;
    unsigned int answer = REDDO2D_READ;
    *group = (MapGroup){0.0, 0.0, 1.0, 1.0, 1.0, 1u, MAP_TINT_NONE};
    for (unsigned int parent = xml->nodes[node].parent; (answer == REDDO2D_READ) && (parent != root);
         parent = xml->nodes[parent].parent)
    {
        const MapGroup outer = *group;
        answer = map_group_filled(read, parent, &outer, group);
    }
    return answer;
}

unsigned int map_tmx_counted(const Reddo2dXml *xml, MapCounts *counts)
{
    *counts = (MapCounts){0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u}};
    const unsigned int root = tmx_root(xml);
    if ((root == REDDO2D_NONE) || !tmx_is(xml, root, "map"))
    {
        return REDDO2D_MARKUP;
    }
    counts->root = root;
    unsigned int node = root + 1u;
    while (node < xml->nodes[root].end)
    {
        const int tiles = tmx_is(xml, node, "layer");
        const int objects = tmx_is(xml, node, "objectgroup");
        const int tileset = tmx_is(xml, node, "tileset");
        counts->layers += (tiles || objects || tmx_is(xml, node, "imagelayer")) ? 1u : 0u;
        counts->tile_layers += tiles ? 1u : 0u;
        counts->tilesets += tileset ? 1u : 0u;
        if (tileset)
        {
            tmx_tiles_counted(xml, node, &counts->tiles);
        }
        for (unsigned int object = node + 1u; objects && (object < xml->nodes[node].end);
             object = xml->nodes[object].end)
        {
            counts->objects += tmx_is(xml, object, "object") ? 1u : 0u;
        }
        node = tmx_is(xml, node, "group") ? (node + 1u) : xml->nodes[node].end;
    }
    return REDDO2D_READ;
}

// The layer at `node` of the root `root`, with its data, its objects or its image. The answer is as for the read
static unsigned int tmx_layer_read(MapRead *read, unsigned int node, unsigned int root, unsigned int kind)
{
    const Reddo2dXml *const xml = read->source->xml;
    Reddo2dMap *const map = read->map;
    MapGroup group;
    unsigned int answer = tmx_groups(read, node, root, &group);
    answer = (answer == REDDO2D_READ) ? map_layer_put(read, node, kind, &group) : answer;
    const unsigned int data = (kind == REDDO2D_MAP_TILE_LAYER) ? tmx_child(xml, node, "data") : REDDO2D_NONE;
    const unsigned int image = (kind == REDDO2D_MAP_IMAGE_LAYER) ? tmx_child(xml, node, "image") : REDDO2D_NONE;
    if ((answer == REDDO2D_READ) && (data != REDDO2D_NONE))
    {
        const unsigned int text = data + 1u;
        const int has_text = (text < xml->nodes[data].end) && (xml->nodes[text].kind == REDDO2D_XML_TEXT);
        const StatementWord words =
            has_text ? (StatementWord){xml->text + xml->nodes[text].text.at, xml->nodes[text].text.length}
                     : (StatementWord){xml->text, 0u};
        read->node = data;
        answer = map_data_read(read, words, map_word(read->source, data, "encoding"),
                               map_word(read->source, data, "compression"));
    }
    if ((answer == REDDO2D_READ) && (image != REDDO2D_NONE))
    {
        read->node = image;
        answer =
            map_text(read->source, image, "source", map->layers[map->layers_count - 1u].image, REDDO2D_MAP_PATH_BYTES);
    }
    for (unsigned int object = node + 1u;
         (answer == REDDO2D_READ) && (kind == REDDO2D_MAP_OBJECT_LAYER) && (object < xml->nodes[node].end);
         object = xml->nodes[object].end)
    {
        answer = tmx_is(xml, object, "object") ? map_object_put(read, object) : REDDO2D_READ;
    }
    return answer;
}

unsigned int map_tmx_read(MapRead *read)
{
    const Reddo2dXml *const xml = read->source->xml;
    Reddo2dMap *const map = read->map;
    const unsigned int root = tmx_root(xml);
    unsigned int answer = REDDO2D_READ;
    unsigned int node = root + 1u;
    while ((answer == REDDO2D_READ) && (node < xml->nodes[root].end))
    {
        if (tmx_is(xml, node, "tileset"))
        {
            Reddo2dMapTileset *const tileset = &map->tilesets[map->tilesets_count];
            map->tilesets_count += 1u;
            map_tiles_begun(map, tileset);
            answer = map_tileset_filled(read, node, tileset);
            answer = (answer == REDDO2D_READ) ? map_whole(map_word(read->source, node, "firstgid"),
                                                          (double)REDDO2D_MAP_GID, &tileset->first_gid)
                                              : answer;
            answer = (answer == REDDO2D_READ)
                         ? map_text(read->source, node, "source", tileset->source, REDDO2D_MAP_PATH_BYTES)
                         : answer;
            answer = (answer == REDDO2D_READ) ? tmx_tileset_read(read, node, tileset) : answer;
            tileset->read = (tileset->source[0] == '\0') ? 1u : 0u;
            map_tiles_ended(map, tileset);
        }
        else if (tmx_is(xml, node, "layer"))
        {
            answer = tmx_layer_read(read, node, root, REDDO2D_MAP_TILE_LAYER);
        }
        else if (tmx_is(xml, node, "objectgroup"))
        {
            answer = tmx_layer_read(read, node, root, REDDO2D_MAP_OBJECT_LAYER);
        }
        else if (tmx_is(xml, node, "imagelayer"))
        {
            answer = tmx_layer_read(read, node, root, REDDO2D_MAP_IMAGE_LAYER);
        }
        node = tmx_is(xml, node, "group") ? (node + 1u) : xml->nodes[node].end;
    }
    return answer;
}

unsigned int map_tsx_counted(const Reddo2dXml *xml, MapTileCounts *tiles)
{
    const unsigned int root = tmx_root(xml);
    if ((root == REDDO2D_NONE) || !tmx_is(xml, root, "tileset"))
    {
        return REDDO2D_MARKUP;
    }
    *tiles = (MapTileCounts){0u, 0u, 0u};
    tmx_tiles_counted(xml, root, tiles);
    return REDDO2D_READ;
}

unsigned int map_tsx_read(MapRead *read, Reddo2dMapTileset *tileset)
{
    const unsigned int root = tmx_root(read->source->xml);
    const unsigned int answer = map_tileset_filled(read, root, tileset);
    return (answer == REDDO2D_READ) ? tmx_tileset_read(read, root, tileset) : answer;
}

unsigned int map_tmx_layer_node(const Reddo2dXml *xml, unsigned int layer)
{
    const unsigned int root = tmx_root(xml);
    unsigned int left = layer;
    unsigned int node = (root == REDDO2D_NONE) ? 0u : (root + 1u);
    while ((root != REDDO2D_NONE) && (node < xml->nodes[root].end))
    {
        const int kept =
            tmx_is(xml, node, "layer") || tmx_is(xml, node, "objectgroup") || tmx_is(xml, node, "imagelayer");
        if (kept && (left == 0u))
        {
            return node;
        }
        left -= kept ? 1u : 0u;
        node = tmx_is(xml, node, "group") ? (node + 1u) : xml->nodes[node].end;
    }
    return REDDO2D_NONE;
}
