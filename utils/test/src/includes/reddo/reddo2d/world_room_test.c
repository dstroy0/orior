// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_room_test.c: the check of the rooms of a world. The first map of a game is the first room, with its size and
// the objects of its object layers. An instance over a tile with a flag runs its tile event, and one with a scale
// of 0 runs none. A tile can be wider than high. The size of a room goes by the grid of its map, and a tile event by
// the diamond or the hexagon of the cell.
//
// A move to the next room ends each instance with no destroy event, and the next room comes with its own objects. A
// layer moves by its speed in each step, and a new room puts each layer back. Last, the begin refuses a map with an
// object of no type that the game knows, and a map too large for a room
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the game, at the alignment of a double
static double s_cell[1u << 16u];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;
static Reddo2dMap s_one;
static Reddo2dMap s_two;
static Reddo2dMap s_other;
static Reddo2dMap s_solid;

static const char s_text[] = "game rooms\n"
                             "view 64 48\n"
                             "atlas a a.atlas\n"
                             "map one one.tmx\n"
                             "map two two.tmx\n"
                             "object hero sprite_index a.hero\n"
                             "object coin sprite_index a.coin\n"
                             "variable hero health 3\n"
                             "tile.hero.spike self.health.add(-1)\n"
                             "key.Right.down hero.x.add(px 30)\n"
                             "step.hero self.x.above(px 40) room.goto(two)\n"
                             "destroy.coin game.end\n"
                             "create layer.ground.hspeed.set(px 2)\n"
                             "create layer.sky.vspeed.set(px 1)\n"
                             "step layer.ground.hspeed.add(px 1)\n";

// a room of 4 by 3 tiles of 16 pixels, with a spike at the column 1 of the row 1, and three objects
static const char s_one_text[] =
    "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"16\" tilecount=\"2\" columns=\"2\">\n"
    "  <tile id=\"1\"><properties><property name=\"spike\" type=\"bool\" value=\"true\"/></properties></tile>\n"
    " </tileset>\n"
    " <layer name=\"ground\" width=\"4\" height=\"3\"><data encoding=\"csv\">1,1,1,1,1,2,1,1,1,1,1,1</data></layer>\n"
    " <objectgroup name=\"things\">\n"
    "  <object name=\"start\" type=\"hero\" x=\"16\" y=\"16\"/>\n"
    "  <object type=\"coin\" x=\"48\" y=\"16\"/>\n"
    "  <object name=\"note\" x=\"0\" y=\"0\"/>\n"
    " </objectgroup>\n"
    "</map>\n";

// a room of 4 by 3 tiles of 16 by 8 pixels, with a spike at the column 1 of the row 1, and the hero
static const char s_flat_text[] =
    "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"16\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">\n"
    "  <tile id=\"1\"><properties><property name=\"spike\" type=\"bool\" value=\"true\"/></properties></tile>\n"
    " </tileset>\n"
    " <layer name=\"ground\" width=\"4\" height=\"3\"><data encoding=\"csv\">1,1,1,1,1,2,1,1,1,1,1,1</data></layer>\n"
    " <objectgroup><object type=\"hero\" x=\"16\" y=\"16\"/></objectgroup>\n"
    "</map>\n";

// a room with the grid `grid` of 2 by 2 tiles of 16 by 8 pixels, with a spike at the column 1 of the row 1, and the
// hero
#define ROOM_SLANTED(grid)                                                                                             \
    "<map " grid " width=\"2\" height=\"2\" tilewidth=\"16\" tileheight=\"8\">\n"                                      \
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">\n"           \
    "  <tile id=\"1\"><properties><property name=\"spike\" type=\"bool\" value=\"true\"/></properties></tile>\n"       \
    " </tileset>\n"                                                                                                    \
    " <layer name=\"ground\" width=\"2\" height=\"2\"><data encoding=\"csv\">1,1,1,2</data></layer>\n"                 \
    " <objectgroup><object type=\"hero\" x=\"16\" y=\"4\"/></objectgroup>\n"                                           \
    "</map>\n"

