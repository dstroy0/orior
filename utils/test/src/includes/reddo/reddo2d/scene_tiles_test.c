// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_tiles_test.c: the check of the draw of the tiles of a map. The cells of a map can be wider than high. Each tile
// draws at the place of its cell, and the bottom left of the tile is at the bottom left of the cell. A tile larger than
// its cell shows where its cell is outside the view. A tile with the flag `shadow` gives the edges of its cell, which
// are the slanted sides of a diamond or a hexagon too.
//
// A tile that turns across its diagonal is as wide as it was high, and then it turns over across and down. The bit of
// the turn of a hexagon changes nothing on an orthogonal map.
//
// The tiles of an isometric or a hexagonal map stand at the bottom left of the box of their cells. A lower line draws
// over the line above it. The scene refuses a hexagonal map with a tile that turns. A tint multiplies each color of a
// layer of tiles or of an image.
//
// A gid between the tiles of two tilesets draws nothing. The offset of a tileset moves its tiles, and a tile that it
// moves into the view shows there. An animated tile shows the tile of its frame at the time of the step.
//
// The scene finds the layer of each `tilemap`. It refuses one whose layer is not a layer of tiles of the map, and a
// second one for a layer. The keys of a tilemap give the order of its tiles, their place in their cells, and the rate
// of their animations. They also give the light that the tiles take, and the bounds past which a tile does not draw
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view, and the regions and the pages of an atlas of the check
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u
#define CHECK_REGIONS 16u
#define CHECK_ATLAS_PAGES 1u

// the colors of the check, each with its alpha whole
#define CHECK_RED 0xffff0000u
#define CHECK_GRAY 0xff808080u
#define CHECK_YELLOW 0xffffff00u
#define CHECK_BLACK 0xff000000u

// the cell of the tables of the game, at the alignment of a double
static double s_cell[1u << 16u];
static unsigned char s_block[1u << 22u];
static Compositor s_compositor;
static Reddo2dGame s_game;
static Reddo2dWorld s_world;
static Reddo2dScene s_scene;
static Reddo2dAtlas s_atlas;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dMap s_map;
static const Reddo2dAtlas *s_atlases[1];
static const Reddo2dMap *s_maps[1];
static embed_u32 s_page[8u * 8u];
static embed_u32 s_tiles[16u * 8u];
static Color s_pixels[CHECK_WIDTH * CHECK_HEIGHT];

static const char s_text[] = "game tiles\n"
                             "view 32 24\n"
                             "atlas a a.atlas\n"
                             "map one maps/one.tmx\n";

// the game of the check with an instance whose light reaches the whole view
static const char s_lit_text[] = "game tiles\n"
                                 "view 32 24\n"
                                 "atlas a a.atlas\n"
                                 "map one maps/one.tmx\n"
                                 "light torch spot outer_radius 60\n"
                                 "object hero sprite_index a.hero light torch\n"
                                 "instance hero 4 20\n";

static const char s_atlas_text[] = "a.png\n"
                                   "size: 8, 8\n"
                                   "hero\n"
                                   "  bounds: 0, 0, 4, 4\n";

// the attributes of the grid of each map of the check
#define CHECK_ORTHOGONAL "orientation=\"orthogonal\""
#define CHECK_ISOMETRIC "orientation=\"isometric\""
#define CHECK_HEXAGONAL "orientation=\"hexagonal\" hexsidelength=\"4\""
#define CHECK_HEXAGONAL_X CHECK_HEXAGONAL " staggeraxis=\"x\""

// A map with the grid `grid` of `columns` by `rows` cells of `wide` by `high` pixels, with the gids `gids` in its one
// layer. Its one tile is 16 by 8 pixels and has the flag `shadow`
#define CHECK_GRID(grid, columns, rows, wide, high, gids)                                                              \
    "<map " grid " width=\"" columns "\" height=\"" rows "\" tilewidth=\"" wide "\" tileheight=\"" high "\">"          \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"              \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/>"                                                          \
    "<tile id=\"0\"><properties><property name=\"shadow\" type=\"bool\" value=\"true\"/></properties></tile>"          \
    "</tileset>"                                                                                                       \
    "<layer name=\"ground\" width=\"" columns "\" height=\"" rows "\"><data encoding=\"csv\">" gids "</data></layer>"  \
    "</map>"

// the orthogonal map of CHECK_GRID
#define CHECK_MAP(columns, rows, wide, high, gids) CHECK_GRID(CHECK_ORTHOGONAL, columns, rows, wide, high, gids)

// A map with the grid `grid` of 2 by 2 cells of `wide` by `high` pixels, with the gids `gids` in its one layer. Its two
// tiles are 8 by 8 pixels, the left half and the right half of the image of the tile of CHECK_GRID
#define CHECK_HALVES(grid, wide, high, gids)                                                                           \
    "<map " grid " width=\"2\" height=\"2\" tilewidth=\"" wide "\" tileheight=\"" high "\">"                           \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">"               \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>"                                                \
    "<layer name=\"ground\" width=\"2\" height=\"2\"><data encoding=\"csv\">" gids "</data></layer></map>"

// the game of the check with the lines `lines` from its line 5
#define CHECK_TILEMAPS(lines)                                                                                          \
    "game tiles\n"                                                                                                     \
    "view 32 24\n"                                                                                                     \
    "atlas a a.atlas\n"                                                                                                \
    "map one maps/one.tmx\n" lines "\n"

// the length of a terminated text of the check, a few thousand bytes at most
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

// the atlas of the check read: the answer
static unsigned int atlas_read(void)
{
    unsigned int line = 0u;
    s_atlas.regions = s_regions;
    s_atlas.regions_room = CHECK_REGIONS;
    s_atlas.pages = s_atlas_pages;
    s_atlas.pages_room = CHECK_ATLAS_PAGES;
    return EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = s_atlas_text, .length = length_of(s_atlas_text),
                      .atlas = &s_atlas, .line_out = &line, .owner = g_view_owner);
}

// the map text `text` read into the map of the check and finished: the answer
static unsigned int map_of(const char *text)
{
    unsigned int line = 0u;
    const unsigned int read = EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = text, .length = length_of(text),
                                         .map = &s_map, .owner = g_view_owner, .line_out = &line);
    return (read == REDDO2D_READ) ? EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map,
                                               .owner = g_view_owner, .line_out = &line)
                                  : read;
}

