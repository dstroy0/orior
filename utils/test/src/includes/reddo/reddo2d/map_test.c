// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_test.c: the check of the read of a map of Tiled. A TMX map reads with its tilesets, its layers, its groups and
// its objects, and its tileset of a TSX file reads after it. The finish gives the flags their bits, each place the
// bits of its tiles, and the grid of solid tiles. The same map in TMJ, with a tileset of a TSJ file, gives the same
// tables.
//
// The data of a layer reads the same in base64 with no compression, zlib, gzip and zstd. An isometric, a staggered and
// a hexagonal map each read with their grid. Each order of the draw reads. An animated tile has its frames, from each
// form of a tileset. Each refusal comes with its line.
//
// A number reads in each form that the files have, and groups read at any depth. A map reads after a byte order mark.
// Each cut of a map gives back its cells
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/map.h"
#include "../../../ui/cli/cli_check.h"

static Reddo2dMap s_map;
static Reddo2dMap s_twin;

// the gids of the front layer, the second of the map
static const embed_u32 s_front[12] = {0u, 0u, 3u | REDDO2D_MAP_FLIP_ACROSS, 0u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 4u};

static const char s_tmx[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<map version=\"1.10\" orientation=\"orthogonal\" renderorder=\"right-down\" width=\"4\" height=\"3\" "
    "tilewidth=\"16\" tileheight=\"16\" infinite=\"0\">\n"
    " <tileset firstgid=\"1\" name=\"ground\" tilewidth=\"16\" tileheight=\"16\" tilecount=\"4\" columns=\"2\">\n"
    "  <image source=\"ground.png\" width=\"32\" height=\"32\"/>\n"
    "  <tile id=\"0\">\n"
    "   <animation><frame tileid=\"0\" duration=\"100\"/><frame tileid=\"1\" duration=\"50\"/></animation>\n"
    "  </tile>\n"
    "  <tile id=\"1\">\n"
    "   <properties>\n"
    "    <property name=\"solid\" type=\"bool\" value=\"true\"/>\n"
    "   </properties>\n"
    "  </tile>\n"
    "  <tile id=\"2\">\n"
    "   <properties>\n"
    "    <property name=\"water\" type=\"bool\" value=\"false\"/>\n"
    "    <property name=\"note\" value=\"deep\"/>\n"
    "   </properties>\n"
    "  </tile>\n"
    " </tileset>\n"
    " <tileset firstgid=\"5\" source=\"props.tsx\"/>\n"
    " <layer id=\"1\" name=\"back\" width=\"4\" height=\"3\">\n"
    "  <data encoding=\"csv\">\n"
    "2,1,2,1,\n"
    "2,2,2,2,\n"
    "1,1,1,1\n"
    "</data>\n"
    " </layer>\n"
    " <group id=\"2\" name=\"fore\" offsetx=\"8\" parallaxx=\"0.5\">\n"
    "  <layer id=\"3\" name=\"front\" width=\"4\" height=\"3\" opacity=\"0.5\">\n"
    "   <data encoding=\"base64\">\n"
    "   AAAAAAAAAAADAACAAAAAAAUAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAA\n"
    "   </data>\n"
    "  </layer>\n"
    " </group>\n"
    " <objectgroup id=\"4\" name=\"things\">\n"
    "  <object id=\"1\" name=\"hero\" type=\"actor.hero\" x=\"10\" y=\"20\" width=\"16\" height=\"8\"/>\n"
    "  <object id=\"2\" gid=\"1\" x=\"32\" y=\"48\" width=\"16\" height=\"16\"/>\n"
    " </objectgroup>\n"
    " <imagelayer id=\"5\" name=\"sky\" parallaxx=\"0.25\">\n"
    "  <image source=\"sky.png\" width=\"320\" height=\"180\"/>\n"
    " </imagelayer>\n"
    "</map>\n";

static const char s_tsx[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<tileset version=\"1.10\" name=\"props\" tilewidth=\"16\" tileheight=\"16\" tilecount=\"2\" columns=\"2\">\n"
    " <image source=\"props.png\" width=\"32\" height=\"16\"/>\n"
    " <tile id=\"0\">\n"
    "  <properties>\n"
    "   <property name=\"spike\" type=\"bool\" value=\"true\"/>\n"
    "  </properties>\n"
    "  <animation><frame tileid=\"0\" duration=\"100\"/><frame tileid=\"1\" duration=\"50\"/></animation>\n"
    " </tile>\n"
    "</tileset>\n";

static const char s_tmj[] =
    "{\"orientation\": \"orthogonal\", \"infinite\": false, \"width\": 4, \"height\": 3, \"tilewidth\": 16,\n"
    " \"tileheight\": 16,\n"
    " \"tilesets\": [{\"firstgid\": 1, \"name\": \"ground\", \"tilewidth\": 16, \"tileheight\": 16, \"tilecount\": 4,\n"
    "   \"columns\": 2, \"image\": \"ground.png\", \"imagewidth\": 32, \"imageheight\": 32,\n"
    "   \"tiles\": [{\"id\": 0, \"animation\": [{\"tileid\": 0, \"duration\": 100}, {\"tileid\": 1, \"duration\": "
    "50}]},\n"
    "    {\"id\": 1, \"properties\": [{\"name\": \"solid\", \"type\": \"bool\", \"value\": true}]},\n"
    "    {\"id\": 2, \"properties\": [{\"name\": \"water\", \"type\": \"bool\", \"value\": false},\n"
    "     {\"name\": \"note\", \"type\": \"string\", \"value\": \"deep\"}]}]},\n"
    "  {\"firstgid\": 5, \"source\": \"props.tsj\"}],\n"
    " \"layers\": [{\"type\": \"tilelayer\", \"name\": \"back\", \"width\": 4, \"height\": 3,\n"
    "   \"data\": [2, 1, 2, 1, 2, 2, 2, 2, 1, 1, 1, 1]},\n"
    "  {\"type\": \"group\", \"name\": \"fore\", \"offsetx\": 8, \"parallaxx\": 0.5, \"layers\": [\n"
    "   {\"type\": \"tilelayer\", \"name\": \"front\", \"width\": 4, \"height\": 3, \"opacity\": 0.5,\n"
    "    \"encoding\": \"base64\", \"compression\": \"zlib\", \"data\": \"eJxjYIAAZgaGBhDNCuVjAywMDAwAE9gAjQ==\"}]},\n"
    "  {\"type\": \"objectgroup\", \"name\": \"things\", \"objects\": [\n"
    "   {\"id\": 1, \"name\": \"hero\", \"type\": \"actor.hero\", \"x\": 10, \"y\": 20, \"width\": 16, \"height\": "
    "8},\n"
    "   {\"id\": 2, \"gid\": 1, \"x\": 32, \"y\": 48, \"width\": 16, \"height\": 16}]},\n"
    "  {\"type\": \"imagelayer\", \"name\": \"sky\", \"image\": \"sky.png\", \"parallaxx\": 0.25}]}\n";

static const char s_tsj[] =
    "{\"name\": \"props\", \"tilewidth\": 16, \"tileheight\": 16, \"tilecount\": 2, \"columns\": 2,\n"
    " \"image\": \"props.png\", \"imagewidth\": 32, \"imageheight\": 16,\n"
    " \"tiles\": [{\"id\": 0, \"properties\": [{\"name\": \"spike\", \"type\": \"bool\", "
    "\"value\": true}],\n"
    "  \"animation\": [{\"tileid\": 0, \"duration\": 100}, {\"tileid\": 1, \"duration\": 50}]}]}\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into `map`, its line into `line`: the answer
static unsigned int read_of(Reddo2dMap *map, const char *text, unsigned int *line)
{
    return EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = text, .length = length_of(text), .map = map,
                      .owner = g_view_owner, .line_out = line);
}

// whether `count` bytes at `left` and `right` are the same
static int same(const void *left, const void *right, embed_word count)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = count) == 0;
}

