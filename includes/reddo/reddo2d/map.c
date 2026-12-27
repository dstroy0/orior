// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map.c: the read of a map, of the file of a tileset, and the finish. The read of a file parses it once into a cell of
// the temporary tier, and gives the cell back before it returns. The read counts the records of the file, takes one
// cell for its tables at those counts, and fills them. The tables lie aligned to 8 bytes, as in the read of an SVG
// file (svg_file.c).
//
// The finish sorts the names of the flags once, and each name is a bit. Then each gid takes the bits of its flags and
// the place of its animation. Last, each place takes the bits of the gids of each layer at it
#include "cellularum_laboro/cellularum_laboro.h"
#include "map_internal.h"
#include "memoria_operor/memoria_operor.h"

// The cell of the tables of a map, and of its finish. The flags, the animations and the frames of the tileset `n` of
// its own file are in the cell MAP_CELL_TILESET + n
#define MAP_CELL_TABLES 0u
#define MAP_CELL_FINISH 1u
#define MAP_CELL_TILESET 2u

// the bytes that open a JSON token, and the blanks before the first byte of a file
static const char s_json_open[] = "{[,:";
static const char s_blanks[] = " \t\r\n";

// the bytes of a byte order mark of UTF-8, which can come before the first byte of a file
#define MAP_MARK_BYTES 3u
static const char s_mark[] = "\xef\xbb\xbf";

// the flag of a solid tile, at the bytes of a name
static const char s_solid[REDDO2D_CHAIN_BYTES] = "solid";

// the bytes of a table of `count` records of `size` bytes, aligned to 8
static unsigned long long map_table_bytes(unsigned long long count, unsigned long long size)
{
    return ((count * size) + 7ULL) & ~7ULL;
}

// A cell of `bytes` from the tier of `map` into its cell `step`. A cell of no bytes takes 8
static void *map_cell(Reddo2dMap *map, unsigned int step, unsigned long long bytes, const CellOwner *owner)
{
    const embed_word size = (embed_word)((bytes == 0ULL) ? 8ULL : bytes);
    map->cells[step] = (map->persistent != 0u) ? g_platform_guard->persistent_buf_alloc(size, owner)
                                               : g_platform_guard->temporary_buf_alloc(size, owner);
    return map->cells[step];
}

// The most tokens of the JSON at `text`. A token after the first comes after one of the bytes `{[,:`, and the count
// jumps from each of those bytes to the next
static unsigned int map_json_bound(const char *text, unsigned int length)
{
    unsigned int count = 1u;
    unsigned int at = 0u;
    while (at < length)
    {
        at += (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = length - at,
                                       .other = s_json_open);
        count += (at < length) ? 1u : 0u;
        at += 1u;
    }
    return count;
}

unsigned int map_parsed(const char *text, unsigned int length, MapParse *parse, const CellOwner *owner,
                        unsigned int *line_out)
{
    const int marked = (length >= MAP_MARK_BYTES) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = s_mark, .bytes = MAP_MARK_BYTES) == 0);
    const unsigned int mark = marked ? MAP_MARK_BYTES : 0u;
    const unsigned int skip = mark + (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + mark,
                                                              .cap = length - mark, .other = s_blanks);
    const int xml = (skip < length) && (text[skip] == '<');
    const int json = (skip < length) && (text[skip] == '{');
    parse->source = (MapSource){xml ? REDDO2D_MAP_TMX : REDDO2D_MAP_TMJ, &parse->xml, text, EMBED_NULL};
    parse->cell = EMBED_NULL;
    if (!xml && !json)
    {
        return REDDO2D_MARKUP;
    }
    if (json)
    {
        const unsigned int bound = map_json_bound(text + mark, length - mark);
        CfgJsonToken *const tokens = (CfgJsonToken *)g_platform_guard->temporary_buf_alloc(
            map_table_bytes(bound, EMBED_SIZEOF(CfgJsonToken)), owner);
        CfgJsonParse parsed;
        parse->cell = tokens;
        parse->source.tokens = tokens;
        if (tokens == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        const int read = cfg_json_parse_nested(text + mark, length - mark, tokens, bound, &parsed);
        // the parse starts past the mark, and the places of its tokens count from the first byte of the file
        for (unsigned int token = 0u; read && (mark != 0u) && (token < parsed.tokens); token += 1u)
        {
            tokens[token].start += mark;
            tokens[token].end += mark;
        }
        // the line of a refusal in a map file, whose length is an unsigned int
        *line_out = read ? 0u : (unsigned int)parsed.line;
        return read ? REDDO2D_READ : REDDO2D_MARKUP;
    }
    unsigned int nodes = 0u;
    unsigned int attributes = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_xml.counted, Reddo2dXmlCfg, .text = text, .length = length,
                                            .nodes_out = &nodes, .attributes_out = &attributes);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    const unsigned long long node_bytes = map_table_bytes(nodes, EMBED_SIZEOF(Reddo2dXmlNode));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        node_bytes + map_table_bytes(attributes, EMBED_SIZEOF(Reddo2dXmlAttribute)) + 8ULL, owner);
    parse->cell = cell;
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    parse->xml = (Reddo2dXml){.nodes = (Reddo2dXmlNode *)(void *)cell,
                              .nodes_room = nodes,
                              .attributes = (Reddo2dXmlAttribute *)(void *)(cell + node_bytes),
                              .attributes_room = attributes};
    return EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = text, .length = length, .xml = &parse->xml,
                      .line_out = line_out);
}