// The compositor of the check begun, with its surface open. The page of the atlas shows red alone. The tile has gray at
// its left half and yellow at its right half. The answer is 1 where the compositor takes them all
static int compositor_begun(void)
{
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        s_page[at] = CHECK_RED;
    }
    for (unsigned int at = 0u; at < 128u; at += 1u)
    {
        s_tiles[at] = ((at % 16u) < 8u) ? CHECK_GRAY : CHECK_YELLOW;
    }
    return EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                      .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
           EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                      .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u) &&
           EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                      .pixels = s_page, .width = 8u, .height = 8u) &&
           EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 1u,
                      .pixels = s_tiles, .width = 16u, .height = 8u);
}

// the world drawn and composed: the refused commands
static unsigned int drawn(void)
{
    const unsigned int refused =
        EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner,
                   .world_read = &s_world, .compositor = &s_compositor, .surface = 0u, .alpha = REDDO2D_FIXED(1));
    Raster raster = {CHECK_WIDTH, CHECK_HEIGHT, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return refused;
}

// the game `text` and the map `map` read: 1, or 0 for a refusal of either
static int texts_read(const char *text, const char *map)
{
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return (game_of(text) == REDDO2D_READ) && (atlas_read() == REDDO2D_READ) && (map_of(map) == REDDO2D_READ);
}

// the scene of the game and the map made, its world begun and drawn: 1, or 0 for a refusal of any of them
static int scene_shown(void)
{
    unsigned int line = 0u;
    s_atlases[0] = &s_atlas;
    s_maps[0] = &s_map;
    return (EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                       .atlases = s_atlases, .maps = s_maps, .owner = g_view_owner,
                       .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                       .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                       .line_out = &line) == REDDO2D_READ) &&
           (drawn() == 0u);
}

// The game `text` with the map `map` made, its world begun and drawn. The answer is 1, or 0 for a refusal of any of
// them
static int shown_of(const char *text, const char *map)
{
    return texts_read(text, map) && scene_shown();
}

// whether the pixel at `x`, `y` of the last compose has the color `color`
static int pixel_is(unsigned int x, unsigned int y, Color color)
{
    return s_pixels[(y * CHECK_WIDTH) + x] == color;
}

static void cells_checked(void)
{
    cli_check(shown_of(s_text, CHECK_MAP("2", "4", "16", "8", "1,0,0,1,0,0,0,0")), "a map with cells of 16 by 8 draws");
    cli_check(pixel_is(0u, 0u, CHECK_GRAY) && pixel_is(7u, 7u, CHECK_GRAY) && pixel_is(8u, 0u, CHECK_YELLOW) &&
                  pixel_is(15u, 7u, CHECK_YELLOW) && pixel_is(16u, 0u, CHECK_BLACK) && pixel_is(0u, 8u, CHECK_BLACK),
              "the tile of the first cell covers its 16 by 8 pixels");
    cli_check(pixel_is(16u, 8u, CHECK_GRAY) && pixel_is(31u, 15u, CHECK_YELLOW) && pixel_is(15u, 8u, CHECK_BLACK) &&
                  pixel_is(16u, 7u, CHECK_BLACK) && pixel_is(16u, 16u, CHECK_BLACK),
              "the tile of the next row and the next column is 16 pixels across and 8 pixels down");
    cli_check(
        (s_scene.reach[0][REDDO2D_REACH_LEFT] == 0) && (s_scene.reach[0][REDDO2D_REACH_RIGHT] == 0) &&
            (s_scene.reach[0][REDDO2D_REACH_UP] == REDDO2D_FIXED(8)) && (s_scene.reach[0][REDDO2D_REACH_DOWN] == 0),
        "a tile stands on the bottom left of its cell, and its greater side goes past the cell to the right and up");
}

// Cells of 8 by 4 pixels under a tile of 16 by 8. The tile of the row 6 has its cell below the view, and its top half
// is in the view. A view that starts at 8 pixels has the cell of the column 0 at its left. The right half of that tile
// is in the view
static void reach_checked(void)
{
    static const char map[] = CHECK_MAP("5", "8", "8", "4",
                                        "0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                        "0,0,1,0,0,0,0,0,0,0");
    cli_check(shown_of(s_text, map) && (s_scene.reach[0][REDDO2D_REACH_RIGHT] == REDDO2D_FIXED(8)) &&
                  (s_scene.reach[0][REDDO2D_REACH_UP] == REDDO2D_FIXED(12)),
              "a tile of 16 by 8 over cells of 8 by 4 goes 8 pixels past them to the right, and 12 up for its greater "
              "side");
    cli_check(pixel_is(16u, 20u, CHECK_GRAY) && pixel_is(31u, 23u, CHECK_YELLOW) && pixel_is(16u, 19u, CHECK_BLACK),
              "a tile whose cell is below the view shows its top in the view");
    s_world.view_x = REDDO2D_FIXED(8);
    s_world.view_xprevious = REDDO2D_FIXED(8);
    cli_check((drawn() == 0u) && pixel_is(0u, 0u, CHECK_YELLOW) && pixel_is(7u, 7u, CHECK_YELLOW) &&
                  pixel_is(8u, 0u, CHECK_BLACK),
              "a tile whose cell is at the left of the view shows its right half in the view");
}

// The gids of the tile 1 with its flips, on cells of 16 by 16. The gid 0x20000001 is the diagonal, and 0x60000001 is
// the diagonal and then down. The gid 0xa0000001 is the diagonal and then across, and 0x10000001 is the turn of a
// hexagon
static void turns_checked(void)
{
    cli_check(shown_of(s_text, CHECK_MAP("2", "1", "16", "16", "536870913,1610612737")),
              "a map with tiles turned across their diagonal draws");
    cli_check(pixel_is(0u, 0u, CHECK_GRAY) && pixel_is(7u, 7u, CHECK_GRAY) && pixel_is(0u, 8u, CHECK_YELLOW) &&
                  pixel_is(7u, 15u, CHECK_YELLOW) && pixel_is(8u, 0u, CHECK_BLACK) && pixel_is(0u, 16u, CHECK_BLACK),
              "a tile of 16 by 8 turned across its diagonal draws 8 by 16, its left at the top");
    cli_check(pixel_is(16u, 0u, CHECK_YELLOW) && pixel_is(23u, 7u, CHECK_YELLOW) && pixel_is(16u, 8u, CHECK_GRAY) &&
                  pixel_is(23u, 15u, CHECK_GRAY) && pixel_is(24u, 0u, CHECK_BLACK),
              "the flip down comes after the diagonal, and puts the left of the tile at the bottom");
    // the tile takes a top row of red, and the diagonal puts that row in the left column
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        s_tiles[at] = CHECK_RED;
    }
    cli_check(shown_of(s_text, CHECK_MAP("2", "1", "16", "16", "536870913,2684354561")) &&
                  pixel_is(0u, 0u, CHECK_RED) && pixel_is(0u, 15u, CHECK_RED) && pixel_is(7u, 0u, CHECK_GRAY) &&
                  pixel_is(23u, 0u, CHECK_RED) && pixel_is(23u, 15u, CHECK_RED) && pixel_is(16u, 0u, CHECK_GRAY),
              "the flip across comes after the diagonal, and puts the top of the tile at the right");
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        s_tiles[at] = (at < 8u) ? CHECK_GRAY : CHECK_YELLOW;
    }
    cli_check(shown_of(s_text, CHECK_MAP("2", "1", "16", "16", "268435457,0")) && pixel_is(0u, 8u, CHECK_GRAY) &&
                  pixel_is(8u, 8u, CHECK_YELLOW) && pixel_is(0u, 7u, CHECK_BLACK),
              "the bit of the turn of a hexagon does not turn a tile of an orthogonal map");
    static const char below[] = CHECK_MAP("5", "8", "8", "4",
                                          "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                          "0,0,0,0,0,0,0,536870913,0,0");
    cli_check(shown_of(s_text, below) && pixel_is(16u, 16u, CHECK_GRAY) && pixel_is(23u, 23u, CHECK_GRAY) &&
                  pixel_is(16u, 15u, CHECK_BLACK) && pixel_is(24u, 16u, CHECK_BLACK),
              "a turned tile whose cell is 2 rows below the view shows its top in the view");
}