// Whether each tileset of `map` has the one animation of its tile 0, with the tile 0 for 100 milliseconds and the tile
// 1 for 50. Then whether the first gid of each tileset alone has an animation
static int animations_read(const Reddo2dMap *map)
{
    static const Reddo2dMapAnimation animation = {0u, 0u, 2u, 150u};
    static const Reddo2dMapFrame frames[2] = {{0u, 100u}, {1u, 50u}};
    static const embed_u32 gids[7] = {0u, 1u, 0u, 0u, 0u, 1u, 0u};
    int read =
        (map->tilesets_count == 2u) && (map->gid_end == 7u) && same(map->gid_animation, gids, EMBED_SIZEOF(gids));
    for (unsigned int at = 0u; read && (at < map->tilesets_count); at += 1u)
    {
        const Reddo2dMapTileset *const tileset = &map->tilesets[at];
        read = (tileset->animations_count == 1u) && (tileset->frames_count == 2u) &&
               same(tileset->animations, &animation, EMBED_SIZEOF(animation)) &&
               same(tileset->frames, frames, EMBED_SIZEOF(frames));
    }
    return read;
}

static void tmx_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(&s_map, s_tmx, &line) == REDDO2D_READ, "a TMX map reads");
    const Reddo2dMap *const map = &s_map;
    cli_check((map->width == 4u) && (map->height == 3u) && (map->tile_width == 16u) && (map->tile_height == 16u) &&
                  (map->layers_count == 4u) && (map->tilesets_count == 2u) && (map->objects_count == 2u) &&
                  (map->gids_count == 24u),
              "the map holds its size, its tile, and the counts of its tables");
    cli_check((map->tilesets[0].read == 1u) && (map->tilesets[0].tiles == 4u) &&
                  (map->tilesets[0].image_width == 32u) && (map->tilesets[0].flags_count == 1u) &&
                  same(map->tilesets[0].image, "ground.png", 11u) && (map->tilesets[1].read == 0u) &&
                  (map->tilesets[1].first_gid == 5u) && same(map->tilesets[1].source, "props.tsx", 10u),
              "a tileset keeps its image and the bool properties that are true, and a tileset of its own file waits");
    cli_check((map->gids[0] == 2u) && (map->gids[11] == 1u) && same(map->gids + 12u, s_front, EMBED_SIZEOF(s_front)),
              "the CSV data and the base64 data give the gids, with their flips");
    const Reddo2dMapLayer *const front = &map->layers[1];
    cli_check(same(front->name, "front", 6u) && (front->offset_x == REDDO2D_FIXED(8)) &&
                  (front->parallax_x == (REDDO2D_FIXED(1) / 2)) && (front->parallax_y == REDDO2D_FIXED(1)) &&
                  (front->opacity == (REDDO2D_FIXED(1) / 2)) && (front->visible == 1u),
              "a layer inside a group takes the offset and the parallax of the group");
    cli_check((map->layers[2].kind == REDDO2D_MAP_OBJECT_LAYER) && (map->layers[2].count == 2u) &&
                  (map->layers[3].kind == REDDO2D_MAP_IMAGE_LAYER) && same(map->layers[3].image, "sky.png", 8u) &&
                  (map->layers[3].parallax_x == (REDDO2D_FIXED(1) / 4)),
              "an object layer holds its objects, and an image layer its image");
    cli_check(same(map->objects[0].type, "actor.hero", 11u) && (map->objects[0].x == REDDO2D_FIXED(10)) &&
                  (map->objects[0].y == REDDO2D_FIXED(20)) && (map->objects[1].gid == 1u) &&
                  (map->objects[1].y == REDDO2D_FIXED(32)),
              "an object keeps its type and its box, and a tile object moves up to its top left");
    cli_check(EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner,
                         .line_out = &line) == REDDO2D_NAME_UNKNOWN,
              "a map does not finish before its tileset of its own file reads");
    cli_check((EMBED_CALL(reddo2d_map.tileset_read, Reddo2dMapCfg, .map = &s_map, .tileset = 0u, .text = s_tsx,
                          .length = length_of(s_tsx), .owner = g_view_owner, .line_out = &line) == REDDO2D_RANGE) &&
                  (EMBED_CALL(reddo2d_map.tileset_read, Reddo2dMapCfg, .map = &s_map, .tileset = 1u, .text = s_tsx,
                              .length = length_of(s_tsx), .owner = g_view_owner, .line_out = &line) == REDDO2D_READ),
              "a TSX file reads into the tileset that names it, and into no other");
    cli_check(EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner,
                         .line_out = &line) == REDDO2D_READ,
              "the map finishes");
    cli_check((map->names_count == 2u) &&
                  (EMBED_CALL(reddo2d_map.flag, Reddo2dMapCfg, .map_read = map, .name = "solid") == 0u) &&
                  (EMBED_CALL(reddo2d_map.flag, Reddo2dMapCfg, .map_read = map, .name = "spike") == 1u) &&
                  (EMBED_CALL(reddo2d_map.flag, Reddo2dMapCfg, .map_read = map, .name = "water") == REDDO2D_NONE),
              "each flag is a bit in the order of the names, and a bool that is false is no flag");
    cli_check((map->bits[0] == 1u) && (map->bits[1] == 0u) && (map->bits[4] == 3u) && (map->bits[8] == 0u),
              "each place takes the bits of the tiles of each layer at it");
    static const unsigned char rows[12] = {1u, 0u, 1u, 0u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u};
    static const unsigned char columns[12] = {1u, 1u, 0u, 0u, 1u, 0u, 1u, 1u, 0u, 0u, 1u, 0u};
    cli_check(same(map->solid, rows, 12u) && same(map->solid_down, columns, 12u) && (map->tiles.columns == 4u) &&
                  (map->tiles.rows == 3u) && (map->tiles.width == REDDO2D_FIXED(16)) &&
                  (map->tiles.height == REDDO2D_FIXED(16)),
              "the flag solid fills the grid of solid tiles by rows and by columns");
    cli_check(animations_read(map), "an animated tile of TMX and of TSX has its frames, and its gid has the animation");
    cli_check((EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = 6u) == 1u) &&
                  (EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map,
                              .gid = 3u | REDDO2D_MAP_FLIP_ACROSS) == 0u) &&
                  (EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = 0u) == REDDO2D_NONE) &&
                  (EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = 7u) == REDDO2D_NONE),
              "a gid finds its tileset without its flips, and the gid 0 or a gid past each tileset finds none");
}