void map_parse_ended(MapParse *parse, const CellOwner *owner)
{
    if (parse->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(parse->cell, owner);
        parse->cell = EMBED_NULL;
    }
}

// The bytes of the three tables of the tiles of a tileset into `bytes`. Their order in a cell is the animations, the
// frames, then the flags. The answer is their sum
static unsigned long long map_tiles_bytes(const MapTileCounts *tiles, unsigned long long bytes[3])
{
    bytes[0] = map_table_bytes(tiles->animations, EMBED_SIZEOF(Reddo2dMapAnimation));
    bytes[1] = map_table_bytes(tiles->frames, EMBED_SIZEOF(Reddo2dMapFrame));
    bytes[2] = map_table_bytes(tiles->flags, EMBED_SIZEOF(Reddo2dMapFlag));
    return bytes[0] + bytes[1] + bytes[2];
}

// The tables of `map` laid in one cell at `counts`. The answer is REDDO2D_READ, REDDO2D_TOO_LARGE for a count past
// its bound, or REDDO2D_NO_CELL
static unsigned int map_laid(Reddo2dMap *map, const MapCounts *counts, const CellOwner *owner)
{
    const unsigned long long gids = (unsigned long long)counts->tile_layers * map->width * map->height;
    if ((counts->layers > REDDO2D_MAP_LAYERS) || (counts->tilesets > REDDO2D_MAP_TILESETS) ||
        (counts->objects > REDDO2D_MAP_OBJECTS) || (gids > REDDO2D_MAP_PLACES))
    {
        return REDDO2D_TOO_LARGE;
    }
    const unsigned long long bytes[4] = {map_table_bytes(counts->layers, EMBED_SIZEOF(Reddo2dMapLayer)),
                                         map_table_bytes(counts->tilesets, EMBED_SIZEOF(Reddo2dMapTileset)),
                                         map_table_bytes(counts->objects, EMBED_SIZEOF(Reddo2dMapObject)),
                                         map_table_bytes(gids, EMBED_SIZEOF(embed_u32))};
    unsigned long long tiles[3] = {0ULL, 0ULL, 0ULL};
    const unsigned long long tables = bytes[0] + bytes[1] + bytes[2] + bytes[3];
    const unsigned long long total = tables + map_tiles_bytes(&counts->tiles, tiles);
    unsigned char *const cell = map_cell(map, MAP_CELL_TABLES, total, owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0, .bytes = (embed_word)total);
    map->layers = (Reddo2dMapLayer *)(void *)cell;
    map->tilesets = (Reddo2dMapTileset *)(void *)(cell + bytes[0]);
    map->objects = (Reddo2dMapObject *)(void *)(cell + bytes[0] + bytes[1]);
    map->gids = (embed_u32 *)(void *)(cell + bytes[0] + bytes[1] + bytes[2]);
    map->animations = (Reddo2dMapAnimation *)(void *)(cell + tables);
    map->frames = (Reddo2dMapFrame *)(void *)(cell + tables + tiles[0]);
    map->flags = (Reddo2dMapFlag *)(void *)(cell + tables + tiles[0] + tiles[1]);
    return REDDO2D_READ;
}

