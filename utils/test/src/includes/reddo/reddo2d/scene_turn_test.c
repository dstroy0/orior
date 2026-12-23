// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_turn_test.c: the check of the draw of an instance with a turn or a scale. A turn moves the pixels of the frame
// about the origin of the sprite, and a scale repeats them. Such an instance records a sprite, and an instance with a
// scale of 1 or -1 and no turn records a region.
//
// The place of a turned instance goes between its places before and after a step. The frame is in the pixels of the
// window, and thus the scale of the window goes on the place alone. The filter of the page of the atlas gives the
// pixels between two texels
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view, and the regions of an atlas of the check
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u
#define CHECK_REGIONS 16u

// the colors of the check, each with its alpha whole
#define CHECK_RED 0xffff0000u
#define CHECK_GREEN 0xff00ff00u
#define CHECK_BLUE 0xff0000ffu
#define CHECK_GRAY 0xff808080u
#define CHECK_YELLOW 0xffffff00u
#define CHECK_WHITE 0xffffffffu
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
static embed_u32 s_page[16u * 8u];
static embed_u32 s_tiles[16u * 8u];
static embed_u32 s_sky[8u * 8u];
static Color s_pixels[CHECK_WIDTH * CHECK_HEIGHT];

// The game of the check with the keys `keys` on the line of the hero. The hero stands at 12, 12
#define CHECK_GAME(keys)                                                                                               \
    "game turn\n"                                                                                                      \
    "view 32 24\n"                                                                                                     \
    "atlas a a.atlas\n"                                                                                                \
    "map one maps/one.tmx\n"                                                                                           \
    "object hero sprite_index a.hero" keys "\n"                                                                        \
    "object coin sprite_index a.coin depth 10\n"                                                                       \
    "instance coin 4 4\n"

// the hero with its pivot at 1, 4, and the coin, with no pivot
static const char s_atlas_text[] = "a.png\n"
                                   "size: 16, 8\n"
                                   "hero\n"
                                   "  bounds: 0, 0, 4, 4\n"
                                   "  pivot: 1, 4\n"
                                   "coin\n"
                                   "  bounds: 8, 0, 4, 4\n"
                                   "  offsets: 1, 1, 6, 6\n";

// The hero is the last red column of the page and the first green column, side by side, with its pivot at its bottom
// left. The page takes the filter `filter`
#define CHECK_FILTERED(filter)                                                                                         \
    "a.png\n"                                                                                                          \
    "size: 16, 8\n"                                                                                                    \
    "filter: " filter "\n"                                                                                             \
    "hero\n"                                                                                                           \
    "  bounds: 3, 0, 2, 4\n"                                                                                           \
    "  pivot: 0, 4\n"                                                                                                  \
    "coin\n"                                                                                                           \
    "  bounds: 8, 0, 4, 4\n"

// a room of 4 by 3 tiles of 8 pixels: the sky, the ground on the last row, the hero, and a tile in front, flipped
static const char s_map_text[] =
    "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">\n"
    "  <image source=\"tiles.png\" width=\"16\" height=\"8\"/>\n"
    " </tileset>\n"
    " <imagelayer name=\"sky\"><image source=\"sky.png\" width=\"8\" height=\"8\"/></imagelayer>\n"
    " <layer name=\"ground\" width=\"4\" height=\"3\"><data encoding=\"csv\">0,0,0,0,0,0,0,0,1,1,1,1</data></layer>\n"
    " <objectgroup name=\"things\"><object type=\"hero\" x=\"12\" y=\"12\"/></objectgroup>\n"
    " <layer name=\"front\" width=\"4\" height=\"3\"><data encoding=\"csv\">0,0,0,0,0,0,0,2147483650,0,0,0,0</data>"
    "</layer>\n"
    "</map>\n";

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

// the atlas text `text` read into the atlas of the check: the answer
static unsigned int atlas_of(const char *text)
{
    unsigned int line = 0u;
    s_atlas.regions = s_regions;
    s_atlas.regions_room = CHECK_REGIONS;
    return EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length_of(text), .atlas = &s_atlas,
                      .line_out = &line, .owner = g_view_owner);
}