static void tmj_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of(&s_twin, s_tmj, &line) == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_map.tileset_read, Reddo2dMapCfg, .map = &s_twin, .tileset = 1u, .text = s_tsj,
                              .length = length_of(s_tsj), .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_twin, .owner = g_view_owner,
                              .line_out = &line) == REDDO2D_READ),
              "a TMJ map, its TSJ tileset and its finish read");
    const Reddo2dMap *const twin = &s_twin;
    int layers = (twin->layers_count == s_map.layers_count);
    for (unsigned int at = 0u; layers && (at < twin->layers_count); at += 1u)
    {
        const Reddo2dMapLayer *const one = &s_map.layers[at];
        const Reddo2dMapLayer *const two = &twin->layers[at];
        layers = same(one->name, two->name, REDDO2D_CHAIN_BYTES) && (one->kind == two->kind) &&
                 (one->offset_x == two->offset_x) && (one->parallax_x == two->parallax_x) &&
                 (one->opacity == two->opacity) && (one->first == two->first) && (one->count == two->count) &&
                 same(one->image, two->image, REDDO2D_MAP_PATH_BYTES);
    }
    int objects = (twin->objects_count == s_map.objects_count);
    for (unsigned int at = 0u; objects && (at < twin->objects_count); at += 1u)
    {
        const Reddo2dMapObject *const one = &s_map.objects[at];
        const Reddo2dMapObject *const two = &twin->objects[at];
        objects = same(one->type, two->type, REDDO2D_CHAIN_BYTES) && (one->x == two->x) && (one->y == two->y) &&
                  (one->width == two->width) && (one->gid == two->gid);
    }
    cli_check(layers && objects, "the layers and the objects of TMJ are those of TMX");
    cli_check(same(twin->gids, s_map.gids, EMBED_SIZEOF(embed_u32) * 24u) &&
                  same(twin->bits, s_map.bits, EMBED_SIZEOF(embed_u32) * 12u) && same(twin->solid, s_map.solid, 12u) &&
                  same(twin->names, s_map.names, EMBED_SIZEOF(twin->names)),
              "the gids, the bits and the solid tiles of TMJ are those of TMX");
    cli_check(animations_read(twin), "an animated tile of TMJ and of TSJ has its frames, and its gid the animation");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_twin, .owner = g_view_owner);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
}