// a room of 8 by 2 tiles with the hero alone
static const char s_two_text[] =
    "<map orientation=\"orthogonal\" width=\"8\" height=\"2\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <objectgroup><object type=\"hero\" x=\"8\" y=\"8\"/></objectgroup>\n"
    "</map>\n";

// the game of a solid hero, and a room of 4 by 3 tiles whose row 1 is solid
static const char s_solid_text[] = "game solid\n"
                                   "view 64 48\n"
                                   "atlas a a.atlas\n"
                                   "map one one.tmx\n"
                                   "map two two.tmx\n"
                                   "object hero sprite_index a.hero solid true\n"
                                   "object coin sprite_index a.coin\n";
static const char s_solid_map[] =
    "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"16\" tilecount=\"2\" columns=\"2\">\n"
    "  <tile id=\"1\"><properties><property name=\"solid\" type=\"bool\" value=\"true\"/></properties></tile>\n"
    " </tileset>\n"
    " <layer name=\"ground\" width=\"4\" height=\"3\"><data encoding=\"csv\">1,1,1,1,2,2,2,2,1,1,1,1</data></layer>\n"
    " <objectgroup><object type=\"hero\" x=\"8\" y=\"8\"/></objectgroup>\n"
    "</map>\n";

// a map with an object of a type that the game does not know, at its line 3
static const char s_unknown_text[] = "<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
                                     " <objectgroup>\n"
                                     "  <object type=\"dragon\" x=\"0\" y=\"0\"/>\n"
                                     " </objectgroup>\n"
                                     "</map>\n";

// a map of 3000 tiles of 16 pixels across, past 32767 pixels
static const char s_wide_text[] = "<map width=\"3000\" height=\"1\" tilewidth=\"16\" tileheight=\"16\"/>\n";

// a map of 3000 tiles of 16 pixels down, past 32767 pixels. Its tiles are 8 pixels wide
static const char s_high_text[] = "<map width=\"1\" height=\"3000\" tilewidth=\"8\" tileheight=\"16\"/>\n";

// the sprites of the game in the order of their names, each 8 pixels across
static const Reddo2dSprite s_sprites[2] = {
    {"a.coin", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4)},
    {"a.hero", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4)},
};

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the game text `text` read: the answer
static unsigned int game_of(const char *text)
{
    Reddo2dGameCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length_of(text),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = &s_game,
                      .owner = g_view_owner, .line_out = &line);
}

// the map text `text` read into `map` and finished: the answer
static unsigned int map_of(Reddo2dMap *map, const char *text)
{
    unsigned int line = 0u;
    const unsigned int read = EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = text, .length = length_of(text),
                                         .map = map, .owner = g_view_owner, .line_out = &line);
    return (read == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = map, .owner = g_view_owner, .line_out = &line)
               : read;
}

// the world begun in the maps `first` and `second`, with the line of a refusal into `line`: the answer
static unsigned int begun(const Reddo2dMap *first, const Reddo2dMap *second, unsigned int *line)
{
    static const Reddo2dMap *s_maps[2];
    s_maps[0] = first;
    s_maps[1] = second;
    return EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game, .sprites = s_sprites,
                      .sprites_count = 2u, .maps = s_maps, .line_out = line);
}