unsigned int reddo2d_map_read(const Reddo2dMapCfg *args)
{
    Reddo2dMap *const map = args->map;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = map, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dMap));
    map->persistent = args->persistent;
    *args->line_out = 0u;
    MapParse parse;
    MapCounts counts = {0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u}};
    unsigned int answer = map_parsed(args->text, args->length, &parse, args->owner, args->line_out);
    if (answer == REDDO2D_READ)
    {
        answer = (parse.source.kind == REDDO2D_MAP_TMX) ? map_tmx_counted(&parse.xml, &counts)
                                                        : map_tmj_counted(&parse.source, args->owner, &counts);
    }
    MapRead read = {&parse.source, map, args->owner, counts.root};
    const unsigned int parsed = answer;
    answer = (answer == REDDO2D_READ) ? map_head_filled(&read, counts.root) : answer;
    answer = (answer == REDDO2D_READ) ? map_laid(map, &counts, args->owner) : answer;
    if (answer == REDDO2D_READ)
    {
        answer = (parse.source.kind == REDDO2D_MAP_TMX) ? map_tmx_read(&read) : map_tmj_read(&read);
    }
    if ((answer != REDDO2D_READ) && (parsed == REDDO2D_READ))
    {
        *args->line_out = map_line(&parse.source, read.node);
    }
    map_parse_ended(&parse, args->owner);
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = map, .owner = args->owner);
    }
    return answer;
}

unsigned int reddo2d_map_tileset_read(const Reddo2dMapCfg *args)
{
    Reddo2dMap *const map = args->map;
    *args->line_out = 0u;
    if ((args->tileset >= map->tilesets_count) || (map->tilesets[args->tileset].read != 0u))
    {
        return REDDO2D_RANGE;
    }
    MapParse parse;
    MapTileCounts tiles = {0u, 0u, 0u};
    unsigned int answer = map_parsed(args->text, args->length, &parse, args->owner, args->line_out);
    if (answer == REDDO2D_READ)
    {
        answer = (parse.source.kind == REDDO2D_MAP_TMX) ? map_tsx_counted(&parse.xml, &tiles)
                                                        : map_tsj_counted(args->text, parse.source.tokens, &tiles);
    }
    const unsigned int step = MAP_CELL_TILESET + args->tileset;
    Reddo2dMapTileset tileset = map->tilesets[args->tileset];
    unsigned long long bytes[3] = {0ULL, 0ULL, 0ULL};
    const unsigned long long total = map_tiles_bytes(&tiles, bytes);
    unsigned char *const cell = (answer == REDDO2D_READ) ? map_cell(map, step, total, args->owner) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (cell == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    tileset.animations = (Reddo2dMapAnimation *)(void *)cell;
    tileset.frames = (cell != EMBED_NULL) ? (Reddo2dMapFrame *)(void *)(cell + bytes[0]) : EMBED_NULL;
    tileset.flags = (cell != EMBED_NULL) ? (Reddo2dMapFlag *)(void *)(cell + bytes[0] + bytes[1]) : EMBED_NULL;
    tileset.animations_count = 0u;
    tileset.frames_count = 0u;
    tileset.flags_count = 0u;
    const unsigned int parsed = answer;
    MapRead read = {&parse.source, map, args->owner, 0u};
    if (answer == REDDO2D_READ)
    {
        answer = (parse.source.kind == REDDO2D_MAP_TMX) ? map_tsx_read(&read, &tileset) : map_tsj_read(&read, &tileset);
    }
    if ((answer != REDDO2D_READ) && (parsed == REDDO2D_READ))
    {
        *args->line_out = map_line(&parse.source, read.node);
    }
    map_parse_ended(&parse, args->owner);
    if ((answer != REDDO2D_READ) && (map->cells[step] != EMBED_NULL))
    {
        g_platform_guard->buf_release(map->cells[step], args->owner);
        map->cells[step] = EMBED_NULL;
    }
    if (answer == REDDO2D_READ)
    {
        tileset.read = 1u;
        map->tilesets[args->tileset] = tileset;
    }
    return answer;
}

// the order of two names of flags, each of REDDO2D_CHAIN_BYTES
static int map_name_order(const void *left, const void *right)
{
    // a compare gives its sign alone, which an int holds
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = REDDO2D_CHAIN_BYTES);
}