// The world drawn with its view at `x`, `y` in pixels: 1 where the compositor takes each command
static int viewed_at(int x, int y)
{
    s_world.view_x = REDDO2D_FIXED(x);
    s_world.view_y = REDDO2D_FIXED(y);
    s_world.view_xprevious = s_world.view_x;
    s_world.view_yprevious = s_world.view_y;
    return drawn() == 0u;
}

// The cells of the isometric map are 16 by 8. The box of the cell 0, 0 starts at 8, 0, and that of the cell 1, 1 at
// 8, 8. The cells of the hexagonal map are 8 by 8 with a side of 4. Its lines are 6 pixels apart, and the cell 0, 1
// starts at 4, 6
static void grids_checked(void)
{
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_ISOMETRIC, "16", "8", "1,0,0,2")) && pixel_is(9u, 1u, CHECK_GRAY) &&
                  pixel_is(9u, 9u, CHECK_YELLOW) && pixel_is(17u, 1u, CHECK_BLACK) && pixel_is(9u, 17u, CHECK_BLACK) &&
                  pixel_is(7u, 1u, CHECK_BLACK),
              "the tiles of an isometric map stand at the bottom left of the box of their cells");
    cli_check(viewed_at(15, 15) && pixel_is(0u, 0u, CHECK_YELLOW) && pixel_is(1u, 0u, CHECK_BLACK) &&
                  pixel_is(0u, 1u, CHECK_BLACK),
              "a view at the last pixel of a tile of an isometric map shows that pixel");
    cli_check(viewed_at(-23, -15) && pixel_is(31u, 23u, CHECK_YELLOW) && pixel_is(31u, 15u, CHECK_GRAY) &&
                  pixel_is(30u, 15u, CHECK_BLACK) && pixel_is(30u, 23u, CHECK_BLACK),
              "a view that ends at the first column of a tile shows that column");
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "1,1,2,0")) && pixel_is(5u, 5u, CHECK_GRAY) &&
                  pixel_is(5u, 7u, CHECK_YELLOW) && pixel_is(1u, 7u, CHECK_GRAY) && pixel_is(13u, 13u, CHECK_BLACK),
              "a lower line of a hexagonal map draws over the line above it");
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_HEXAGONAL_X, "8", "8", "1,1,2,0")) && pixel_is(0u, 0u, CHECK_GRAY) &&
                  pixel_is(6u, 5u, CHECK_GRAY) && pixel_is(13u, 11u, CHECK_GRAY) && pixel_is(0u, 8u, CHECK_YELLOW) &&
                  pixel_is(13u, 12u, CHECK_BLACK),
              "a hexagonal map that staggers on x puts its second column half a cell lower");
}

// whether the scene of the game `text` with the map `map` answers `answer` at the line `at` of the game
static int made_is(const char *text, const char *map, unsigned int answer, unsigned int at)
{
    unsigned int line = 0u;
    s_atlases[0] = &s_atlas;
    s_maps[0] = &s_map;
    return texts_read(text, map) &&
           (EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                       .atlases = s_atlases, .maps = s_maps, .owner = g_view_owner, .line_out = &line) == answer) &&
           (line == at);
}

// Whether the scene refuses the map `map` with REDDO2D_RANGE at the line 4 of the game, which names the map
static int turn_refused(const char *map)
{
    return made_is(s_text, map, REDDO2D_RANGE, 4u);
}

// The gid 536870914 has the turn of 60 degrees, and the gid 268435458 the turn of 120 degrees. The gid 3221225473
// flips across and down
static void hexagon_turns_checked(void)
{
    cli_check(turn_refused(CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "1,536870914,0,0")) &&
                  turn_refused(CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "1,268435458,0,0")),
              "a scene refuses a hexagonal map with a turned tile, at the line of the map");
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "3221225473,0,0,0")) &&
                  pixel_is(0u, 0u, CHECK_GRAY),
              "a tile of a hexagonal map flips across and down");
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_ISOMETRIC, "16", "8", "536870913,0,0,0")) &&
                  pixel_is(9u, 1u, CHECK_GRAY),
              "a tile of an isometric map turns across its diagonal");
}