// the first row of the world whose object is `object`, REDDO2D_NONE where none
static unsigned int row_of(const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = object));
    for (unsigned int row = 0u; row < s_world.count; row += 1u)
    {
        if (s_world.object[row] == index)
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

static void rooms_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of(s_text) == REDDO2D_READ) && (map_of(&s_one, s_one_text) == REDDO2D_READ) &&
                  (map_of(&s_two, s_two_text) == REDDO2D_READ),
              "the game and its two maps read");
    cli_check(begun(&s_one, &s_two, &line) == REDDO2D_READ, "the world begins in its first map");
    const unsigned int hero = row_of("hero");
    cli_check((s_world.room == 0u) && (s_world.room_width == REDDO2D_FIXED(64)) &&
                  (s_world.room_height == REDDO2D_FIXED(48)) && (s_world.tiles == &s_one.tiles),
              "the room takes the size and the solid tiles of its map");
    cli_check((s_world.count == 2u) && (hero != REDDO2D_NONE) && (s_world.x[hero] == REDDO2D_FIXED(16)) &&
                  (row_of("coin") != REDDO2D_NONE) && (s_world.variable[0][hero] == REDDO2D_FIXED(3)),
              "each object of the map whose type names an object comes as an instance, and one of no type does not");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    cli_check(s_world.variable[0][hero] == REDDO2D_FIXED(2), "an instance over a spike runs its tile event");
    cli_check((s_world.layer_hspeed[0] == REDDO2D_FIXED(3)) && (s_world.layer_x[0] == REDDO2D_FIXED(3)) &&
                  (s_world.layer_xprevious[0] == 0) && (s_world.layer_y[0] == 0) && (s_world.layer_vspeed[1] == 0),
              "a layer moves by its speed in each step, and a layer that the room does not hold moves nothing");
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = "Right", .down = 1u);
    const unsigned int ended = EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    const unsigned int next = row_of("hero");
    cli_check((s_world.room == 1u) && (s_world.room_width == REDDO2D_FIXED(128)) && (s_world.count == 1u) &&
                  (next == 0u) && (s_world.x[next] == REDDO2D_FIXED(8)) &&
                  (s_world.variable[0][next] == REDDO2D_FIXED(3)),
              "room.goto ends the room, and the next room comes with its own objects");
    cli_check((ended == 0u) && (s_world.ended == 0u), "the end of a room runs no destroy event");
    cli_check((s_world.layer_x[0] == 0) && (s_world.layer_hspeed[0] == 0) && (s_world.layer_xprevious[0] == 0),
              "a new room puts each layer at its place, and still");
}

// The hero stands inside the spike with the image scale `xscale` for one step. The answer is its health after the step
static embed_i32 spiked(embed_i32 xscale)
{
    unsigned int line = 0u;
    if (begun(&s_one, &s_two, &line) != REDDO2D_READ)
    {
        return -1;
    }
    const unsigned int hero = row_of("hero");
    s_world.x[hero] = REDDO2D_FIXED(20);
    s_world.y[hero] = REDDO2D_FIXED(20);
    s_world.image_xscale[hero] = xscale;
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    return s_world.variable[0][hero];
}

static void flat_checked(void)
{
    cli_check((spiked(REDDO2D_FIXED(1)) == REDDO2D_FIXED(2)) && (spiked(0) == REDDO2D_FIXED(3)),
              "a mask with a scale of 0 touches no tile");
}

// The solid hero with the image scale `xscale` goes from 8, 8 by `across` and `down` for one step, with the tiles of
// the row 1 solid. Its place goes into `place`, and the answer is 1 where the world begins
static int walked(embed_i32 xscale, embed_i32 across, embed_i32 down, embed_i32 place[2])
{
    unsigned int line = 0u;
    if ((game_of(s_solid_text) != REDDO2D_READ) || (begun(&s_solid, &s_two, &line) != REDDO2D_READ))
    {
        return 0;
    }
    const unsigned int hero = row_of("hero");
    s_world.x[hero] = REDDO2D_FIXED(8);
    s_world.y[hero] = REDDO2D_FIXED(8);
    s_world.hspeed[hero] = across;
    s_world.vspeed[hero] = down;
    s_world.image_xscale[hero] = xscale;
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    place[0] = s_world.x[hero];
    place[1] = s_world.y[hero];
    return 1;
}

static void solid_checked(void)
{
    embed_i32 place[2] = {0, 0};
    cli_check(map_of(&s_solid, s_solid_map) == REDDO2D_READ, "the map with a solid row reads");
    cli_check(walked(REDDO2D_FIXED(1), 0, REDDO2D_FIXED(6), place) && (place[1] == REDDO2D_FIXED(12)),
              "a solid instance stops at the solid row");
    cli_check(walked(0, 0, REDDO2D_FIXED(6), place) && (place[1] == REDDO2D_FIXED(14)),
              "a solid instance whose mask has no area stops at no solid tile");
    // the right edge of a mask 12000 times as wide goes past the end of the places
    cli_check(walked(REDDO2D_FIXED(12000), REDDO2D_FIXED(3), REDDO2D_FIXED(6), place) &&
                  (place[0] == REDDO2D_FIXED(11)) && (place[1] == REDDO2D_FIXED(12)),
              "a mask that goes past the end of the places moves across, and the solid row stops it");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_solid, .owner = g_view_owner);
    cli_check(game_of(s_text) == REDDO2D_READ, "the game of the rooms reads again");
}