// The read of a map of 4 by 3 with one layer of the base64 `data` in the compression `compression`. The answer is
// whether it reads, with the gids of the front layer
static int base64_read(const char *compression, const char *data)
{
    static char text[1024];
    static const char head[] =
        "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"16\" tileheight=\"16\">"
        "<layer name=\"l\" width=\"4\" height=\"3\"><data encoding=\"base64\" compression=\"";
    const char *const parts[5] = {head, compression, "\">", data, "</data></layer></map>"};
    unsigned int at = 0u;
    for (unsigned int part = 0u; part < 5u; part += 1u)
    {
        const char *const piece = parts[part];
        const unsigned int length = length_of(piece);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text + at, .src = piece, .bytes = length);
        at += length;
    }
    text[at] = '\0';
    unsigned int line = 0u;
    const int read = (read_of(&s_map, text, &line) == REDDO2D_READ) && same(s_map.gids, s_front, EMBED_SIZEOF(s_front));
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return read;
}

static void base64_checked(void)
{
    cli_check(base64_read("", "AAAAAAAAAAADAACAAAAAAAUAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAA"),
              "base64 data with no compression reads");
    cli_check(base64_read("zlib", "eJxjYIAAZgaGBhDNCuVjAywMDAwAE9gAjQ=="), "base64 data in zlib reads");
    cli_check(base64_read("gzip", "H4sIAAAAAAAC/2NggABmBoYGEM3KgBuwMDAwAACgYgZwMAAAAA=="), "base64 data in gzip reads");
    cli_check(base64_read("zstd", "KLUv/SAwtQAAYAAAAwAAgAUABAAAAAMAOMMsjGAACw=="), "base64 data in zstd reads");
}

// Whether the map `text` reads and finishes with the orientation `orientation`, the side `side`, and the stagger on x
// and the index `even` as `across` and `even`. The call gives back the map
static int grid_reads(const char *text, unsigned int orientation, unsigned int side, unsigned int across,
                      unsigned int even)
{
    unsigned int line = 0u;
    const int read = (read_of(&s_map, text, &line) == REDDO2D_READ) &&
                     (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner,
                                 .line_out = &line) == REDDO2D_READ) &&
                     (s_map.orientation == orientation) && (s_map.hex_side == side) && (s_map.stagger_x == across) &&
                     (s_map.stagger_even == even);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return read;
}

static void orientations_checked(void)
{
    static const char hexagonal[] = "<map orientation=\"hexagonal\" width=\"4\" height=\"3\" tilewidth=\"16\" "
                                    "tileheight=\"16\" hexsidelength=\"8\" staggeraxis=\"x\" staggerindex=\"even\"/>";
    static const char hexagonal_json[] =
        "{\"orientation\": \"hexagonal\", \"width\": 4, \"height\": 3, \"tilewidth\": 16, \"tileheight\": 16,\n"
        " \"hexsidelength\": 8, \"staggeraxis\": \"x\", \"staggerindex\": \"even\", \"layers\": []}";
    cli_check(grid_reads(hexagonal, REDDO2D_MAP_HEXAGONAL, 8u, 1u, 1u),
              "a hexagonal map reads with its side, its axis and its index");
    cli_check(grid_reads(hexagonal_json, REDDO2D_MAP_HEXAGONAL, 8u, 1u, 1u),
              "a hexagonal map in TMJ reads as the same map in TMX");
    cli_check(grid_reads("<map orientation=\"isometric\" width=\"4\" height=\"3\" tilewidth=\"32\" tileheight=\"16\"/>",
                         REDDO2D_MAP_ISOMETRIC, 0u, 0u, 0u),
              "an isometric map reads");
    cli_check(grid_reads("<map orientation=\"staggered\" width=\"4\" height=\"3\" tilewidth=\"32\" tileheight=\"16\"/>",
                         REDDO2D_MAP_STAGGERED, 0u, 0u, 0u),
              "a staggered map that gives no axis and no index staggers on y, and its odd rows move");
    cli_check(grid_reads("<map orientation=\"staggered\" width=\"4\" height=\"3\" tilewidth=\"32\" tileheight=\"16\" "
                         "staggeraxis=\"y\" staggerindex=\"odd\"/>",
                         REDDO2D_MAP_STAGGERED, 0u, 0u, 0u),
              "the axis y and the index odd are those of a map that gives none");
    cli_check(grid_reads("<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"1\" tileheight=\"1\"/>",
                         REDDO2D_MAP_ORTHOGONAL, 0u, 0u, 0u) &&
                  grid_reads("<map width=\"4\" height=\"3\" tilewidth=\"1\" tileheight=\"1\"/>", REDDO2D_MAP_ORTHOGONAL,
                             0u, 0u, 0u),
              "a map with no orientation is orthogonal, and its tile can be 1 pixel wide and high");
}

// whether the map `text` reads with the order `order` of the draw of its tiles
static int order_reads(const char *text, unsigned int order)
{
    unsigned int line = 0u;
    const int read = (read_of(&s_map, text, &line) == REDDO2D_READ) && (s_map.render_order == order);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return read;
}

// a map of one cell with the attribute `order`
#define CHECK_ORDER(order) "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\" " order "/>"

static void orders_checked(void)
{
    cli_check(order_reads(CHECK_ORDER("renderorder=\"right-down\""), REDDO2D_MAP_RIGHT_DOWN) &&
                  order_reads(CHECK_ORDER("renderorder=\"right-up\""), REDDO2D_MAP_RIGHT_UP) &&
                  order_reads(CHECK_ORDER("renderorder=\"left-down\""), REDDO2D_MAP_LEFT_DOWN) &&
                  order_reads(CHECK_ORDER("renderorder=\"left-up\""), REDDO2D_MAP_LEFT_UP),
              "each order of the draw of Tiled reads");
    cli_check(order_reads("{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"renderorder\": "
                          "\"left-up\", \"layers\": []}",
                          REDDO2D_MAP_LEFT_UP),
              "the order of the draw reads from a map in TMJ");
    cli_check(order_reads(CHECK_ORDER(""), REDDO2D_MAP_RIGHT_DOWN) &&
                  order_reads(CHECK_ORDER("renderorder=\"spiral\""), REDDO2D_MAP_RIGHT_DOWN),
              "a map with no order, or with a word that Tiled does not have, draws to the right and then down");
}