// A map of 2 by 3 cells of 16 by 8 with the tile in its first cell, in a layer with the attributes `layer`. Then the
// image of the tileset comes as an image layer 16 pixels down with those attributes
#define CHECK_TINTED(layer)                                                                                            \
    "<map width=\"2\" height=\"3\" tilewidth=\"16\" tileheight=\"8\">"                                                 \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"              \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>"                                                \
    "<layer name=\"ground\" width=\"2\" height=\"3\" " layer "><data encoding=\"csv\">1,0,0,0,0,0</data></layer>"      \
    "<imagelayer name=\"sky\" offsety=\"16\" " layer "><image source=\"tiles.png\"/></imagelayer></map>"

// The gray is 128 on each channel, and the yellow is 255, 255, 0
static void tints_checked(void)
{
    cli_check(shown_of(s_text, CHECK_TINTED("tintcolor=\"#ff8040\"")) && pixel_is(0u, 0u, 0xff804020u) &&
                  pixel_is(8u, 0u, 0xffff8000u),
              "a layer of tiles multiplies each color of its tiles by its tint");
    cli_check(pixel_is(0u, 16u, 0xff804020u) && pixel_is(8u, 16u, 0xffff8000u) && pixel_is(0u, 8u, CHECK_BLACK),
              "a layer of an image multiplies each color of the image by its tint");
    cli_check(shown_of(s_text, CHECK_TINTED("tintcolor=\"#80ffffff\"")) && pixel_is(0u, 0u, 0xff404040u) &&
                  pixel_is(0u, 16u, 0xff404040u),
              "the alpha of a tint is an opacity of the layer");
    cli_check(shown_of(s_text, CHECK_TINTED("tintcolor=\"#80ffffff\" opacity=\"0.5\"")) &&
                  pixel_is(0u, 0u, 0xff202020u),
              "the alpha of a tint and the opacity of the layer multiply");
    cli_check(shown_of(s_text, CHECK_TINTED("tintcolor=\"#ffffffff\"")) && pixel_is(0u, 0u, CHECK_GRAY) &&
                  pixel_is(8u, 16u, CHECK_YELLOW),
              "a white tint keeps each color");
}

// A map of 4 by 1 cells of 8 by 8 with the gids `gids`. Its first tileset has the gid 3, and its second one the gid 10
#define CHECK_GAPS(gids)                                                                                               \
    "<map width=\"4\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">"                                                  \
    "<tileset firstgid=\"3\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"               \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>"                                                \
    "<tileset firstgid=\"10\" name=\"u\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">"              \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>"                                                \
    "<layer name=\"ground\" width=\"4\" height=\"1\"><data encoding=\"csv\">" gids "</data></layer></map>"

// The gid 1 is before the tiles of the first tileset, and the gid 5 between those of the two
static void gaps_checked(void)
{
    cli_check(shown_of(s_text, CHECK_GAPS("1,3,5,11")) && pixel_is(0u, 0u, CHECK_BLACK) &&
                  pixel_is(8u, 0u, CHECK_GRAY) && pixel_is(16u, 0u, CHECK_BLACK) && pixel_is(24u, 0u, CHECK_YELLOW),
              "a gid that no tileset takes draws nothing, and the tiles beside it draw");
    cli_check(shown_of(s_text, CHECK_GAPS("4000,3,3221229472,11")) && pixel_is(0u, 0u, CHECK_BLACK) &&
                  pixel_is(8u, 0u, CHECK_GRAY) && pixel_is(16u, 0u, CHECK_BLACK) && pixel_is(24u, 0u, CHECK_YELLOW),
              "a gid past the last tileset draws nothing, with its flips too");
}

// A map of 5 by 5 cells of 8 by 8 pixels with the tile of 16 by 8 at the gids `gids`. The tileset moves its tile by
// `x`, `y`
#define CHECK_MOVED(x, y, gids)                                                                                        \
    "<map width=\"5\" height=\"5\" tilewidth=\"8\" tileheight=\"8\">"                                                  \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"              \
    "<tileoffset x=\"" x "\" y=\"" y "\"/><image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>"           \
    "<layer name=\"ground\" width=\"5\" height=\"5\"><data encoding=\"csv\">" gids "</data></layer></map>"

// whether the reach of the map is `left`, `right`, `up` and `down` in pixels
static int reach_is(int left, int right, int up, int down)
{
    return (s_scene.reach[0][REDDO2D_REACH_LEFT] == REDDO2D_FIXED(left)) &&
           (s_scene.reach[0][REDDO2D_REACH_RIGHT] == REDDO2D_FIXED(right)) &&
           (s_scene.reach[0][REDDO2D_REACH_UP] == REDDO2D_FIXED(up)) &&
           (s_scene.reach[0][REDDO2D_REACH_DOWN] == REDDO2D_FIXED(down));
}

// The tile counts by its side of 16 on each axis, and its cell is 8 by 8. The row 4 is below the view, and the column 4
// at its right
static void moves_checked(void)
{
    cli_check(shown_of(s_text, CHECK_MOVED("3", "-4", "0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0")) &&
                  pixel_is(3u, 12u, CHECK_GRAY) && pixel_is(18u, 19u, CHECK_YELLOW) && pixel_is(2u, 12u, CHECK_BLACK) &&
                  pixel_is(19u, 12u, CHECK_BLACK) && pixel_is(3u, 11u, CHECK_BLACK) && pixel_is(3u, 20u, CHECK_BLACK),
              "the offset of a tileset moves its tile 3 pixels to the right and 4 pixels up");
    cli_check(reach_is(0, 11, 12, 0), "a move to the right and up adds to the reach on those two sides");
    cli_check(shown_of(s_text, CHECK_MOVED("0", "-16", "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0")) &&
                  pixel_is(0u, 16u, CHECK_GRAY) && pixel_is(0u, 15u, CHECK_BLACK),
              "a tile that its offset moves up into the view shows");
    cli_check(shown_of(s_text, CHECK_MOVED("-12", "20", "1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0")) &&
                  reach_is(12, 0, 0, 20) && pixel_is(20u, 20u, CHECK_GRAY) && pixel_is(31u, 23u, CHECK_YELLOW) &&
                  pixel_is(3u, 20u, CHECK_YELLOW) && pixel_is(4u, 20u, CHECK_BLACK),
              "a tile that its offset moves to the left into the view shows");
    cli_check(viewed_at(0, 20) && pixel_is(20u, 0u, CHECK_GRAY) && pixel_is(20u, 7u, CHECK_GRAY) &&
                  pixel_is(20u, 8u, CHECK_BLACK),
              "a tile that its offset moves down into the view shows");
    cli_check(shown_of(s_text, CHECK_MOVED("32767", "-32768", "1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0")) &&
                  (s_scene.reach[0][REDDO2D_REACH_RIGHT] == ((embed_i64)32775 * 65536)) &&
                  (s_scene.reach[0][REDDO2D_REACH_UP] == ((embed_i64)32776 * 65536)),
              "the reach of the greatest offset passes the range of 16.16 in 32 bits");
}