// The hero stands at 24, `y` in a room whose tiles are 8 pixels high, for one step. The answer is its health after it
static embed_i32 flat_spiked(int y)
{
    unsigned int line = 0u;
    if (begun(&s_other, &s_two, &line) != REDDO2D_READ)
    {
        return -1;
    }
    const unsigned int hero = row_of("hero");
    s_world.x[hero] = REDDO2D_FIXED(24);
    s_world.y[hero] = REDDO2D_FIXED(y);
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    return s_world.variable[0][hero];
}

// The spike goes from 16 to 32 across and from 8 to 16 down. The box of the hero goes 4 pixels to each side of its
// place
static void sides_checked(void)
{
    unsigned int line = 0u;
    cli_check((map_of(&s_other, s_flat_text) == REDDO2D_READ) && (begun(&s_other, &s_two, &line) == REDDO2D_READ) &&
                  (s_world.room_width == REDDO2D_FIXED(64)) && (s_world.room_height == REDDO2D_FIXED(24)),
              "a room of 4 by 3 tiles of 16 by 8 pixels is 64 by 24 pixels");
    cli_check(flat_spiked(12) == REDDO2D_FIXED(2), "an instance over a spike 8 pixels high runs its tile event");
    cli_check((flat_spiked(20) == REDDO2D_FIXED(3)) && (flat_spiked(4) == REDDO2D_FIXED(3)),
              "an instance under a spike 8 pixels high, or over it, runs no tile event");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    cli_check((map_of(&s_other, s_high_text) == REDDO2D_READ) && (begun(&s_one, &s_other, &line) == REDDO2D_RANGE),
              "a map past 32767 pixels down does not begin");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
}

// Whether the map `text` reads, and its room begins at `width` by `height` pixels. The call gives back the map
static int room_sized(const char *text, int width, int height)
{
    unsigned int line = 0u;
    const int sized = (map_of(&s_other, text) == REDDO2D_READ) && (begun(&s_other, &s_two, &line) == REDDO2D_READ) &&
                      (s_world.room_width == REDDO2D_FIXED(width)) && (s_world.room_height == REDDO2D_FIXED(height));
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    return sized;
}

static void grids_checked(void)
{
    cli_check(room_sized("<map orientation=\"isometric\" width=\"4\" height=\"3\" tilewidth=\"16\" "
                         "tileheight=\"16\"/>",
                         56, 56),
              "an isometric room of 4 by 3 tiles of 16 by 16 pixels is 56 by 56 pixels");
    cli_check(room_sized("<map orientation=\"hexagonal\" hexsidelength=\"8\" width=\"4\" height=\"3\" "
                         "tilewidth=\"16\" tileheight=\"16\"/>",
                         72, 40),
              "a hexagonal room of 4 by 3 tiles of 16 by 16 pixels and a side of 8 is 72 by 40 pixels");
    cli_check(room_sized("<map orientation=\"hexagonal\" hexsidelength=\"8\" staggeraxis=\"x\" width=\"4\" "
                         "height=\"3\" tilewidth=\"16\" tileheight=\"16\"/>",
                         52, 56),
              "a hexagonal room of the same tiles that staggers on x is 52 by 56 pixels");
    cli_check(room_sized("<map orientation=\"staggered\" width=\"4\" height=\"3\" tilewidth=\"32\" tileheight=\"16\"/>",
                         144, 32),
              "a staggered room of 4 by 3 tiles of 32 by 16 pixels is 144 by 32 pixels");
    cli_check(room_sized("<map orientation=\"isometric\" width=\"3000\" height=\"1\" tilewidth=\"16\" "
                         "tileheight=\"16\"/>",
                         24008, 24008),
              "an isometric map of 3000 by 1 tiles is 24008 pixels across, and it begins");
}

// a map with the grid `grid` of 2 by 2 tiles of 16 by 8 pixels, and the hero with the attributes `place` at the line 2
#define ROOM_PLACED(grid, place)                                                                                       \
    "<map " grid " width=\"2\" height=\"2\" tilewidth=\"16\" tileheight=\"8\"><objectgroup>\n"                         \
    "<object type=\"hero\" " place "/></objectgroup></map>"