// A layer with a tint in a group with a tint, then a layer with none, in TMX and in TMJ. The tint of the first is
// 128, 255, 128, 64 times 255, 128, 128, 128, each product over 255
static void tints_checked(void)
{
    static const char *const texts[2] = {
        "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><group tintcolor=\"#808080\">"
        "<layer tintcolor=\"#80ff8040\"/></group><imagelayer/></map>",
        "{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": [\n"
        " {\"type\": \"group\", \"tintcolor\": \"#808080\", \"layers\": [\n"
        "  {\"type\": \"tilelayer\", \"tintcolor\": \"#80ff8040\", \"data\": [0]}]},\n"
        " {\"type\": \"imagelayer\"}]}"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        unsigned int line = 0u;
        cli_check((read_of(&s_map, texts[at], &line) == REDDO2D_READ) && (s_map.layers[0].tint == 0x80804020u) &&
                      (s_map.layers[1].tint == 0xffffffffu),
                  "a layer multiplies its tint by the tint of its group, and a layer with no tint is white");
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    }
}

// The offset of the tiles of a tileset in the map file, in TMX and in TMJ. Then the tileset of a file of its own, in
// TSX and in TSJ. A tileset that gives no offset has 0 and 0
static void offsets_checked(void)
{
    static const char *const maps[2] = {
        "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">"
        "<tileset firstgid=\"1\" tilecount=\"1\"><tileoffset x=\"3\" y=\"-4\"/></tileset>"
        "<tileset firstgid=\"2\" tilecount=\"1\"/><tileset firstgid=\"3\" source=\"own\"/></map>",
        "{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": [], \"tilesets\": [\n"
        " {\"firstgid\": 1, \"tilecount\": 1, \"tileoffset\": {\"x\": 3, \"y\": -4}},\n"
        " {\"firstgid\": 2, \"tilecount\": 1}, {\"firstgid\": 3, \"source\": \"own\"}]}"};
    static const char *const own[2] = {"<tileset tilecount=\"1\"><tileoffset x=\"-1.5\"/></tileset>",
                                       "{\"tilecount\": 1, \"tileoffset\": {\"x\": -1.5}}"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        unsigned int line = 0u;
        cli_check((read_of(&s_map, maps[at], &line) == REDDO2D_READ) &&
                      (s_map.tilesets[0].offset_x == REDDO2D_FIXED(3)) &&
                      (s_map.tilesets[0].offset_y == REDDO2D_FIXED(-4)) && (s_map.tilesets[1].offset_x == 0) &&
                      (s_map.tilesets[1].offset_y == 0),
                  "a tileset has the offset of its tiles, 0 where it gives none");
        cli_check(
            (EMBED_CALL(reddo2d_map.tileset_read, Reddo2dMapCfg, .map = &s_map, .tileset = 2u, .text = own[at],
                        .length = length_of(own[at]), .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
                (s_map.tilesets[2].offset_x == (REDDO2D_FIXED(-3) / 2)) && (s_map.tilesets[2].offset_y == 0),
            "a tileset of its own file has the offset of its tiles");
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    }
}

// Three animations of one tileset, each with its first frame after the frames of the one before it. The time of an
// animation is 0 where a frame has a duration of 0. An animation with no frame is no animation
static void animations_checked(void)
{
    static const char *const maps[2] = {
        "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><tileset firstgid=\"1\" tilecount=\"5\">"
        "<tile id=\"0\"><animation/></tile>"
        "<tile id=\"1\"><animation><frame tileid=\"1\" duration=\"10\"/></animation></tile>"
        "<tile id=\"4\"><animation><frame tileid=\"0\" duration=\"10\"/><frame tileid=\"2\" duration=\"0\"/>"
        "<frame tileid=\"3\" duration=\"10\"/></animation></tile>"
        "<tile id=\"3\"><animation><frame tileid=\"4\" duration=\"7\"/><frame tileid=\"0\" duration=\"8\"/>"
        "</animation></tile></tileset></map>",
        "{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": [], \"tilesets\": [\n"
        " {\"firstgid\": 1, \"tilecount\": 5, \"tiles\": [{\"id\": 0, \"animation\": []},\n"
        "  {\"id\": 1, \"animation\": [{\"tileid\": 1, \"duration\": 10}]},\n"
        "  {\"id\": 4, \"animation\": [{\"tileid\": 0, \"duration\": 10}, {\"tileid\": 2, \"duration\": 0},\n"
        "   {\"tileid\": 3, \"duration\": 10}]},\n"
        "  {\"id\": 3, \"animation\": [{\"tileid\": 4, \"duration\": 7}, {\"tileid\": 0, \"duration\": 8}]}]}]}"};
    static const Reddo2dMapAnimation animations[3] = {{1u, 0u, 1u, 10u}, {4u, 1u, 3u, 0u}, {3u, 4u, 2u, 15u}};
    static const embed_u32 gids[6] = {0u, 0u, 1u, 0u, 3u, 2u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        unsigned int line = 0u;
        cli_check((read_of(&s_map, maps[at], &line) == REDDO2D_READ) &&
                      (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner,
                                  .line_out = &line) == REDDO2D_READ) &&
                      (s_map.tilesets[0].animations_count == 3u) && (s_map.tilesets[0].frames_count == 6u) &&
                      same(s_map.tilesets[0].animations, animations, EMBED_SIZEOF(animations)) &&
                      same(s_map.gid_animation, gids, EMBED_SIZEOF(gids)),
                  "each animation has its place, its frames and its time, and one with no frame is none");
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    }
}

// An isometric map of 1 by 1 with 2 layers. Its tile 1 is solid, and its second layer, at the line 4, holds `gid`
#define CHECK_SOLID(gid)                                                                                               \
    "<map orientation=\"isometric\" width=\"1\" height=\"1\" tilewidth=\"16\" tileheight=\"8\">\n"                     \
    "<tileset firstgid=\"1\" tilecount=\"2\"><tile id=\"1\"><properties>"                                              \
    "<property name=\"solid\" type=\"bool\" value=\"true\"/></properties></tile></tileset>\n"                          \
    "<layer><data encoding=\"csv\">1</data></layer>\n"                                                                 \
    "<layer><data encoding=\"csv\">" gid "</data></layer></map>"

static void solids_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of(&s_map, CHECK_SOLID("2"), &line) == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner,
                              .line_out = &line) == REDDO2D_UNKNOWN) &&
                  (line == 4u),
              "an isometric map with a solid tile does not finish, at the line of the layer that holds the tile");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(grid_reads(CHECK_SOLID("1"), REDDO2D_MAP_ISOMETRIC, 0u, 0u, 0u),
              "an isometric map finishes where no layer holds the solid tile of its tileset");
}