// the bit of the name `name` of REDDO2D_CHAIN_BYTES among the names of `map`, REDDO2D_NONE where none
static unsigned int map_name_bit(const Reddo2dMap *map, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = map->names_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = map_name_order(map->names[middle], name);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// The names of the flags of each tileset of `map`, sorted once in a cell of the temporary tier. Each name goes once
// into the names of the map. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL, or REDDO2D_NO_CELL
static unsigned int map_names_sorted(Reddo2dMap *map, const CellOwner *owner)
{
    unsigned int total = 0u;
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        total += map->tilesets[at].flags_count;
    }
    char (*const names)[REDDO2D_CHAIN_BYTES] =
        g_platform_guard->temporary_buf_alloc(map_table_bytes(total, REDDO2D_CHAIN_BYTES) + 8ULL, owner);
    if (names == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        for (unsigned int flag = 0u; flag < map->tilesets[at].flags_count; flag += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names[put], .src = map->tilesets[at].flags[flag].name,
                       .bytes = REDDO2D_CHAIN_BYTES);
            put += 1u;
        }
    }
    unsigned int answer = (statement_sorted(names, total, REDDO2D_CHAIN_BYTES, map_name_order, owner) == REDDO2D_NONE)
                              ? REDDO2D_NO_CELL
                              : REDDO2D_READ;
    map->names_count = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < total); at += 1u)
    {
        const int same =
            (map->names_count != 0u) && (map_name_order(map->names[map->names_count - 1u], names[at]) == 0);
        answer = (!same && (map->names_count == REDDO2D_MAP_FLAGS)) ? REDDO2D_TABLE_FULL : answer;
        if (!same && (answer == REDDO2D_READ))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = map->names[map->names_count], .src = names[at],
                       .bytes = REDDO2D_CHAIN_BYTES);
            map->names_count += 1u;
        }
    }
    g_platform_guard->buf_release(names, owner);
    return answer;
}

// The bits of each gid of `map`, from the flags of its tilesets
static void map_gid_bits(Reddo2dMap *map)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = map->gid_bits, .val = 0,
               .bytes = (embed_word)map->gid_end * EMBED_SIZEOF(embed_u32));
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        const Reddo2dMapTileset *const tileset = &map->tilesets[at];
        for (unsigned int flag = 0u; flag < tileset->flags_count; flag += 1u)
        {
            map->gid_bits[tileset->first_gid + tileset->flags[flag].tile] |=
                1u << map_name_bit(map, tileset->flags[flag].name);
        }
    }
}

// for each gid of `map`, the place of its animation in its tileset plus 1, and 0 for a gid with none
static void map_gid_animations(Reddo2dMap *map)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = map->gid_animation, .val = 0,
               .bytes = (embed_word)map->gid_end * EMBED_SIZEOF(embed_u32));
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        const Reddo2dMapTileset *const tileset = &map->tilesets[at];
        for (unsigned int place = 0u; place < tileset->animations_count; place += 1u)
        {
            map->gid_animation[tileset->first_gid + tileset->animations[place].tile] = place + 1u;
        }
    }
}

// The bits of each place of `map` from the gids of each layer of tiles at it. Then the grid of its solid tiles, by
// rows and by columns. A gid of no tileset has no bits. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN with the line of
// a layer that has a solid tile in a map that is not orthogonal. The box of its cell is not the shape of the cell
static unsigned int map_places(Reddo2dMap *map, unsigned int *line_out)
{
    const unsigned int places = map->width * map->height;
    const unsigned int bit = map_name_bit(map, s_solid);
    const embed_u32 solid = (bit == REDDO2D_NONE) ? 0u : (1u << bit);
    const embed_u32 refused = (map->orientation == REDDO2D_MAP_ORTHOGONAL) ? 0u : solid;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = map->bits, .val = 0,
               .bytes = (embed_word)places * EMBED_SIZEOF(embed_u32));
    map->flips = 0u;
    for (unsigned int at = 0u; at < map->layers_count; at += 1u)
    {
        const Reddo2dMapLayer *const layer = &map->layers[at];
        embed_u32 bits = 0u;
        for (unsigned int place = 0u; (layer->kind == REDDO2D_MAP_TILE_LAYER) && (place < places); place += 1u)
        {
            map->flips |= map->gids[layer->first + place] & ~REDDO2D_MAP_GID;
            const embed_u32 gid = map->gids[layer->first + place] & REDDO2D_MAP_GID;
            const embed_u32 held = map->gid_bits[(gid < map->gid_end) ? gid : 0u];
            map->bits[place] |= held;
            bits |= held;
        }
        if ((bits & refused) != 0u)
        {
            *line_out = layer->line;
            return REDDO2D_UNKNOWN;
        }
    }
    for (unsigned int row = 0u; row < map->height; row += 1u)
    {
        for (unsigned int column = 0u; column < map->width; column += 1u)
        {
            const unsigned char held = ((map->bits[(row * map->width) + column] & solid) != 0u) ? 1u : 0u;
            map->solid[(row * map->width) + column] = held;
            map->solid_down[(column * map->height) + row] = held;
        }
    }
    // a solid tile at the edge of the map goes on past it. Thus nothing goes over a wall or under a floor at the edge
    map->tiles = (PhysicsTiles){.solid = map->solid,
                                .solid_down = map->solid_down,
                                .columns = map->width,
                                .rows = map->height,
                                .width = REDDO2D_FIXED(map->tile_width),
                                .height = REDDO2D_FIXED(map->tile_height),
                                .edges = PHYSICS_EDGES_CLAMPED};
    return REDDO2D_READ;
}