// Whether the map `text` reads, and its room begins with the hero at `x`, `y` in pixels. The call gives back the map
static int hero_placed(const char *text, int x, int y)
{
    unsigned int line = 0u;
    const int read = (map_of(&s_other, text) == REDDO2D_READ) && (begun(&s_other, &s_two, &line) == REDDO2D_READ);
    const unsigned int hero = read ? row_of("hero") : REDDO2D_NONE;
    const int placed =
        (hero != REDDO2D_NONE) && (s_world.x[hero] == REDDO2D_FIXED(x)) && (s_world.y[hero] == REDDO2D_FIXED(y));
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    return placed;
}

// The top corner of the cell 0, 0 of the isometric map is at 16, 0. The place 8, 8 of an object is one tile along each
// axis from there. The place 12, 4 is one tile and a half along the columns, and half a tile along the rows
static void objects_checked(void)
{
    cli_check(hero_placed(ROOM_PLACED("orientation=\"isometric\"", "x=\"8\" y=\"8\""), 16, 8) &&
                  hero_placed(ROOM_PLACED("orientation=\"isometric\"", "x=\"12\" y=\"4\""), 24, 8) &&
                  hero_placed(ROOM_PLACED("orientation=\"isometric\"", "x=\"0\" y=\"0\""), 16, 0),
              "an object of an isometric map stands at its place along the axes of the cells, in tile heights");
    cli_check(
        hero_placed(ROOM_PLACED("orientation=\"isometric\"", "gid=\"1\" x=\"12\" y=\"4\" width=\"16\" height=\"6\""),
                    16, 2) &&
            hero_placed(ROOM_PLACED("orientation=\"isometric\"", "gid=\"1\" x=\"8\" y=\"8\" width=\"32\" height=\"6\""),
                        0, 2),
        "a tile object of an isometric map has the middle of its bottom at that place");
    cli_check(
        hero_placed(ROOM_PLACED("orientation=\"staggered\"", "x=\"12\" y=\"4\""), 12, 4) &&
            hero_placed(ROOM_PLACED("orientation=\"hexagonal\" hexsidelength=\"4\"", "x=\"12\" y=\"4\""), 12, 4) &&
            hero_placed(ROOM_PLACED("orientation=\"orthogonal\"", "x=\"12\" y=\"4\""), 12, 4),
        "an object of each other map stands at its pixels");
    unsigned int line = 0u;
    cli_check(
        (map_of(&s_other, "<map orientation=\"isometric\" width=\"1\" height=\"1\" tilewidth=\"4096\" "
                          "tileheight=\"1\"><objectgroup>\n"
                          "<object type=\"hero\" x=\"32767\" y=\"-32767\"/></objectgroup></map>") == REDDO2D_READ) &&
            (begun(&s_other, &s_two, &line) == REDDO2D_RANGE) && (line == 2u),
        "an object of an isometric map whose place passes 16.16 does not begin, at its line");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    // the top of the tile object is at 20000, and its bottom is at 40000
    line = 0u;
    cli_check((map_of(&s_other, ROOM_PLACED("orientation=\"isometric\"",
                                            "gid=\"1\" x=\"0\" y=\"40000\" height=\"20000\"")) == REDDO2D_READ) &&
                  (begun(&s_other, &s_two, &line) == REDDO2D_RANGE) && (line == 2u),
              "a tile object of an isometric map whose bottom passes 16.16 does not begin, at its line");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
}

// The hero stands at `x`, `y` in the room of `s_other` for one step, with the image scale `xscale`. The answer is its
// health after it
static embed_i32 slant_spiked(int x, int y, embed_i32 xscale)
{
    unsigned int line = 0u;
    if (begun(&s_other, &s_two, &line) != REDDO2D_READ)
    {
        return -1;
    }
    const unsigned int hero = row_of("hero");
    s_world.x[hero] = REDDO2D_FIXED(x);
    s_world.y[hero] = REDDO2D_FIXED(y);
    s_world.image_xscale[hero] = xscale;
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    return s_world.variable[0][hero];
}