// A map of 3 by 1 cells of 8 by 8 with the gids 1, 2 and 1 turned over across. Its tileset has the two halves of the
// image, and the frames `frames` animate its tile 0
#define CHECK_ANIMATED(frames)                                                                                         \
    "<map width=\"3\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">"                                                  \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">"               \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/>"                                                          \
    "<tile id=\"0\"><animation>" frames "</animation></tile></tileset>"                                                \
    "<layer name=\"ground\" width=\"3\" height=\"1\"><data encoding=\"csv\">1,2,2147483649</data></layer></map>"

// whether the animated tiles show the color `color` at the step `step` of the world
static int frame_is(unsigned long long step, Color color)
{
    s_world.step = step;
    return (drawn() == 0u) && pixel_is(0u, 0u, color) && pixel_is(7u, 7u, color) && pixel_is(16u, 0u, color) &&
           pixel_is(8u, 0u, CHECK_YELLOW);
}

// The game runs at 60 steps a second. Thus the step 6 is at 100 milliseconds, and the step 9 at 150
static void frames_checked(void)
{
    cli_check(shown_of(s_text, CHECK_ANIMATED("<frame tileid=\"0\" duration=\"100\"/>"
                                              "<frame tileid=\"1\" duration=\"50\"/>")) &&
                  frame_is(0ULL, CHECK_GRAY) && frame_is(5ULL, CHECK_GRAY) && frame_is(6ULL, CHECK_YELLOW) &&
                  frame_is(8ULL, CHECK_YELLOW),
              "an animated tile shows each frame for its duration");
    cli_check(frame_is(9ULL, CHECK_GRAY) && frame_is(14ULL, CHECK_GRAY) && frame_is(15ULL, CHECK_YELLOW) &&
                  frame_is(900000006ULL, CHECK_YELLOW),
              "the frames start again after the last one");
    cli_check(shown_of(s_text, CHECK_ANIMATED("<frame tileid=\"0\" duration=\"100\"/>"
                                              "<frame tileid=\"1\" duration=\"0\"/>"
                                              "<frame tileid=\"0\" duration=\"100\"/>")) &&
                  frame_is(5ULL, CHECK_GRAY) && frame_is(6ULL, CHECK_YELLOW) && frame_is(6000ULL, CHECK_YELLOW),
              "an animation stays on a frame with a duration of 0");
    cli_check(shown_of(s_text, CHECK_ANIMATED("<frame tileid=\"1\" duration=\"100\"/>")) &&
                  frame_is(0ULL, CHECK_YELLOW) && frame_is(77ULL, CHECK_YELLOW),
              "an animation of one frame shows the tile of that frame");
}

// whether an edge of the surface goes from x0, y0 to x1, y1
static int edge_found(float x0, float y0, float x1, float y1)
{
    const CompositorSurface *const surface = &s_compositor.surface[0];
    int found = 0;
    for (unsigned int at = 0u; at < surface->edges; at += 1u)
    {
        const CompositorEdge *const edge = &surface->edge[at];
        // each place of the check is a whole number, which a float has exactly
        found |= (edge->x0 == x0) && (edge->y0 == y0) && (edge->x1 == x1) && (edge->y1 == y1);
    }
    return found;
}

// A map with the grid `grid` of 2 by 2 cells of 8 by 4 pixels under the tile of 16 by 8. The tiles of the row 1 flip
// across. Thus the pixel 0, 0 shows the row that draws last, and the pixel 8, 0 shows the row and the column
#define CHECK_COVERED(grid) CHECK_GRID(grid, "2", "2", "8", "4", "1,1,2147483649,2147483649")

// whether the game `text` with the map `map` shows `left` at the pixel 0, 0 and `right` at the pixel 8, 0
static int covered_is(const char *text, const char *map, Color left, Color right)
{
    return shown_of(text, map) && pixel_is(0u, 0u, left) && pixel_is(8u, 0u, right);
}

static void sort_orders_checked(void)
{
    static const char map[] = CHECK_COVERED(CHECK_ORTHOGONAL);
    cli_check(covered_is(s_text, map, CHECK_YELLOW, CHECK_YELLOW) &&
                  covered_is(CHECK_TILEMAPS("tilemap one ground"), map, CHECK_YELLOW, CHECK_YELLOW) &&
                  covered_is(CHECK_TILEMAPS("tilemap one ground sort_order top_left"), map, CHECK_YELLOW, CHECK_YELLOW),
              "the tiles draw from the top left where no tilemap gives another order");
    cli_check(covered_is(CHECK_TILEMAPS("tilemap one ground sort_order top_right"), map, CHECK_YELLOW, CHECK_GRAY),
              "the order top_right draws the lower lines last, and the left cells of a line last");
    cli_check(covered_is(CHECK_TILEMAPS("tilemap one ground sort_order bottom_left"), map, CHECK_GRAY, CHECK_GRAY),
              "the order bottom_left draws the upper lines last, and the right cells of a line last");
    cli_check(covered_is(CHECK_TILEMAPS("tilemap one ground sort_order bottom_right"), map, CHECK_GRAY, CHECK_YELLOW),
              "the order bottom_right draws the upper lines last, and the left cells of a line last");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground sort_order bottom_left"),
                       CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "1,1,2,0")) &&
                  pixel_is(5u, 7u, CHECK_GRAY) && pixel_is(5u, 9u, CHECK_YELLOW),
              "the order bottom_left draws an upper line of a hexagonal map over the line under it");
}