// the map of the check read and finished: the answer
static unsigned int map_read(void)
{
    unsigned int line = 0u;
    const unsigned int read =
        EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = s_map_text, .length = length_of(s_map_text), .map = &s_map,
                   .owner = g_view_owner, .line_out = &line);
    return (read == REDDO2D_READ) ? EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = &s_map,
                                               .owner = g_view_owner, .line_out = &line)
                                  : read;
}

// `count` pixels of `pixels` from `first` set to `color`
static void painted(embed_u32 *pixels, unsigned int first, unsigned int count, embed_u32 color)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        pixels[first + at] = color;
    }
}

// the images of the check: the page of the atlas, the tiles, and the sky, each given to the compositor at its handle
static void images_given(void)
{
    for (unsigned int row = 0u; row < 8u; row += 1u)
    {
        painted(s_page, row * 16u, 4u, (row < 4u) ? CHECK_RED : 0u);
        painted(s_page, (row * 16u) + 4u, 4u, (row < 4u) ? CHECK_GREEN : 0u);
        painted(s_page, (row * 16u) + 8u, 4u, (row < 4u) ? CHECK_BLUE : 0u);
        painted(s_tiles, row * 16u, 8u, CHECK_GRAY);
        painted(s_tiles, (row * 16u) + 8u, 8u, CHECK_YELLOW);
    }
    painted(s_sky, 0u, 64u, CHECK_WHITE);
    const embed_u32 *const pixels[3] = {s_page, s_sky, s_tiles};
    const embed_u32 widths[3] = {16u, 8u, 16u};
    for (unsigned int image = 0u; image < 3u; image += 1u)
    {
        (void)EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = image,
                         .pixels = pixels[image], .width = widths[image], .height = 8u);
    }
}

// the world drawn at the share `alpha` of the way between its two steps and composed: the refused commands
static unsigned int drawn(embed_i32 alpha)
{
    const unsigned int refused =
        EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner,
                   .world_read = &s_world, .compositor = &s_compositor, .surface = 0u, .alpha = alpha);
    Raster raster = {CHECK_WIDTH, CHECK_HEIGHT, s_pixels, NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return refused;
}

// 1 where the pixel at `x`, `y` of the last compose has the color CHECK_RED
static int red_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * CHECK_WIDTH) + x] == CHECK_RED;
}

// the first row of the world whose object is `object`
static unsigned int row_of(const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = object));
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = s_world.count; row > 0u; row -= 1u)
    {
        found = (s_world.object[row - 1u] == index) ? (row - 1u) : found;
    }
    return found;
}

// The game `text` with the atlas `atlas` made, its world begun and drawn at its first places. The answer is 1, or 0 for
// a refusal of any of them
static int shown_of(const char *text, const char *atlas)
{
    unsigned int line = 0u;
    s_atlases[0] = &s_atlas;
    s_maps[0] = &s_map;
    return (game_of(text) == REDDO2D_READ) && (atlas_of(atlas) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                       .atlases = s_atlases, .maps = s_maps, .owner = g_view_owner,
                       .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                       .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                       .line_out = &line) == REDDO2D_READ) &&
           (drawn(REDDO2D_FIXED(1)) == 0u);
}

// The commands of the layer of the instances of the last draw. The coin is deeper, and thus the hero is the second. The
// compositor swaps its two lists of commands at each draw, and so the place of a command changes
static const CompositorLayer *instances_shown(void)
{
    return &s_compositor.surface[0].layer[REDDO2D_LAYER_INSTANCES];
}