// the answer of the read of `text`, and whether its line is `line`
static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    const unsigned int read = read_of(&s_map, text, &at);
    return (read == answer) && (at == line) && (s_map.cells[0] == EMBED_NULL);
}

// a map whose tileset of 2 tiles has an animation of the tile `id`, with the frames `frames` at the line 3
#define CHECK_FRAMES(id, frames)                                                                                       \
    "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><tileset firstgid=\"1\" tilecount=\"2\">\n"        \
    "<tile id=\"" id "\"><animation>\n" frames "</animation></tile></tileset></map>"

static void frames_refused(void)
{
    cli_check(refused(CHECK_FRAMES("0", "<frame tileid=\"2\" duration=\"9\"/>"), REDDO2D_RANGE, 3u) &&
                  refused(CHECK_FRAMES("2", "<frame tileid=\"0\" duration=\"9\"/>"), REDDO2D_RANGE, 2u) &&
                  refused("{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"tilesets\": [\n"
                          " {\"firstgid\": 1, \"tilecount\": 2, \"tiles\": [{\"id\": 0, \"animation\": [\n"
                          "  {\"tileid\": 2, \"duration\": 9}]}]}]}",
                          REDDO2D_RANGE, 3u),
              "a frame or an animated tile past the tiles of its tileset is past its bounds");
    cli_check(refused(CHECK_FRAMES("0", "<frame tileid=\"0\" duration=\"-1\"/>"), REDDO2D_RANGE, 3u) &&
                  refused(CHECK_FRAMES("0", "<frame tileid=\"0\" duration=\"4000000000\"/>\n"
                                            "<frame tileid=\"1\" duration=\"4000000000\"/>"),
                          REDDO2D_RANGE, 4u) &&
                  refused(CHECK_FRAMES("0", "<frame tileid=\"0\" duration=\"long\"/>"), REDDO2D_NUMBER, 3u),
              "a duration below 0, no number, or whose sum passes 32 bits is refused at the line of its frame");
}