static void render_orders_checked(void)
{
    cli_check(
        covered_is(s_text, CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"right-down\""), CHECK_YELLOW, CHECK_YELLOW) &&
            covered_is(s_text, CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"left-down\""), CHECK_YELLOW,
                       CHECK_GRAY) &&
            covered_is(s_text, CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"right-up\""), CHECK_GRAY, CHECK_GRAY) &&
            covered_is(s_text, CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"left-up\""), CHECK_GRAY, CHECK_YELLOW),
        "a layer with no tilemap draws in the order of its map file");
    cli_check(covered_is(CHECK_TILEMAPS("tilemap one ground material lit"),
                         CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"left-up\""), CHECK_GRAY, CHECK_YELLOW),
              "a tilemap that gives no order keeps the order of the map file");
    cli_check(covered_is(CHECK_TILEMAPS("tilemap one ground sort_order top_left"),
                         CHECK_COVERED(CHECK_ORTHOGONAL " renderorder=\"left-up\""), CHECK_YELLOW, CHECK_YELLOW),
              "the order of a tilemap wins over the order of the map file");
    cli_check(shown_of(s_text, CHECK_HALVES(CHECK_HEXAGONAL " renderorder=\"right-up\"", "8", "8", "1,1,2,0")) &&
                  pixel_is(5u, 7u, CHECK_YELLOW),
              "a map that is not orthogonal draws its lines down, as Tiled does for each order");
}

// whether the game with the keys `keys` of its tilemap shows the map `map`
#define CHECK_ANCHORED(keys, map) shown_of(CHECK_TILEMAPS("tilemap one ground " keys), map)

// a map of 5 by 5 cells of 8 by 8 with the tile of 16 by 8 in the cell 1, 1, whose box starts at 8, 8
#define CHECK_MIDDLE CHECK_MOVED("0", "0", "0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0")

// The reach of the tile of 16 by 8 over cells of 8 by 8 is 8 pixels to the right and up, and 0 to the left and down
static void anchors_checked(void)
{
    cli_check(CHECK_ANCHORED("tile_anchor_y 1", CHECK_MIDDLE) && pixel_is(8u, 4u, CHECK_GRAY) &&
                  pixel_is(8u, 11u, CHECK_GRAY) && pixel_is(8u, 3u, CHECK_BLACK) && pixel_is(8u, 12u, CHECK_BLACK) &&
                  pixel_is(7u, 4u, CHECK_BLACK),
              "an anchor at the top of the cell moves a tile up by half a cell");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1", CHECK_MIDDLE) && pixel_is(12u, 8u, CHECK_GRAY) &&
                  pixel_is(27u, 15u, CHECK_YELLOW) && pixel_is(11u, 8u, CHECK_BLACK) && pixel_is(28u, 8u, CHECK_BLACK),
              "an anchor at the right of the cell moves a tile to the right by half a cell");
    cli_check(CHECK_ANCHORED("tile_anchor_y 2", CHECK_MOVED("0", "0",
                                                            "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                                            "1,0,0,0,0")) &&
                  pixel_is(0u, 20u, CHECK_GRAY) && pixel_is(0u, 19u, CHECK_BLACK),
              "a tile that its anchor moves up into the view shows");
    cli_check(CHECK_ANCHORED("tile_anchor_x -1", CHECK_MOVED("0", "0",
                                                             "0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                                             "0,0,0,0,0")) &&
                  pixel_is(20u, 0u, CHECK_GRAY) && pixel_is(19u, 0u, CHECK_BLACK),
              "a tile that its anchor moves to the left into the view shows");
    static const char first[] = CHECK_MOVED("0", "0", "1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0");
    cli_check(CHECK_ANCHORED("tile_anchor_x 2.5", first) && viewed_at(24, 0) && pixel_is(0u, 0u, CHECK_YELLOW) &&
                  pixel_is(8u, 0u, CHECK_BLACK),
              "a tile that its anchor moves to the right into the view shows");
    cli_check(CHECK_ANCHORED("tile_anchor_y -1.5", first) && viewed_at(0, 16) && pixel_is(0u, 0u, CHECK_GRAY) &&
                  pixel_is(0u, 8u, CHECK_BLACK),
              "a tile that its anchor moves down into the view shows");
}

#define CHECK_STAGGERED "orientation=\"staggered\""

// The cuts of the isometric and the staggered cells are 8 and 4. A column of the hexagonal map is 8 pixels and a row 6,
// and where it staggers on x a column is 6 pixels and a row 8
static void slanted_anchors_checked(void)
{
    static const char diamonds[] = CHECK_HALVES(CHECK_ISOMETRIC, "16", "8", "1,0,0,2");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1 tile_anchor_y 1", diamonds) && pixel_is(9u, 5u, CHECK_YELLOW) &&
                  pixel_is(9u, 13u, CHECK_BLACK) && pixel_is(8u, 3u, CHECK_GRAY) && pixel_is(7u, 3u, CHECK_BLACK),
              "the same move on both axes of an isometric cell moves a tile up and not across");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1", diamonds) && pixel_is(12u, 6u, CHECK_YELLOW) &&
                  pixel_is(12u, 5u, CHECK_GRAY) && pixel_is(11u, 6u, CHECK_BLACK) && pixel_is(12u, 14u, CHECK_BLACK),
              "the first axis of an isometric cell goes to the right and up");
    cli_check(CHECK_ANCHORED("tile_anchor_y 1", diamonds) && pixel_is(4u, 6u, CHECK_YELLOW) &&
                  pixel_is(3u, 6u, CHECK_BLACK) && pixel_is(12u, 6u, CHECK_BLACK),
              "the second axis of an isometric cell goes to the left and up");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1", CHECK_HALVES(CHECK_STAGGERED, "16", "8", "0,0,1,0")) &&
                  pixel_is(12u, 2u, CHECK_GRAY) && pixel_is(19u, 9u, CHECK_GRAY) && pixel_is(11u, 2u, CHECK_BLACK) &&
                  pixel_is(12u, 1u, CHECK_BLACK) && pixel_is(12u, 10u, CHECK_BLACK),
              "a staggered cell has the axes of an isometric one");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1 tile_anchor_y 1", CHECK_HALVES(CHECK_HEXAGONAL, "8", "8", "0,0,1,0")) &&
                  pixel_is(8u, 3u, CHECK_GRAY) && pixel_is(15u, 10u, CHECK_GRAY) && pixel_is(7u, 3u, CHECK_BLACK) &&
                  pixel_is(8u, 2u, CHECK_BLACK) && pixel_is(8u, 11u, CHECK_BLACK),
              "the anchor of a hexagonal cell goes by the step of its columns and of its rows");
    cli_check(CHECK_ANCHORED("tile_anchor_x 1 tile_anchor_y 1", CHECK_HALVES(CHECK_HEXAGONAL_X, "8", "8", "0,1,0,0")) &&
                  pixel_is(9u, 0u, CHECK_GRAY) && pixel_is(16u, 7u, CHECK_GRAY) && pixel_is(8u, 0u, CHECK_BLACK) &&
                  pixel_is(17u, 0u, CHECK_BLACK) && pixel_is(9u, 8u, CHECK_BLACK),
              "the anchor of a hexagonal map that staggers on x goes by the steps of that grid");
}