unsigned int reddo2d_map_finished(const Reddo2dMapCfg *args)
{
    Reddo2dMap *const map = args->map;
    unsigned int line = 0u;
    unsigned int end = 1u;
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        const Reddo2dMapTileset *const tileset = &map->tilesets[at];
        if ((tileset->read == 0u) || (tileset->first_gid < end))
        {
            *args->line_out = tileset->line;
            return (tileset->read == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_RANGE;
        }
        end = tileset->first_gid + tileset->tiles;
    }
    unsigned int answer = map_names_sorted(map, args->owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (map->cells[MAP_CELL_FINISH] != EMBED_NULL)
    {
        g_platform_guard->buf_release(map->cells[MAP_CELL_FINISH], args->owner);
    }
    const unsigned long long places = (unsigned long long)map->width * map->height;
    const unsigned long long bytes[3] = {map_table_bytes(end, EMBED_SIZEOF(embed_u32)),
                                         map_table_bytes(places, EMBED_SIZEOF(embed_u32)), map_table_bytes(places, 1u)};
    // the two tables of the gids, then the bits of the places and the two grids of the solid tiles
    const unsigned long long gids = 2ULL * bytes[0];
    unsigned char *const cell = map_cell(map, MAP_CELL_FINISH, gids + bytes[1] + (2ULL * bytes[2]), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    map->gid_end = end;
    map->gid_bits = (embed_u32 *)(void *)cell;
    map->gid_animation = (embed_u32 *)(void *)(cell + bytes[0]);
    map->bits = (embed_u32 *)(void *)(cell + gids);
    map->solid = cell + gids + bytes[1];
    map->solid_down = cell + gids + bytes[1] + bytes[2];
    map_gid_bits(map);
    map_gid_animations(map);
    answer = map_places(map, &line);
    *args->line_out = line;
    return answer;
}

unsigned int reddo2d_map_flag(const Reddo2dMapCfg *args)
{
    char name[REDDO2D_CHAIN_BYTES];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_NONE;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = args->name, .bytes = length);
    return map_name_bit(args->map_read, name);
}

unsigned int reddo2d_map_tileset(const Reddo2dMapCfg *args)
{
    const Reddo2dMap *const map = args->map_read;
    const unsigned int gid = args->gid & REDDO2D_MAP_GID;
    unsigned int low = 0u;
    unsigned int high = map->tilesets_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = map->tilesets[middle].first_gid <= gid;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    if ((gid == 0u) || (low == 0u))
    {
        return REDDO2D_NONE;
    }
    const Reddo2dMapTileset *const tileset = &map->tilesets[low - 1u];
    return (gid < (tileset->first_gid + tileset->tiles)) ? (low - 1u) : REDDO2D_NONE;
}

void reddo2d_map_ended(const Reddo2dMapCfg *args)
{
    Reddo2dMap *const map = args->map;
    for (unsigned int at = REDDO2D_MAP_CELLS; at > 0u; at -= 1u)
    {
        if (map->cells[at - 1u] != EMBED_NULL)
        {
            g_platform_guard->buf_release(map->cells[at - 1u], args->owner);
            map->cells[at - 1u] = EMBED_NULL;
        }
    }
}