static void refusals_checked(void)
{
    cli_check(refused("hello", REDDO2D_MARKUP, 0u), "a file that is not XML or JSON is no map");
    cli_check(refused("{\"width\": }", REDDO2D_MARKUP, 1u), "a JSON name with no value is no map");
    cli_check(refused("{\"layers\": [1, ]}", REDDO2D_MARKUP, 1u),
              "a JSON array with a comma before its close is no map");
    cli_check(refused("<tileset/>", REDDO2D_MARKUP, 0u), "a file with no map element is no map");
    cli_check(refused("<map orientation=\"oblique\" width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"/>",
                      REDDO2D_UNKNOWN, 1u),
              "an oblique map is refused");
    cli_check(refused("<map orientation=\"staggered\" width=\"1\" height=\"1\" tilewidth=\"1\" tileheight=\"8\"/>",
                      REDDO2D_RANGE, 1u),
              "a staggered map whose tile is 1 pixel wide has a cell with no width, and it is refused");
    cli_check(refused("<map orientation=\"hexagonal\" width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"\n"
                      " hexsidelength=\"4097\"/>",
                      REDDO2D_RANGE, 1u),
              "a side of a hexagon past 4096 pixels is past its bounds");
    cli_check(refused("<map orientation=\"hexagonal\" width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"\n"
                      " hexsidelength=\"long\"/>",
                      REDDO2D_NUMBER, 1u),
              "a side of a hexagon that is no number is refused");
    cli_check(
        refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\" infinite=\"1\"/>", REDDO2D_UNKNOWN, 1u),
        "an infinite map is refused");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"0\"/>", REDDO2D_RANGE, 1u),
              "a tile with no height is past its bounds");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"0\" tileheight=\"8\"/>", REDDO2D_RANGE, 1u),
              "a tile with no width is past its bounds");
    cli_check(
        refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n<layer tintcolor=\"red\"/></map>",
                REDDO2D_NUMBER, 2u) &&
            refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                    "<layer tintcolor=\"#ff80\"/></map>",
                    REDDO2D_NUMBER, 2u) &&
            refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                    "<layer tintcolor=\"ffff8040\"/></map>",
                    REDDO2D_NUMBER, 2u),
        "a tint that is no color of 6 or 8 digits after a # is refused at its line");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n<tileset firstgid=\"1\">\n"
                      "<tileoffset x=\"wide\"/></tileset></map>",
                      REDDO2D_NUMBER, 3u) &&
                  refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n<tileset firstgid=\"1\">\n"
                          "<tileoffset y=\"40000\"/></tileset></map>",
                          REDDO2D_RANGE, 3u),
              "an offset of the tiles that is no number, or past 32767 pixels, is refused at its line");
    cli_check(refused("<map width=\"2\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n<layer>\n"
                      "<data encoding=\"csv\">1</data></layer></map>",
                      REDDO2D_RANGE, 3u),
              "data of another count of tiles is refused at its line");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><layer>"
                      "<data encoding=\"base64\">@@@@</data></layer></map>",
                      REDDO2D_NUMBER, 1u),
              "base64 that does not decode is refused");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><layer>"
                      "<data encoding=\"base64\" compression=\"lz4\">AAAAAA==</data></layer></map>",
                      REDDO2D_UNKNOWN, 1u),
              "a compression that Tiled does not write is refused");
    cli_check(refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n<layer name=\""
                      "a.name.that.runs.past.the.bytes.of.a.chain.of.reddo2d.and.so.is.refused.here."
                      "a.name.that.runs.past.the.bytes.of.a.chain.of.reddo2d.and.so.is.refused.here."
                      "a.name.that.runs.past.the.bytes.of.a.chain.of.reddo2d.and.so.is.refused.here."
                      "a.name.that.runs.past.the.bytes.of.a.chain.of.reddo2d.and.so.is.refused.here\"/></map>",
                      REDDO2D_TEXT_LONG, 2u),
              "a name past the bytes of a chain is refused");
    cli_check(refused("{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8,\n \"layers\": "
                      "[{\"type\": \"tilelayer\", \"data\": [1, 2]}]}",
                      REDDO2D_RANGE, 2u),
              "a TMJ layer of another count of tiles is refused at its line");
    unsigned int line = 0u;
    cli_check(
        (read_of(&s_map, "<map width=\"2\" height=\"3\" tilewidth=\"16\" tileheight=\"8\"/>", &line) == REDDO2D_READ) &&
            (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner, .line_out = &line) ==
             REDDO2D_READ) &&
            (s_map.tile_width == 16u) && (s_map.tile_height == 8u) && (s_map.tiles.width == REDDO2D_FIXED(16)) &&
            (s_map.tiles.height == REDDO2D_FIXED(8)),
        "a map with tiles of 16 by 8 reads");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(
        (read_of(&s_map,
                 "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                 "<tileset firstgid=\"1\" tilecount=\"4\"/>\n<layer><data encoding=\"csv\">9</data></layer></map>",
                 &line) == REDDO2D_READ) &&
            (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner, .line_out = &line) ==
             REDDO2D_READ) &&
            (line == 0u) && (s_map.gids[0] == 9u) && (s_map.bits[0] == 0u) &&
            (EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = &s_map, .gid = 9u) == REDDO2D_NONE),
        "a map with a gid past its last tileset finishes, and the tile has no tileset and no flag");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
}

// a map of 1 by 1 whose object layer, at the line 2, has the attributes `keys`
#define CHECK_KEYS(keys)                                                                                               \
    "<map width=\"1\" height=\"1\" tilewidth=\"16\" tileheight=\"16\">\n <objectgroup " keys "/>\n</map>\n"

// whether the first layer of the map `text` has the opacity `opacity` and the offset `offset_x`, each in 16.16
static int layer_reads(const char *text, embed_i32 opacity, embed_i32 offset_x)
{
    unsigned int line = 0u;
    const int read = (read_of(&s_map, text, &line) == REDDO2D_READ) && (s_map.layers[0].opacity == opacity) &&
                     (s_map.layers[0].offset_x == offset_x);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return read;
}

// The opacity 0.5 is 32768 in 16.16, and the offset 10 is 655360. An opacity of 1 over 3 is 21845 at the nearest
static void numbers_checked(void)
{
    cli_check(layer_reads(CHECK_KEYS("opacity=\"5e-01\" offsetx=\"1e1\""), 32768, 655360) &&
                  layer_reads(CHECK_KEYS("opacity=\"+.5\" offsetx=\"1.E+1\""), 32768, 655360),
              "a number with an exponent reads");
    cli_check(layer_reads("{\"width\": 1e0, \"height\": 1, \"tilewidth\": 16, \"tileheight\": 1.6e1, \"layers\": [\n"
                          " {\"type\": \"objectgroup\", \"opacity\": 5E-01, \"offsetx\": 1e+1}]}",
                          32768, 655360),
              "a number of TMJ with an exponent reads");
    cli_check(layer_reads(CHECK_KEYS("opacity=\"0.33333333333333333333333333333333333333333333333333"
                                     "333333333333333333333333333333\""),
                          21845, 0),
              "a number with 80 digits after its point reads");
    cli_check(refused(CHECK_KEYS("opacity=\"1e\""), REDDO2D_NUMBER, 2u) &&
                  refused(CHECK_KEYS("opacity=\"\""), REDDO2D_NUMBER, 2u) &&
                  refused(CHECK_KEYS("opacity=\" 1\""), REDDO2D_NUMBER, 2u) &&
                  refused(CHECK_KEYS("opacity=\"1 \""), REDDO2D_NUMBER, 2u) &&
                  refused(CHECK_KEYS("opacity=\"0x1\""), REDDO2D_NUMBER, 2u) &&
                  refused(CHECK_KEYS("opacity=\"nan\""), REDDO2D_NUMBER, 2u),
              "an exponent with no digits, an empty value, a blank and a word are each no number");
    cli_check(refused(CHECK_KEYS("offsetx=\"1e999\""), REDDO2D_RANGE, 2u) &&
                  refused(CHECK_KEYS("parallaxx=\"-1e999\""), REDDO2D_RANGE, 2u) &&
                  refused("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\"><group parallaxx=\"1e300\">"
                          "<group parallaxx=\"1e300\">\n<objectgroup parallaxx=\"0\"/></group></group></map>",
                          REDDO2D_RANGE, 2u),
              "a number past those of a double, and a product of parallaxes past them, are past their bounds");
    unsigned int line = 0u;
    cli_check((read_of(&s_map,
                       "{\"width\": 2, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8,\n"
                       " \"layers\": [{\"type\": \"tilelayer\", \"data\": [2e1, 4294967295]}]}",
                       &line) == REDDO2D_READ) &&
                  (s_map.gids[0] == 20u) && (s_map.gids[1] == 0xffffffffu),
              "a gid of TMJ with an exponent reads, and so does the greatest gid with its flips");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
}