// The game runs at 60 steps a second. The tile shows its first frame for 100 milliseconds, and its second one for 50
static void rates_checked(void)
{
    static const char map[] = CHECK_ANIMATED("<frame tileid=\"0\" duration=\"100\"/>"
                                             "<frame tileid=\"1\" duration=\"50\"/>");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground animation_frame_rate 2"), map) &&
                  frame_is(2ULL, CHECK_GRAY) && frame_is(3ULL, CHECK_YELLOW) && frame_is(900000003ULL, CHECK_YELLOW) &&
                  frame_is(900000006ULL, CHECK_GRAY),
              "an animation at a rate of 2 plays in half of its time");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground animation_frame_rate 0.5"), map) &&
                  frame_is(6ULL, CHECK_GRAY) && frame_is(12ULL, CHECK_YELLOW),
              "an animation at a rate of 0.5 plays in twice its time");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground animation_frame_rate 0"), map) &&
                  frame_is(6ULL, CHECK_GRAY) && frame_is(900000006ULL, CHECK_GRAY),
              "an animation at a rate of 0 stays on its first frame");
}

// the lit game of the check with the line `line` after it
#define CHECK_LIT(line)                                                                                                \
    "game tiles\n"                                                                                                     \
    "view 32 24\n"                                                                                                     \
    "atlas a a.atlas\n"                                                                                                \
    "map one maps/one.tmx\n"                                                                                           \
    "light torch spot outer_radius 60 rendering_layers 2\n"                                                            \
    "object hero sprite_index a.hero light torch rendering_layers 2\n"                                                 \
    "instance hero 4 20\n" line "\n"

// The light of the hero is on the rendering layer 2 alone. A tile that takes no light is black
static void materials_checked(void)
{
    cli_check(shown_of(CHECK_LIT("tilemap one ground"), CHECK_MIDDLE) && pixel_is(9u, 9u, CHECK_BLACK),
              "a tile of a tilemap with no rendering layers is on the Default layer");
    cli_check(shown_of(CHECK_LIT("tilemap one ground rendering_layers 0,2"), CHECK_MIDDLE) &&
                  !pixel_is(9u, 9u, CHECK_BLACK) && !pixel_is(9u, 9u, CHECK_GRAY),
              "a tile takes the light of a lamp that shares one of its rendering layers");
    cli_check(shown_of(CHECK_LIT("tilemap one ground material unlit"), CHECK_MIDDLE) && pixel_is(9u, 9u, CHECK_GRAY) &&
                  pixel_is(23u, 15u, CHECK_YELLOW),
              "an unlit tile has its own colors under each lamp");
    cli_check(
        shown_of(CHECK_LIT("tilemap one ground material unlit"), CHECK_MAP("2", "4", "16", "8", "1,0,0,0,0,0,0,0")) &&
            (s_compositor.surface[0].layer[REDDO2D_LAYER_NEAR].shown_count == 1u) &&
            (s_compositor.surface[0].layer[REDDO2D_LAYER_NEAR].shown[0].shadow == COMPOSITOR_SHADOW_UNSHADOWED),
        "an unlit tile with the flag shadow stays the renderer of a caster");
}

// a game with no light after a lit one on the same surface has none of its lamps
static void unlit_checked(void)
{
    cli_check(shown_of(CHECK_LIT("tilemap one ground"), CHECK_MIDDLE) && (s_compositor.surface[0].lamps != 0u) &&
                  shown_of(CHECK_TILEMAPS("tilemap one ground"), CHECK_MIDDLE) &&
                  (s_compositor.surface[0].lamps == 0u) && pixel_is(9u, 9u, CHECK_GRAY),
              "a game with no light draws its own colors after a lit game");
}

// The tile of 16 by 8 turns across its diagonal in the cell 0, 3, whose box starts at 0, 24. Thus its image is from 16
// to 32 down, and the view ends at 24
static void bounds_checked(void)
{
    static const char low[] = CHECK_MOVED("0", "0", "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,536870913,0,0,0,0,0,0,0,0,0");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground"), low) && pixel_is(0u, 16u, CHECK_GRAY) &&
                  shown_of(CHECK_TILEMAPS("tilemap one ground chunk_culling_bounds_y 0"), low) &&
                  pixel_is(0u, 16u, CHECK_GRAY),
              "the bounds that the scene finds show a tile whose cell is out of the view");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground detect_chunk_culling_bounds manual"), low) &&
                  pixel_is(0u, 16u, CHECK_BLACK) &&
                  shown_of(CHECK_TILEMAPS("tilemap one ground detect_chunk_culling_bounds manual "
                                          "chunk_culling_bounds_x 8"),
                           low) &&
                  pixel_is(0u, 16u, CHECK_BLACK),
              "a manual bound of 0 down draws no tile whose cell is under the view");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground detect_chunk_culling_bounds manual "
                                      "chunk_culling_bounds_y 8"),
                       low) &&
                  pixel_is(0u, 16u, CHECK_GRAY),
              "a manual bound that reaches the cell of a tile draws it");
    static const char first[] = CHECK_MOVED("0", "0", "1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0");
    cli_check(shown_of(CHECK_TILEMAPS("tilemap one ground detect_chunk_culling_bounds manual "
                                      "chunk_culling_bounds_y 8"),
                       first) &&
                  viewed_at(8, 0) && pixel_is(0u, 0u, CHECK_BLACK) &&
                  shown_of(CHECK_TILEMAPS("tilemap one ground detect_chunk_culling_bounds manual "
                                          "chunk_culling_bounds_x 8"),
                           first) &&
                  viewed_at(8, 0) && pixel_is(0u, 0u, CHECK_YELLOW),
              "the bound across counts for the cells at the left of the view");
}