// The box of the spike of the isometric room goes from 8, 8 to 24, 16, and its cuts are 8 and 4. The box of the hero
// goes 4 pixels to each side of its place. At 8, 6 it goes 4 across and 2 down into the box of the spike, and
// 4 * 4 + 2 * 8 is the product of the cuts. Thus it meets the edge alone. At 9, 6 the sum is 36.
//
// The spike of the hexagonal room has its box from 24, 6 to 40, 14 with a side of 4, and its cuts are 8 and 2
static void slants_checked(void)
{
    const embed_i32 whole = REDDO2D_FIXED(1);
    const unsigned int read = map_of(&s_other, ROOM_SLANTED("orientation=\"isometric\""));
    cli_check((read == REDDO2D_READ) && (slant_spiked(8, 6, whole) == REDDO2D_FIXED(3)),
              "an instance that meets the slanted edge of a spike alone runs no tile event");
    cli_check(slant_spiked(9, 6, whole) == REDDO2D_FIXED(2),
              "an instance over the slanted edge of a spike runs its tile event");
    cli_check((slant_spiked(16, 12, whole) == REDDO2D_FIXED(2)) && (slant_spiked(16, 2, whole) == REDDO2D_FIXED(3)) &&
                  (slant_spiked(27, 6, whole) == REDDO2D_FIXED(3)) && (slant_spiked(16, 12, 0) == REDDO2D_FIXED(3)),
              "an instance in the middle of a spike runs its tile event, and one past it or with no area runs none");
    // a mask 12000 times as wide goes past the end of the places
    cli_check(slant_spiked(16, 12, REDDO2D_FIXED(12000)) == REDDO2D_FIXED(2),
              "a mask that goes past the end of the places runs the event of a spike under it");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    const unsigned int hexagonal = map_of(&s_other, ROOM_SLANTED("orientation=\"hexagonal\" hexsidelength=\"4\""));
    cli_check((hexagonal == REDDO2D_READ) && (slant_spiked(32, 10, whole) == REDDO2D_FIXED(2)) &&
                  (slant_spiked(21, 3, whole) == REDDO2D_FIXED(3)) &&
                  (slant_spiked(24, 10, whole) == REDDO2D_FIXED(2)) &&
                  (slant_spiked(20, 10, whole) == REDDO2D_FIXED(3)),
              "the tile event of a hexagonal room goes by the hexagon of the cell");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((map_of(&s_other, s_unknown_text) == REDDO2D_READ) &&
                  (begun(&s_other, &s_two, &line) == REDDO2D_NAME_UNKNOWN) && (line == 3u),
              "a map with an object of an unknown type does not begin, at the line of the object");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    cli_check((map_of(&s_other, s_wide_text) == REDDO2D_READ) && (begun(&s_one, &s_other, &line) == REDDO2D_RANGE),
              "a map past 32767 pixels across does not begin");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_other, .owner = g_view_owner);
    cli_check(game_of("game g\nobject hero\ntile.hero self.x.set(px 1)\n") == REDDO2D_UNKNOWN,
              "a tile event with no flag is unknown");
    cli_check(game_of("game g\nobject hero\ntile.dragon.spike self.x.set(px 1)\n") == REDDO2D_NAME_UNKNOWN,
              "a tile event of no object is refused");
    cli_check(game_of("game g\nobject hero\nobject rock\ncollision.hero self.x.set(px 1)\n") == REDDO2D_NAME_UNKNOWN,
              "a collision with no other object is refused");
    cli_check(game_of("game g\ncreate layer.ground.hspeed.set(px 1 2)\n") == REDDO2D_WORD_COUNT,
              "a speed of a layer takes one value");
    cli_check(game_of("game g\nobject hero\nstep.hero layer.ground.hspeed.below(1) self.x.set(px 1)\n") ==
                  REDDO2D_UNKNOWN,
              "a layer is no condition");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_two, .owner = g_view_owner);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_one, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rooms_checked();
    flat_checked();
    solid_checked();
    sides_checked();
    grids_checked();
    objects_checked();
    slants_checked();
    refusals_checked();
    return cli_on_check();
}
