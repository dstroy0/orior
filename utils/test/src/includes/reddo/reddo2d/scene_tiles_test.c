// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_tiles_test.c: the check of the draw of the tiles of a map. The cells of a map can be wider than high. Each tile
// draws at the place of its cell, and the bottom left of the tile is at the bottom left of the cell. A tile larger than
// its cell shows where its cell is outside the view. A tile with the flag `shadow` gives the edges of its cell.
//
// A tile that turns across its diagonal is as wide as it was high, and then it turns over across and down. The bit of
// the turn of a hexagon changes nothing on an orthogonal map
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view, and the regions of an atlas of the check
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u
#define CHECK_REGIONS 16u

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

// A map of `columns` by `rows` cells of `wide` by `high` pixels, with the gids `gids` in its one layer. Its one tile is
// 16 by 8 pixels and has the flag `shadow`
#define CHECK_MAP(columns, rows, wide, high, gids)                                                                     \
    "<map width=\"" columns "\" height=\"" rows "\" tilewidth=\"" wide "\" tileheight=\"" high "\">"                   \
    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"16\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">"              \
    "<image source=\"tiles.png\" width=\"16\" height=\"8\"/>"                                                          \
    "<tile id=\"0\"><properties><property name=\"shadow\" type=\"bool\" value=\"true\"/></properties></tile>"          \
    "</tileset>"                                                                                                       \
    "<layer name=\"ground\" width=\"" columns "\" height=\"" rows "\"><data encoding=\"csv\">" gids "</data></layer>"  \
    "</map>"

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
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > sizeof(s_cell)))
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
                      .block = s_block, .bytes = sizeof(s_block)) &&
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
    Raster raster = {CHECK_WIDTH, CHECK_HEIGHT, s_pixels, NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return refused;
}

// The game `text` with the map `map` made, its world begun and drawn. The answer is 1, or 0 for a refusal of any of
// them
static int shown_of(const char *text, const char *map)
{
    unsigned int line = 0u;
    s_atlases[0] = &s_atlas;
    s_maps[0] = &s_map;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return (game_of(text) == REDDO2D_READ) && (atlas_read() == REDDO2D_READ) && (map_of(map) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                       .atlases = s_atlases, .maps = s_maps, .owner = g_view_owner,
                       .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                       .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                       .line_out = &line) == REDDO2D_READ) &&
           (drawn() == 0u);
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
    cli_check((s_scene.reach[0][0] == 0u) && (s_scene.reach[0][1] == 1u),
              "the greater side of a tile gives the cells past the view, across and down");
}

// Cells of 8 by 4 pixels under a tile of 16 by 8. The tile of the row 6 has its cell below the view, and its top half
// is in the view. A view that starts at 8 pixels has the cell of the column 0 at its left. The right half of that tile
// is in the view
static void reach_checked(void)
{
    static const char map[] = CHECK_MAP("5", "8", "8", "4",
                                        "0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                        "0,0,1,0,0,0,0,0,0,0");
    cli_check(shown_of(s_text, map) && (s_scene.reach[0][0] == 1u) && (s_scene.reach[0][1] == 3u),
              "a tile of 16 by 8 over cells of 8 by 4 goes past them by 1 column, and by 3 rows for its greater side");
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

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(compositor_begun(), "the compositor of the check begins");
    cells_checked();
    reach_checked();
    turns_checked();
    shadows_checked();
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return cli_on_check();
}