static void shadows_checked(void)
{
    cli_check(shown_of(s_lit_text, CHECK_MAP("2", "4", "16", "8", "0,1,0,1,0,0,0,0")) &&
                  (s_compositor.surface[0].edges == 6u),
              "two shadow tiles one over the other give the six sides that no shadow tile covers");
    cli_check(edge_found(16.0f, 0.0f, 16.0f, 8.0f) && edge_found(16.0f, 8.0f, 16.0f, 16.0f) &&
                  edge_found(16.0f, 16.0f, 32.0f, 16.0f) && edge_found(32.0f, 16.0f, 32.0f, 8.0f) &&
                  edge_found(32.0f, 8.0f, 32.0f, 0.0f) && edge_found(32.0f, 0.0f, 16.0f, 0.0f),
              "the sides of a shadow tile are 16 pixels across and 8 pixels down");
}

// the lit game shown with the map `map`: the count of the edges, REDDO2D_NONE for a refusal
static unsigned int edges_of(const char *map)
{
    return shown_of(s_lit_text, map) ? s_compositor.surface[0].edges : REDDO2D_NONE;
}

// The cells of the isometric map are 16 by 8, and the box of the cell 0, 0 starts at 8, 0. The cells of the hexagonal
// map are 8 by 8, and its cell 0, 1 starts at 4, 6
static void slants_checked(void)
{
    cli_check((edges_of(CHECK_GRID(CHECK_ISOMETRIC, "2", "2", "16", "8", "1,0,0,0")) == 4u) &&
                  edge_found(16.0f, 0.0f, 8.0f, 4.0f) && edge_found(8.0f, 4.0f, 16.0f, 8.0f) &&
                  edge_found(16.0f, 8.0f, 24.0f, 4.0f) && edge_found(24.0f, 4.0f, 16.0f, 0.0f),
              "a shadow tile of an isometric map gives the four sides of its diamond");
    const CompositorEdge *const first = &s_compositor.surface[0].edge[0];
    cli_check((first->x0 == 16.0f) && (first->y0 == 0.0f) && (first->x1 == 8.0f) && (first->y1 == 4.0f),
              "the upper left side of the diamond comes first");
    cli_check((edges_of(CHECK_GRID(CHECK_ISOMETRIC, "2", "2", "16", "8", "1,1,0,0")) == 6u) &&
                  !edge_found(16.0f, 8.0f, 24.0f, 4.0f) && !edge_found(24.0f, 4.0f, 16.0f, 8.0f),
              "two shadow tiles beside each other on an isometric map cover one side each");
    cli_check((edges_of(CHECK_GRID(CHECK_HEXAGONAL, "2", "2", "8", "8", "1,0,1,0")) == 10u) &&
                  edge_found(0.0f, 2.0f, 0.0f, 6.0f) && edge_found(0.0f, 6.0f, 4.0f, 8.0f) &&
                  !edge_found(4.0f, 8.0f, 8.0f, 6.0f) && edge_found(4.0f, 8.0f, 4.0f, 12.0f),
              "two shadow tiles on two lines of a hexagonal map give ten sides");
}

// a map of one cell with the layers `layers`
#define CHECK_ONE_CELL(layers)                                                                                         \
    "<map width=\"1\" height=\"1\" tilewidth=\"16\" tileheight=\"8\">"                                                 \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"              \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/></tileset>" layers "</map>"

// The map has the layer of tiles `ground` and then the image layer `sky`
static void tilemaps_found_checked(void)
{
    cli_check(made_is(CHECK_TILEMAPS("tilemap one ground"), CHECK_TINTED(""), REDDO2D_READ, 0u) &&
                  (s_scene.layer_tilemap[0][0] == 0u) && (s_scene.layer_tilemap[0][1] == REDDO2D_NONE),
              "a scene finds the tilemap of a layer, and a layer with no statement has none");
    cli_check(made_is(s_text, CHECK_TINTED(""), REDDO2D_READ, 0u) && (s_scene.layer_tilemap[0][0] == REDDO2D_NONE),
              "a scene of a game with no tilemap finds none for each layer");
    cli_check(made_is(CHECK_TILEMAPS("tilemap one roof"), CHECK_TINTED(""), REDDO2D_NAME_UNKNOWN, 5u),
              "a tilemap of a layer that the map does not hold is a refusal at its line");
    cli_check(made_is(CHECK_TILEMAPS("tilemap one sky"), CHECK_TINTED(""), REDDO2D_NAME_UNKNOWN, 5u),
              "a tilemap of a layer that is not of tiles is a refusal at its line");
    cli_check(made_is(CHECK_TILEMAPS("tilemap one ground\ntilemap one ground"), CHECK_TINTED(""), REDDO2D_TWICE, 6u),
              "a second tilemap of a layer is a refusal at its line");
    cli_check(made_is(CHECK_TILEMAPS("tilemap one sky"),
                      CHECK_ONE_CELL("<imagelayer name=\"sky\"><image source=\"tiles.png\"/></imagelayer>"
                                     "<layer name=\"sky\" width=\"1\" height=\"1\"><data encoding=\"csv\">1</data>"
                                     "</layer>"),
                      REDDO2D_READ, 0u) &&
                  (s_scene.layer_tilemap[0][0] == REDDO2D_NONE) && (s_scene.layer_tilemap[0][1] == 0u),
              "a tilemap finds its layer of tiles after a layer of an image with the same name");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(compositor_begun(), "the compositor of the check begins");
    cells_checked();
    reach_checked();
    turns_checked();
    grids_checked();
    hexagon_turns_checked();
    tints_checked();
    gaps_checked();
    moves_checked();
    frames_checked();
    tilemaps_found_checked();
    sort_orders_checked();
    render_orders_checked();
    anchors_checked();
    slanted_anchors_checked();
    rates_checked();
    materials_checked();
    unlit_checked();
    bounds_checked();
    shadows_checked();
    slants_checked();
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return cli_on_check();
}