static void turned_checked(void)
{
    cli_check(shown_of(CHECK_GAME(""), s_atlas_text) && red_at(11u, 8u) && red_at(14u, 11u) &&
                  (instances_shown()->shown[1].type == COMPOSITOR_REGION),
              "an instance with no scale and no turn draws a region at its place");
    cli_check(shown_of(CHECK_GAME(" image_xscale -1"), s_atlas_text) && red_at(9u, 8u) && red_at(12u, 11u) &&
                  (instances_shown()->shown[1].type == COMPOSITOR_REGION),
              "a scale of -1 draws a region");
    cli_check(shown_of(CHECK_GAME(" image_angle 90"), s_atlas_text) && red_at(8u, 9u) && red_at(11u, 12u) &&
                  !red_at(14u, 8u) && !red_at(7u, 9u) && !red_at(8u, 8u) && !red_at(8u, 13u),
              "a turn of 90 degrees turns the frame counterclockwise about its origin");
    cli_check((instances_shown()->shown_count == 2u) && (instances_shown()->shown[1].type == COMPOSITOR_SPRITE),
              "a turned instance draws a sprite");
    const unsigned int hero = row_of("hero");
    s_world.x[hero] = s_world.xprevious[hero] + REDDO2D_FIXED(1);
    cli_check((drawn(REDDO2D_FIXED(1) / 2) == 0u) &&
                  (instances_shown()->shown[1].x == (REDDO2D_FIXED(8) + (REDDO2D_FIXED(1) / 2))),
              "a draw between two steps puts a turned instance between its places");
    s_world.x[hero] = s_world.xprevious[hero];
    s_scene.drawn_scale = 2u;
    // the tiles of the check have no image at the scale 2, and the compositor refuses them
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((instances_shown()->shown[1].x == REDDO2D_FIXED(20)) &&
                  (instances_shown()->shown[1].y == REDDO2D_FIXED(21)),
              "the scale of the window goes on the place of a turned instance and not on its frame");
    cli_check(shown_of(CHECK_GAME(" image_angle 0.1"), s_atlas_text) &&
                  (instances_shown()->shown[1].type == COMPOSITOR_SPRITE),
              "a turn whose cosine is 1 in 16.16 draws a sprite, as its sine shows it");
}

static void scaled_checked(void)
{
    cli_check(shown_of(CHECK_GAME(" image_xscale 2 image_yscale 2"), s_atlas_text) && red_at(10u, 4u) &&
                  red_at(17u, 11u) && !red_at(9u, 11u) && !red_at(18u, 11u) && !red_at(10u, 3u) && !red_at(17u, 12u),
              "a scale of 2 draws the frame two times as wide and as tall about its origin");
    cli_check(shown_of(CHECK_GAME(" image_xscale 0"), s_atlas_text) && (instances_shown()->shown_count == 1u) &&
                  !red_at(12u, 11u),
              "a scale of 0 draws nothing, and the compositor refuses nothing");
    s_scene.drawn_frames[0].width = 0u;
    s_scene.drawn_frames[1].width = 0u;
    s_world.image_xscale[row_of("hero")] = REDDO2D_FIXED(2);
    cli_check((drawn(REDDO2D_FIXED(1)) == 0u) && (instances_shown()->shown_count == 0u),
              "a frame with no pixels draws nothing at each scale, and the compositor refuses nothing");
}

// The hero is two texels wide at a scale of 8 across. Thus the red goes from 12 to 19 and the green from 20 on
static void filtered_checked(void)
{
    int nearest = shown_of(CHECK_GAME(" image_xscale 8"), CHECK_FILTERED("Nearest, Nearest")) && red_at(12u, 11u) &&
                  red_at(19u, 11u);
    for (unsigned int x = 12u; x < 24u; x += 1u)
    {
        nearest = nearest && (red_at(x, 11u) || (s_pixels[(11u * CHECK_WIDTH) + x] == CHECK_GREEN));
    }
    cli_check(nearest, "a page with the nearest filter gives each pixel one of its texels");
    const int linear = shown_of(CHECK_GAME(" image_xscale 8"), CHECK_FILTERED("Linear, Linear"));
    const Color middle = s_pixels[(11u * CHECK_WIDTH) + 19u];
    cli_check(linear && red_at(12u, 11u) && (((middle >> 16u) & 0xffu) > 0x40u) && (((middle >> 8u) & 0xffu) > 0x40u) &&
                  ((middle >> 24u) == 0xffu),
              "a page with the linear filter blends its texels");
    cli_check(
        shown_of(CHECK_GAME(" image_xscale 8"), CHECK_FILTERED("Linear, MipMapNearestLinear")) && red_at(19u, 11u),
        "MipMapNearestLinear takes the nearest texel, as the first word of the pair is the filter inside an image");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = sizeof(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK,
                             .retained = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR)) &&
                  (map_read() == REDDO2D_READ),
              "the compositor of the check begins, and its map reads");
    images_given();
    turned_checked();
    scaled_checked();
    filtered_checked();
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return cli_on_check();
}