// the groups of the map of groups_checked, one in the other, and the bytes of its text
#define CHECK_GROUPS 100u
#define CHECK_GROUPS_BYTES 8192u

// Groups one in the other, each with an offset of 1. The last one has an object layer
static void groups_checked(void)
{
    static char text[CHECK_GROUPS_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": [");
    for (unsigned int group = 0u; group < CHECK_GROUPS; group += 1u)
    {
        mmgr_line_put(&line, "{\"type\": \"group\", \"offsetx\": 1, \"layers\": [\n");
    }
    mmgr_line_put(&line, "{\"type\": \"objectgroup\"}");
    for (unsigned int group = 0u; group < CHECK_GROUPS; group += 1u)
    {
        mmgr_line_put(&line, "], \"visible\": true}");
    }
    mmgr_line_put(&line, "]}");
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    unsigned int refusal = 0u;
    cli_check((mmgr_line_finish(&line) != 0u) && (read_of(&s_map, text, &refusal) == REDDO2D_READ) &&
                  (s_map.layers_count == 1u) && (s_map.layers[0].offset_x == REDDO2D_FIXED(100)) &&
                  (s_map.layers[0].line == (CHECK_GROUPS + 1u)),
              "a TMJ map of 100 groups, one in the other, reads, and its layer takes the offset of each");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of the groups goes back");
    cli_check(refused("{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8, \"layers\": [\n"
                      " {\"type\": \"group\"}, {\"type\": \"group\", \"layers\": 1},\n"
                      " {\"type\": \"group\", \"layers\": []}, {\"type\": \"shape\"}]}",
                      REDDO2D_UNKNOWN, 3u) &&
                  (mmgr_owner_in_use(g_view_owner) == before),
              "a group with no layers holds none, and a layer of no type of Tiled is refused at its line");
}

// the three bytes of the mark that an editor can put before a text in UTF-8
#define CHECK_MARK "\xef\xbb\xbf"

// A map in TMX and in TMJ after the mark. The lines of a refusal are those of the text with no mark
static void marks_checked(void)
{
    cli_check(layer_reads(CHECK_MARK CHECK_KEYS("opacity=\"0.5\" offsetx=\"10\""), 32768, 655360) &&
                  layer_reads(CHECK_MARK "\n{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8,\n"
                                         " \"layers\": [{\"type\": \"objectgroup\", \"opacity\": 0.5, "
                                         "\"offsetx\": 10}]}",
                              32768, 655360),
              "a TMX map and a TMJ map read after a byte order mark");
    cli_check(refused(CHECK_MARK CHECK_KEYS("opacity=\"2\""), REDDO2D_RANGE, 2u) &&
                  refused(CHECK_MARK "{\"width\": 1, \"height\": 1, \"tilewidth\": 8, \"tileheight\": 8,\n"
                                     " \"layers\": [\n{\"type\": \"objectgroup\", \"opacity\": 2}]}",
                          REDDO2D_RANGE, 3u) &&
                  refused(CHECK_MARK "{\"width\": 1,\n \"height\": }", REDDO2D_MARKUP, 2u),
              "a refusal after a byte order mark has the line of the text with no mark");
    cli_check(refused(CHECK_MARK, REDDO2D_MARKUP, 0u) && refused("\xef\xbb{}", REDDO2D_MARKUP, 0u) &&
                  refused(CHECK_MARK CHECK_MARK "{}", REDDO2D_MARKUP, 0u),
              "a file of the mark alone, a part of the mark and two marks are no map");
}

// The TMX and the TMJ of the first two checks, each cut at each of its lengths. A cut that takes the blanks of the end
// alone reads. The count of the cells in use stays
static void cuts_checked(void)
{
    static const char *const texts[2] = {s_tmx, s_tmj};
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int length = length_of(texts[at]);
        unsigned int refusals = 0u;
        unsigned int kept = 0u;
        for (unsigned int size = 0u; size < length; size += 1u)
        {
            unsigned int line = 0u;
            const unsigned int answer = EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = texts[at], .length = size,
                                                   .map = &s_map, .owner = g_view_owner, .line_out = &line);
            EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
            refusals += (answer != REDDO2D_READ) ? 1u : 0u;
            kept += (mmgr_owner_in_use(g_view_owner) == before) ? 1u : 0u;
        }
        cli_check((refusals == (length - 1u)) && (kept == length),
                  "each cut of a map is a refusal but that of its last line end, and each cell goes back");
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    tmx_checked();
    tmj_checked();
    base64_checked();
    orientations_checked();
    orders_checked();
    solids_checked();
    tints_checked();
    offsets_checked();
    animations_checked();
    frames_refused();
    refusals_checked();
    numbers_checked();
    groups_checked();
    marks_checked();
    cuts_checked();
    return cli_on_check();
}
