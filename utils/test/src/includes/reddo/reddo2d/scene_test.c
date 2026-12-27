// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_test.c: the check of the scene of a game. The make gives the sprites in the order of their names. Each has
// its frames, its time and its box, and each image comes once with its path. The draw records a room and its instances
// into the compositor, and the compose gives the pixels of each. The deeper instance draws first, a negative scale
// flips, and a draw between two steps puts an instance and a layer between their two places.
//
// The lights of a game come to the compositor as lamps in their order. The edges of the casters and the normal maps of
// the lit regions come with them. A sprite caster gives the outline of its sprite, mirrored with its instance.
//
// Last, the make refuses a turned region. It also refuses a sprite name past its bound and a tileset with no image.
// Then it refuses a sprite light with no sprite, and a sprite caster with no sprite
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view, and the regions of an atlas of the check
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u
#define CHECK_REGIONS 16u
// the pages of the atlas of the check at most, one past the pages that a scene takes
#define CHECK_ATLAS_PAGES (REDDO2D_PAGES + 1u)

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
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dMap s_map;
static const Reddo2dAtlas *s_atlases[1];
static const Reddo2dMap *s_maps[1];
static embed_u32 s_page[16u * 8u];
static embed_u32 s_tiles[16u * 8u];
static embed_u32 s_sky[8u * 8u];
static Color s_pixels[CHECK_WIDTH * CHECK_HEIGHT];

static const char s_text[] = "game scene\n"
                             "view 32 24\n"
                             "atlas a a.atlas\n"
                             "map one maps/one.tmx\n"
                             "object hero sprite_index a.hero\n"
                             "object coin sprite_index a.coin depth 10\n"
                             "instance coin 4 4\n";

// the hero in two frames with its pivot at 1, 4, and the coin trimmed by 1 pixel on each side, with no pivot
static const char s_atlas_text[] = "a.png\n"
                                   "size: 16, 8\n"
                                   "hero\n"
                                   "  bounds: 0, 0, 4, 4\n"
                                   "  index: 0\n"
                                   "  pivot: 1, 4\n"
                                   "  duration: 100\n"
                                   "hero\n"
                                   "  bounds: 4, 0, 4, 4\n"
                                   "  index: 1\n"
                                   "  pivot: 1, 4\n"
                                   "coin\n"
                                   "  bounds: 8, 0, 4, 4\n"
                                   "  offsets: 1, 1, 6, 6\n";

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
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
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
    s_atlas.pages = s_atlas_pages;
    s_atlas.pages_room = CHECK_ATLAS_PAGES;
    s_atlas.regions = s_regions;
    s_atlas.regions_room = CHECK_REGIONS;
    return EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length_of(text), .atlas = &s_atlas,
                      .line_out = &line, .owner = g_view_owner);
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

// the scene of the game, its atlas and its map made: the answer, with the line of a refusal into `line`
static unsigned int scene_of(unsigned int *line)
{
    s_atlases[0] = &s_atlas;
    s_maps[0] = &s_map;
    return EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                      .atlases = s_atlases, .maps = s_maps, .owner = g_view_owner, .line_out = line);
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
    Raster raster = {CHECK_WIDTH, CHECK_HEIGHT, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return refused;
}

// the pixel at `x`, `y` of the last compose
static Color pixel_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * CHECK_WIDTH) + x];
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

static void made_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of(s_text) == REDDO2D_READ) && (atlas_of(s_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game, its atlas and its map is made");
    const Reddo2dSprite *const coin = &s_scene.sprites[0];
    const Reddo2dSprite *const hero = &s_scene.sprites[1];
    cli_check((s_scene.sprites_count == 2u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = coin->name, .other = "a.coin", .bytes = 7u) == 0) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = hero->name, .other = "a.hero", .bytes = 7u) == 0),
              "each sprite is the atlas and its region, in the order of their names");
    cli_check((hero->frames == 2u) && (hero->speed == (embed_i32)(65536000u / 6000u)) && (coin->frames == 1u) &&
                  (coin->speed == REDDO2D_FIXED(1)),
              "a sprite has the frames of its region, and a step moves the share of a frame that its time gives");
    cli_check((hero->left == REDDO2D_FIXED(-1)) && (hero->top == REDDO2D_FIXED(-4)) &&
                  (hero->right == REDDO2D_FIXED(3)) && (coin->left == REDDO2D_FIXED(1)) &&
                  (coin->top == REDDO2D_FIXED(1)) && (coin->bottom == REDDO2D_FIXED(5)),
              "the box of a sprite goes from its pivot, else from the top left of its frame before the trim");
    cli_check((s_scene.bases == 3u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_scene.images[1].path, .other = "maps/sky.png",
                              .bytes = 13u) == 0) &&
                  (s_scene.page_image[0][0] == 0u) && (s_scene.layer_image[0][0] == 1u) &&
                  (s_scene.tileset_image[0][0] == 2u),
              "each image has its path from the folder of the game, and a handle in the order of the paths");
    cli_check((s_scene.images_count == 9u) && (s_scene.images[4].kind == REDDO2D_SCENE_NORMALS) &&
                  (s_scene.images[4].part == 1u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_scene.images[4].path, .other = "maps/sky_n.png",
                              .bytes = 15u) == 0) &&
                  (s_scene.images[8].kind == REDDO2D_SCENE_MASK) && (s_scene.images[8].part == 2u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_scene.images[8].path, .other = "maps/tiles_m.png",
                              .bytes = 17u) == 0),
              "each image has its normal map at the images after it, then its mask, each beside it with its suffix");
    int named = 1;
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        const int base = image < s_scene.bases;
        named = named &&
                (s_scene.companion[REDDO2D_COMPANION_NORMALS][image] == (base ? (image + 3u) : REDDO2D_NONE)) &&
                (s_scene.companion[REDDO2D_COMPANION_MASK][image] == (base ? (image + 6u) : REDDO2D_NONE));
    }
    cli_check(named, "the scene names the normal map and the mask of each image of a file, and none of each other one");
    cli_check((s_scene.layer_place[0][0] == REDDO2D_LAYER_FAR) && (s_scene.layer_place[0][1] == REDDO2D_LAYER_NEAR) &&
                  (s_scene.layer_place[0][3] == REDDO2D_LAYER_FRONT),
              "an image before the tiles is far, the tiles under the objects are near, and the rest is in front");
}

static void drawn_checked(void)
{
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)),
              "the compositor of the check begins");
    const int open = EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor,
                                .surface = 0u, .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK,
                                .retained = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR));
    cli_check(open, "the surface of the view opens");
    images_given();
    unsigned int line = 0u;
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world begins with the sprites of the scene");
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw records each command");
    cli_check((pixel_at(1u, 1u) == CHECK_WHITE) && (pixel_at(12u, 20u) == CHECK_GRAY) &&
                  (pixel_at(26u, 12u) == CHECK_YELLOW) && (pixel_at(20u, 4u) == CHECK_BLACK),
              "the image layer, the ground and the tile in front come at their places");
    cli_check((pixel_at(6u, 6u) == CHECK_BLUE) && (pixel_at(11u, 9u) == CHECK_RED) && (pixel_at(10u, 9u) != CHECK_RED),
              "each instance comes at its place less the origin of its frame");
    const CompositorLayer *const layer = &s_compositor.surface[0].layer[REDDO2D_LAYER_INSTANCES];
    cli_check((layer->shown_count == 2u) && (layer->shown[0].x == REDDO2D_FIXED(5)) &&
                  (layer->shown[1].x == REDDO2D_FIXED(11)),
              "the deeper instance draws first");
    const unsigned int hero = row_of("hero");
    s_world.image_xscale[hero] = REDDO2D_FIXED(-1);
    s_world.image_index[hero] = REDDO2D_FIXED(1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((pixel_at(9u, 9u) == CHECK_GREEN) && (pixel_at(13u, 9u) != CHECK_GREEN) &&
                  (layer->shown[1].flip == COMPOSITOR_FLIP_ACROSS),
              "a negative scale flips the frame about its origin, at the frame of its image index");
    s_world.image_xscale[hero] = REDDO2D_FIXED(1);
    s_world.hspeed[hero] = REDDO2D_FIXED(4);
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    (void)drawn(REDDO2D_FIXED(1) / 2);
    cli_check(layer->shown[1].x == REDDO2D_FIXED(13), "a draw between two steps puts an instance between its places");
    s_world.layer_xprevious[0] = REDDO2D_FIXED(8);
    s_world.layer_x[0] = REDDO2D_FIXED(16);
    (void)drawn(REDDO2D_FIXED(1) / 2);
    cli_check((pixel_at(13u, 1u) == CHECK_WHITE) && (pixel_at(1u, 1u) != CHECK_WHITE),
              "a layer draws between the two places that its speed gives");
}

// the hero at `place` across the room in both of its steps, and the view of the world at `view`, each in 16.16
static void snap_placed(unsigned int hero, embed_i32 place, embed_i32 view)
{
    s_world.x[hero] = place;
    s_world.xprevious[hero] = place;
    s_world.view_x = view;
    s_world.view_xprevious = view;
}

// The world drawn with the snap `snapping`. The answer is the place across of the hero, and the place across of the
// first tile of the ground goes into `ground`
static embed_i32 snap_drawn(unsigned int snapping, embed_i32 *ground)
{
    const CompositorSurface *const surface = &s_compositor.surface[0];
    s_game.grid_snapping = snapping;
    (void)drawn(REDDO2D_FIXED(1));
    *ground = surface->layer[REDDO2D_LAYER_NEAR].shown[0].x;
    return surface->layer[REDDO2D_LAYER_INSTANCES].shown[1].x;
}

// The places of the hero and of the ground, with no snap and with the snap. A region starts at a whole pixel of the
// window, and thus a region with no snap rounds down. The snap goes to the nearest pixel. A sprite with a scale keeps
// the parts of a pixel where the game does not snap. Only the draw snaps, and the world keeps each place
static void snapped_checked(void)
{
    const unsigned int hero = row_of("hero");
    embed_i32 ground = 0;
    s_world.hspeed[hero] = 0;
    snap_placed(hero, REDDO2D_FIXED(12) + 0xA000, 0);
    cli_check(snap_drawn(REDDO2D_SNAPPING_NONE, &ground) == REDDO2D_FIXED(11),
              "a sprite with no snap starts at the whole pixel before it");
    cli_check(snap_drawn(REDDO2D_SNAPPING_PIXEL, &ground) == REDDO2D_FIXED(12),
              "0.625 of a pixel snaps to the next pixel");
    snap_placed(hero, REDDO2D_FIXED(12) + 0x6000, 0);
    cli_check((snap_drawn(REDDO2D_SNAPPING_PIXEL, &ground) == REDDO2D_FIXED(11)) &&
                  (s_world.x[hero] == (REDDO2D_FIXED(12) + 0x6000)),
              "0.375 snaps back, and the world keeps its place");
    // the view snaps to 0. The hero then stands at 13 in the view, less its pivot, and the ground stands at 0
    snap_placed(hero, REDDO2D_FIXED(12) + 0xA000, 0x4000);
    cli_check((snap_drawn(REDDO2D_SNAPPING_NONE, &ground) == REDDO2D_FIXED(11)) && (ground == REDDO2D_FIXED(-1)),
              "a view with no snap moves the sprites and the tiles by its part of a pixel");
    cli_check((snap_drawn(REDDO2D_SNAPPING_PIXEL, &ground) == REDDO2D_FIXED(12)) && (ground == 0) &&
                  (s_world.view_x == 0x4000),
              "the view snaps as a sprite does, and the world keeps its view");
    // the view of an editor keeps its place, and the room under it snaps
    const Reddo2dSceneView seen = {0x4000, 0, REDDO2D_FIXED(CHECK_WIDTH), REDDO2D_FIXED(CHECK_HEIGHT), EMBED_NULL};
    snap_placed(hero, REDDO2D_FIXED(12) + 0xA000, 0);
    (void)EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner,
                     .world_read = &s_world, .compositor = &s_compositor, .surface = 0u, .alpha = REDDO2D_FIXED(1),
                     .seen = &seen);
    const CompositorSurface *const surface = &s_compositor.surface[0];
    cli_check((surface->layer[REDDO2D_LAYER_NEAR].shown[0].x == REDDO2D_FIXED(-1)) &&
                  (surface->layer[REDDO2D_LAYER_INSTANCES].shown[1].x == REDDO2D_FIXED(11)),
              "the view of an editor does not snap");
    s_world.layer_x[1] = 0x9000;
    s_world.layer_xprevious[1] = 0x9000;
    cli_check((snap_drawn(REDDO2D_SNAPPING_NONE, &ground) != 0) && (ground == 0),
              "a layer with no snap starts at the whole pixel before it");
    cli_check((snap_drawn(REDDO2D_SNAPPING_PIXEL, &ground) != 0) && (ground == REDDO2D_FIXED(1)),
              "a layer of the map snaps to the nearest pixel");
    s_world.layer_x[1] = 0;
    s_world.layer_xprevious[1] = 0;
    s_world.image_xscale[hero] = REDDO2D_FIXED(2);
    cli_check(snap_drawn(REDDO2D_SNAPPING_NONE, &ground) == (REDDO2D_FIXED(10) + 0xA000),
              "a sprite with a scale and no snap keeps its part of a pixel");
    cli_check(snap_drawn(REDDO2D_SNAPPING_PIXEL, &ground) == REDDO2D_FIXED(11), "a sprite with a scale snaps too");
    s_world.image_xscale[hero] = REDDO2D_FIXED(1);
    s_game.grid_snapping = REDDO2D_SNAPPING_NONE;
}

// A game of three lights: the sun over all, a spot on the hero, and the coin as the sprite of a light. The box of the
// mask of the hero is a caster, and the light of the coin draws first
static const char s_lit_text[] = "game lit\n"
                                 "view 32 24\n"
                                 "atlas a a.atlas\n"
                                 "map one maps/one.tmx\n"
                                 "light sun global intensity 0.5 rendering_layers 3\n"
                                 "light torch spot outer_radius 10 direction 0 cookie a.coin shadow_color 102030 "
                                 "shadow_length 6 shadow_angle 90 shadow_side_softness 0.5 shadow_back_softness 1 "
                                 "shadow_alpha 0.5 rendering_layers 0,2\n"
                                 "light halo sprite sprite a.coin order -1\n"
                                 "object hero sprite_index a.hero light torch light_x 2 light_y -1 shadow_caster "
                                 "collider_2d\n"
                                 "object coin sprite_index a.coin depth 10 light halo\n"
                                 "instance coin 4 4\n";

// the room of the check with its ground a shadow caster
static const char s_lit_map_text[] =
    "<map orientation=\"orthogonal\" width=\"4\" height=\"3\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"2\" columns=\"2\">\n"
    "  <image source=\"tiles.png\" width=\"16\" height=\"8\"/>\n"
    "  <tile id=\"0\"><properties><property name=\"shadow\" type=\"bool\" value=\"true\"/></properties></tile>\n"
    " </tileset>\n"
    " <imagelayer name=\"sky\"><image source=\"sky.png\" width=\"8\" height=\"8\"/></imagelayer>\n"
    " <layer name=\"ground\" width=\"4\" height=\"3\"><data encoding=\"csv\">0,0,0,0,0,0,0,0,1,1,1,1</data></layer>\n"
    " <objectgroup name=\"things\"><object type=\"hero\" x=\"12\" y=\"12\"/></objectgroup>\n"
    "</map>\n";

// whether `value` lies inside a thousandth of `expected`
static int near(float value, float expected)
{
    const float gap = value - expected;
    return (gap < 0.001f) && (gap > -0.001f);
}

// whether the edge `edge` of the surface goes from x0, y0 to x1, y1
static int edge_is(unsigned int edge, float x0, float y0, float x1, float y1)
{
    const CompositorEdge *const at = &s_compositor.surface[0].edge[edge];
    return near(at->x0, x0) && near(at->y0, y0) && near(at->x1, x1) && near(at->y1, y1);
}

// whether the edge `edge` of the surface names the shape of the `count` edges from the edge `first`
static int edge_shaped(unsigned int edge, embed_u32 first, embed_u32 count)
{
    const CompositorEdge *const at = &s_compositor.surface[0].edge[edge];
    return (at->first == first) && (at->count == count);
}

// whether an edge of the surface goes from x0, y0 to x1, y1 and casts as `cast` says
static int edge_found(float x0, float y0, float x1, float y1, embed_u32 cast)
{
    const CompositorSurface *const surface = &s_compositor.surface[0];
    int found = 0;
    for (unsigned int at = 0u; at < surface->edges; at += 1u)
    {
        found |= edge_is(at, x0, y0, x1, y1) && (surface->edge[at].cast == cast);
    }
    return found;
}

// the 3 points of a shape caster of the check, from the place of its instance in 16.16
static Reddo2dCasterPoint s_triangle[3] = {
    {0u, 0, 0, 0u, 0u}, {0u, REDDO2D_FIXED(4), 0, 0u, 0u}, {0u, REDDO2D_FIXED(4), REDDO2D_FIXED(4), 0u, 0u}};

// the 4 points of a square shape caster of the check, 4 pixels on a side, from the place of its instance in 16.16
static Reddo2dCasterPoint s_square[4] = {{0u, 0, 0, 0u, 0u},
                                         {0u, REDDO2D_FIXED(4), 0, 0u, 0u},
                                         {0u, REDDO2D_FIXED(4), REDDO2D_FIXED(4), 0u, 0u},
                                         {0u, 0, REDDO2D_FIXED(4), 0u, 0u}};

// The trim edge of the box caster of the hero insets its box, and a trim past half of the box casts nothing. Then the
// square of the coin overlaps the corner of that box. In one composite group, the two cast the outline of their union.
// An edge that goes into the other shape casts no shadow, and its part outside comes after the edges. In two groups,
// neither cuts the other. Last, the values go back
static void composites_checked(unsigned int hero)
{
    embed_i32 *const value = s_game.objects[s_world.object[hero]].value;
    const CompositorSurface *const surface = &s_compositor.surface[0];
    value[REDDO2D_OBJECT_TRIM_EDGE] = REDDO2D_FIXED(1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 12.0f, 9.0f, 12.0f, 11.0f) &&
                  edge_is(2u, 14.0f, 11.0f, 14.0f, 9.0f),
              "a trim edge insets the shape of a caster by its pixels before it casts");
    value[REDDO2D_OBJECT_TRIM_EDGE] = REDDO2D_FIXED(2);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check(surface->edges == 10u, "a trim edge of half the shape or more leaves no shape to cast");
    value[REDDO2D_OBJECT_TRIM_EDGE] = 0;
    const unsigned int coin = row_of("coin");
    Reddo2dObject *const square = &s_game.objects[s_world.object[coin]];
    Reddo2dCasterPoint *const points = s_game.caster_points;
    s_game.caster_points = s_square;
    square->caster_first = 0u;
    square->caster_points = 4u;
    square->value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_SHAPE_EDITOR);
    const embed_i32 place[2] = {s_world.x[coin], s_world.y[coin]};
    s_world.x[coin] = REDDO2D_FIXED(13);
    s_world.xprevious[coin] = REDDO2D_FIXED(13);
    s_world.y[coin] = REDDO2D_FIXED(10);
    s_world.yprevious[coin] = REDDO2D_FIXED(10);
    value[REDDO2D_OBJECT_COMPOSITE] = REDDO2D_FIXED(1);
    square->value[REDDO2D_OBJECT_COMPOSITE] = REDDO2D_FIXED(2);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 18u) && edge_found(11.0f, 12.0f, 15.0f, 12.0f, 1u) &&
                  edge_found(13.0f, 10.0f, 17.0f, 10.0f, 1u),
              "two casters of two composite groups do not cut each other");
    square->value[REDDO2D_OBJECT_COMPOSITE] = REDDO2D_FIXED(1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 22u) && edge_found(11.0f, 12.0f, 15.0f, 12.0f, 0u) &&
                  edge_found(13.0f, 10.0f, 17.0f, 10.0f, 0u) && edge_found(11.0f, 12.0f, 13.0f, 12.0f, 1u) &&
                  edge_found(15.0f, 10.0f, 15.0f, 8.0f, 1u) && edge_found(15.0f, 10.0f, 17.0f, 10.0f, 1u) &&
                  edge_found(13.0f, 14.0f, 13.0f, 12.0f, 1u) && edge_found(11.0f, 8.0f, 11.0f, 12.0f, 1u) &&
                  edge_found(17.0f, 10.0f, 17.0f, 14.0f, 1u),
              "two casters of one composite group cast the outline of their union");
    value[REDDO2D_OBJECT_COMPOSITE] = 0;
    square->value[REDDO2D_OBJECT_COMPOSITE] = 0;
    square->value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_NONE);
    square->caster_points = 0u;
    s_game.caster_points = points;
    s_world.x[coin] = place[0];
    s_world.xprevious[coin] = place[0];
    s_world.y[coin] = place[1];
    s_world.yprevious[coin] = place[1];
}

// The live limbs of the hero in the check: one slot of one capsule 4 pixels long, on a bone along x. Its rig has 3
// points, the origin and the end of the bone and a point 2 pixels below the origin. The body of the slot goes from the
// first point to the second
static Reddo2dLiveCapsule s_limb = {0, 0, REDDO2D_FIXED(4), 0, REDDO2D_FIXED(1), 0xFFFFFFFFu};
static Reddo2dLiveJoint s_limb_joint = {
    0u, 1u, {REDDO2D_FIXED(1), 0, 0, REDDO2D_FIXED(1), 0, 0}, REDDO2D_FIXED(1), 0xFFFFFFFFu};
static unsigned char s_limb_order[1] = {0u};
static Reddo2dLiveRig s_limb_rig = {3u, {REDDO2D_LIVE_NO_POINT, 0u, 0u}, {0u}, {0u}, {{0, 0}},
                                    0u, {{{0}, 0u, 0u, 0u, 0, 0}}};
static Reddo2dLiveBody s_limb_body[1] = {{0u, 1u}};
static embed_i32 s_limb_targets[REDDO2D_LIVE_POINTS * 2u] = {0, 0, REDDO2D_FIXED(4), 0, 0, REDDO2D_FIXED(2)};
static const Reddo2dLive s_limbs = {&s_limb, 1u,          &s_limb_joint, s_limb_order,   1u,
                                    1u,      &s_limb_rig, s_limb_body,   s_limb_targets, s_limb_targets};

// The hero takes the live limbs of the check. A sprite skin casts the box of the points of its bones, and a collider
// with no ragdoll casts the box of its mask. Then the hero takes a ragdoll whose bone goes down from 10, 10 to 10, 14.
// The collider casts the box of the body along that bone, and its capsule. Last, the hero and its values go back
static void skins_checked(unsigned int hero)
{
    embed_i32 *const value = s_game.objects[s_world.object[hero]].value;
    const CompositorSurface *const surface = &s_compositor.surface[0];
    const unsigned int sprite = s_world.sprite[hero];
    const unsigned int first = s_scene.first[sprite];
    const unsigned int frames[2] = {s_scene.live_frame[first], s_scene.live_frame[first + 1u]};
    s_scene.live_frame[first] = 0u;
    s_scene.live_frame[first + 1u] = 0u;
    s_scene.live[sprite] = &s_limbs;
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_SKIN);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 12.0f, 12.0f, 12.0f, 14.0f) &&
                  edge_is(2u, 16.0f, 14.0f, 16.0f, 12.0f),
              "a sprite skin casts the box of the points of the bones of its live limbs");
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_RENDERER);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check(
        (surface->edges == 18u) && edge_is(0u, 16.414214f, 13.0f, 17.0f, 12.414214f) &&
            edge_is(3u, 16.414214f, 11.0f, 11.585786f, 11.0f) && edge_is(4u, 11.585786f, 11.0f, 11.0f, 11.585786f),
        "a sprite renderer of live limbs casts a shape of eight sides about each capsule, its sides on the capsule");
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_COLLIDER_2D);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 11.0f, 8.0f, 11.0f, 12.0f),
              "a collider of live limbs with no ragdoll casts the box of its mask");
    const unsigned int held = s_world.ragdoll[hero];
    const Reddo2dLive *const kept = s_world.ragdoll_live[0];
    PhysicsRagdoll *const ragdoll = &s_world.ragdolls[0];
    ragdoll->count = 2u;
    ragdoll->x[0] = REDDO2D_FIXED(10);
    ragdoll->y[0] = REDDO2D_FIXED(10);
    ragdoll->x[1] = REDDO2D_FIXED(10);
    ragdoll->y[1] = REDDO2D_FIXED(14);
    for (unsigned int point = 0u; point < 2u; point += 1u)
    {
        ragdoll->x_previous[point] = ragdoll->x[point];
        ragdoll->y_previous[point] = ragdoll->y[point];
    }
    s_world.ragdoll[hero] = 0u;
    s_world.ragdoll_live[0] = &s_limbs;
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 11.0f, 9.0f, 9.0f, 9.0f) && edge_is(1u, 9.0f, 9.0f, 9.0f, 15.0f) &&
                  edge_is(2u, 9.0f, 15.0f, 11.0f, 15.0f) && edge_is(3u, 11.0f, 15.0f, 11.0f, 9.0f),
              "a collider of a ragdoll casts the box of each body along its bone, round each capsule of its slot");
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_SKIN);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 10.0f, 10.0f, 10.0f, 14.0f) &&
                  edge_is(2u, 12.0f, 14.0f, 12.0f, 10.0f),
              "a sprite skin of a ragdoll casts the box of the points of the ragdoll and of the pose");
    s_world.ragdoll[hero] = held;
    s_world.ragdoll_live[0] = kept;
    *ragdoll = (PhysicsRagdoll){0};
    s_scene.live[sprite] = EMBED_NULL;
    s_scene.live_frame[first] = frames[0];
    s_scene.live_frame[first + 1u] = frames[1];
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_COLLIDER_2D);
}

// The command of the sprite of the hero on the layer of the instances, in the last draw. The compositor swaps its two
// lists of commands at each draw, and so the place of the command changes
static const CompositorCommand *hero_shown(void)
{
    return &s_compositor.surface[0].layer[REDDO2D_LAYER_INSTANCES].shown[1];
}

// The options of the caster of the hero, each put into its object and drawn. The casting option sets which edges cast
// and the role of the sprite. The caster layers and the alpha cutoff go to the edges and to the sprite. A shape caster
// gives the edges of its points, else the box of its mask. Last, the values of the hero go back
static void options_checked(unsigned int hero)
{
    Reddo2dObject *const object = &s_game.objects[s_world.object[hero]];
    embed_i32 *const value = object->value;
    const CompositorSurface *const surface = &s_compositor.surface[0];
    const CompositorEdge *const edge = surface->edge;
    value[REDDO2D_OBJECT_CASTING_OPTION] = REDDO2D_FIXED(REDDO2D_CASTING_NONE);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 10u) && (hero_shown()->shadow == COMPOSITOR_SHADOW_UNSHADOWED),
              "a caster that casts no shadow gives no edge, and its sprite still keeps the shadow off");
    value[REDDO2D_OBJECT_CASTING_OPTION] = REDDO2D_FIXED(REDDO2D_CASTING_SELF);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 10u) && (hero_shown()->shadow == COMPOSITOR_SHADOW_SELF),
              "a caster of self shadows alone gives no edge, and its sprite takes its own shadow");
    value[REDDO2D_OBJECT_CASTING_OPTION] = REDDO2D_FIXED(REDDO2D_CASTING_CAST_AND_SELF);
    value[REDDO2D_OBJECT_ALPHA_CUTOFF] = REDDO2D_FIXED(1) / 2;
    object->caster_layers = 1u << REDDO2D_LAYER_INSTANCES;
    (void)drawn(REDDO2D_FIXED(1));
    const CompositorCommand *const shown = hero_shown();
    cli_check((surface->edges == 14u) && (edge[0].cast == 1u) && (edge[0].self == 1u) &&
                  (edge[0].layers == (1u << REDDO2D_LAYER_INSTANCES)) && (shown->shadow == COMPOSITOR_SHADOW_SELF) &&
                  (shown->cutoff == 128u) && (shown->caster_layers == (1u << REDDO2D_LAYER_INSTANCES)),
              "a caster that casts and self shadows gives its edges and its sprite its layers and its cutoff");
    s_world.flags[hero] &= ~REDDO2D_VISIBLE;
    value[REDDO2D_OBJECT_CASTING_OPTION] = REDDO2D_FIXED(REDDO2D_CASTING_SELF);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && (edge[0].cast == 0u) && (edge[0].self == 1u) && (edge[0].fills == 1u),
              "a caster of self shadows alone that draws no sprite fills the self plane with its shape");
    s_world.flags[hero] |= REDDO2D_VISIBLE;
    value[REDDO2D_OBJECT_CASTING_OPTION] = REDDO2D_FIXED(REDDO2D_CASTING_CAST);
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_SHAPE_EDITOR);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 11.0f, 8.0f, 11.0f, 12.0f),
              "a shape caster with no points casts the box of its mask");
    Reddo2dCasterPoint *const points = s_game.caster_points;
    s_game.caster_points = s_triangle;
    object->caster_first = 0u;
    object->caster_points = 3u;
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 13u) && edge_is(0u, 12.0f, 12.0f, 16.0f, 12.0f) &&
                  edge_is(2u, 16.0f, 16.0f, 12.0f, 12.0f) && edge_shaped(1u, 0u, 3u),
              "a shape caster casts the edges of its points from the place of its instance");
    s_game.caster_points = points;
    object->caster_points = 0u;
    object->caster_layers = 0xFu;
    value[REDDO2D_OBJECT_SHADOW_CASTER] = REDDO2D_FIXED(REDDO2D_CASTER_COLLIDER_2D);
    value[REDDO2D_OBJECT_ALPHA_CUTOFF] = REDDO2D_FIXED(1) / 10;
    cli_check((hero_shown()->rendering == REDDO2D_RENDERING_DEFAULT) && (hero_shown()->unlit == 0u) &&
                  (hero_shown()->normals != 0u),
              "a lit sprite on the Default layer reads its normal map");
    object->rendering = 1u << 2u;
    value[REDDO2D_OBJECT_MATERIAL] = REDDO2D_FIXED(REDDO2D_MATERIAL_UNLIT);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((hero_shown()->rendering == (1u << 2u)) && (hero_shown()->unlit == 1u) && (hero_shown()->normals == 0u),
              "a sprite takes the rendering layers of its object, and an unlit sprite reads no normal map");
    object->rendering = REDDO2D_RENDERING_DEFAULT;
    value[REDDO2D_OBJECT_MATERIAL] = REDDO2D_FIXED(REDDO2D_MATERIAL_LIT);
}

// The sprites drawn from an image past the images of the scene, as a page of a larger scale is. Each reads the normal
// map and the mask that the scene names for that image, and none where it names none. Last, the image of each frame
// goes back
static void other_image_checked(void)
{
    const unsigned int other = s_scene.images_count;
    for (unsigned int image = other; image < (other + 3u); image += 1u)
    {
        (void)EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = image,
                         .pixels = s_page, .width = 16u, .height = 8u);
    }
    for (unsigned int frame = 0u; frame < s_scene.frames_count; frame += 1u)
    {
        s_scene.drawn_frames[frame].image = other;
    }
    // each draw gives the layer the commands that it shows
    const CompositorLayer *const layer = &s_compositor.surface[0].layer[REDDO2D_LAYER_INSTANCES];
    cli_check((drawn(REDDO2D_FIXED(1)) == 0u) && (layer->shown[0].image == other) && (layer->shown[0].normals == 0u) &&
                  (layer->shown[0].mask == 0u),
              "a page past the images with no companion reads none");
    s_scene.companion[REDDO2D_COMPANION_NORMALS][other] = other + 1u;
    s_scene.companion[REDDO2D_COMPANION_MASK][other] = other + 2u;
    cli_check((drawn(REDDO2D_FIXED(1)) == 0u) && (layer->shown[0].normals == (other + 2u)) &&
                  (layer->shown[0].mask == (other + 3u)),
              "a page past the images reads the normal map and the mask that the scene names for it");
    s_scene.companion[REDDO2D_COMPANION_NORMALS][other] = REDDO2D_NONE;
    s_scene.companion[REDDO2D_COMPANION_MASK][other] = REDDO2D_NONE;
    for (unsigned int frame = 0u; frame < s_scene.frames_count; frame += 1u)
    {
        s_scene.drawn_frames[frame].image = s_scene.frames[frame].image;
    }
    (void)drawn(REDDO2D_FIXED(1));
}

static void lights_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of(s_lit_text) == REDDO2D_READ) && (atlas_of(s_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_lit_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game with lights is made");
    cli_check((s_scene.light_sprite[2] == 0u) && (s_scene.light_sprite[0] == REDDO2D_NONE) &&
                  (s_scene.shadow_bit[0] == 1u),
              "a sprite light has the place of its sprite, and the flag shadow of the map has its bit");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u),
              "the compositor of the lights begins");
    images_given();
    (void)EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor,
                     .image = s_scene.bases, .pixels = s_page, .width = 16u, .height = 8u);
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world of the lights begins");
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw gives each lamp, edge and command");
    const CompositorSurface *const surface = &s_compositor.surface[0];
    const CompositorLamp *const lamp = surface->lamp;
    cli_check((surface->lamps == 3u) && (lamp[0].kind == COMPOSITOR_LAMP_SPRITE) &&
                  (lamp[1].kind == COMPOSITOR_LAMP_GLOBAL) && (lamp[2].kind == COMPOSITOR_LAMP_SPOT),
              "the lamps come in their order, the least first, and in the order of the gather inside one order");
    int named = 1;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        // the low word of the key of a lamp is its place in the gather
        const embed_u32 light = s_scene.lamp_light[(embed_u32)(s_scene.lamp_order[at] & 0xffffffffu)];
        named = named && (light < s_game.count.lights) && (s_game.lights[light].kind == lamp[at].kind);
    }
    cli_check(named, "the scene names the light of the game that gave each lamp");
    cli_check((s_scene.light_cell != EMBED_NULL) && (s_compositor.room == s_scene.light_room) &&
                  (s_compositor.lamps_room == s_scene.lamps_room) && (s_scene.lamps_room >= 3u) &&
                  (s_compositor.edges_room == s_scene.edges_room) && (s_scene.edges_room >= surface->edges),
              "the first frame takes one cell for its lamps, points and edges, and the compositor takes its tables "
              "in that cell");
    cli_check(near(lamp[2].x, 14.0f) && near(lamp[2].y, 11.0f) && near(lamp[2].facing_x, 1.0f) &&
                  near(lamp[2].facing_y, 0.0f) && near(lamp[2].outer_radius, 10.0f),
              "the light of an instance comes at its place plus the place of the light, and faces its direction");
    cli_check(near(lamp[0].left, 5.0f) && near(lamp[0].top, 5.0f) && near(lamp[0].wide, 4.0f) &&
                  (lamp[0].source_x == 8u) && (lamp[0].image == 0u),
              "a sprite light covers the first frame of its sprite at the place of the instance");
    cli_check((lamp[2].cookie == 1u) && (lamp[2].image == 0u) && (lamp[2].source_x == 8u) && near(lamp[2].left, 4.0f) &&
                  near(lamp[2].top, 1.0f) && near(lamp[2].wide, 20.0f) && near(lamp[2].high, 20.0f) &&
                  (lamp[2].shadow_color == 0x00102030u) && (lamp[2].volume_color == 0x00ffffffu) &&
                  (lamp[0].cookie == 0u),
              "a spot with a cookie covers the box of its radius with the first frame of its cookie, and keeps its "
              "shadow color and the volume color of its color");
    cli_check(near(lamp[2].shadow_strength, 0.375f) && near(lamp[2].shadow_softness, 0.15f) &&
                  near(lamp[2].shadow_length, 6.0f) && near(lamp[2].shadow_way_x, 0.0f) &&
                  near(lamp[2].shadow_way_y, -1.0f) && near(lamp[2].shadow_back, 0.3f) &&
                  near(lamp[1].shadow_way_x, 0.0f) && near(lamp[1].shadow_way_y, 0.0f),
              "the shadow alpha scales the strength and the side softness the softness, the angle aims the shadow up, "
              "and the back band is the back softness times the softness");
    cli_check((lamp[2].rendering == 5u) && (lamp[0].rendering == REDDO2D_RENDERING_DEFAULT),
              "a lamp takes the rendering layers of its light");
    cli_check((lamp[1].kind == COMPOSITOR_LAMP_GLOBAL) && (lamp[1].rendering == 0u),
              "a global light lights each rendering layer, whatever layers its line names");
    cli_check(
        (surface->edges == 14u) && edge_is(0u, 11.0f, 8.0f, 11.0f, 12.0f) && edge_is(3u, 15.0f, 8.0f, 11.0f, 8.0f) &&
            edge_is(4u, 0.0f, 16.0f, 0.0f, 24.0f),
        "a box caster gives the four sides of its mask, and the ground gives each side that no shadow tile covers");
    cli_check(edge_shaped(0u, 0u, 4u) && edge_shaped(3u, 0u, 4u) && edge_shaped(4u, 0u, 0u),
              "the sides of a box caster name the box as their shape, and the side of a tile names no shape");
    const CompositorLayer *const layer = &s_compositor.surface[0].layer[REDDO2D_LAYER_INSTANCES];
    cli_check((layer->shown_count == 2u) && (layer->shown[0].normals == (s_scene.bases + 1u)) &&
                  (layer->shown[0].mask == 0u),
              "a region on a lit layer reads the normal map of its page, and a page with no mask reads none");
    other_image_checked();
    const CompositorEdge *const edge = s_compositor.surface[0].edge;
    cli_check((edge[0].cast == 1u) && (edge[0].self == 0u) && (edge[0].fills == 0u) && (edge[4].cast == 1u) &&
                  (edge[4].fills == 0u),
              "each edge casts, and the shape of a caster that draws its sprite does not fill the planes");
    const embed_u32 room_layers = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR) |
                                  (1u << REDDO2D_LAYER_INSTANCES) | (1u << REDDO2D_LAYER_FRONT);
    cli_check((layer->shown[0].shadow == COMPOSITOR_SHADOW_TAKES) &&
                  (layer->shown[1].shadow == COMPOSITOR_SHADOW_UNSHADOWED) && (layer->shown[1].cutoff == 26u) &&
                  (layer->shown[1].caster_layers == room_layers),
              "the sprite of a caster is its renderer on each layer of the room, with the cutoff of Unity, and a "
              "sprite of no caster takes the shadow");
    const CompositorLayer *const ground = &s_compositor.surface[0].layer[s_scene.layer_place[0][1]];
    const CompositorLayer *const sky = &s_compositor.surface[0].layer[s_scene.layer_place[0][0]];
    cli_check((ground->shown_count != 0u) && (ground->shown[0].shadow == COMPOSITOR_SHADOW_UNSHADOWED) &&
                  (sky->shown_count != 0u) && (sky->shown[0].shadow == COMPOSITOR_SHADOW_TAKES),
              "a tile with the flag shadow is the renderer of a caster, and an image layer takes the shadow");
    const unsigned int hero = row_of("hero");
    s_world.flags[hero] &= ~REDDO2D_VISIBLE;
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((edge[0].fills == 1u) && (edge[3].fills == 1u) && (layer->shown_count == 1u),
              "the shape of a caster that draws no sprite fills the planes in place of its renderer");
    s_world.flags[hero] |= REDDO2D_VISIBLE;
    const void *const first_cell = s_scene.light_cell;
    const unsigned int first_edges = s_scene.edges_room;
    options_checked(hero);
    composites_checked(hero);
    skins_checked(hero);
    s_world.image_xscale[hero] = REDDO2D_FIXED(-1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((s_scene.edges_room > first_edges) && (s_scene.light_cell != first_cell) &&
                  (s_compositor.room == s_scene.light_room) && (s_compositor.edges_room == s_scene.edges_room),
              "a frame of more edges than the room takes a larger cell, and the compositor moves its tables into it");
    const CompositorLamp *const turned = s_compositor.surface[0].lamp;
    cli_check(near(turned[2].x, 10.0f) && near(turned[2].facing_x, -1.0f),
              "a negative scale mirrors the place and the direction of the light of an instance");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(
        (game_of("game g\nview 32 24\natlas a a.atlas\nmap one maps/one.tmx\nlight halo sprite sprite a.none\n") ==
         REDDO2D_READ) &&
            (atlas_of(s_atlas_text) == REDDO2D_READ) && (map_of(s_map_text) == REDDO2D_READ) &&
            (scene_of(&line) == REDDO2D_NAME_UNKNOWN) && (line == 5u),
        "a sprite light whose sprite the atlas does not hold does not draw, at the line of the light");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of("game g\nview 32 24\natlas a a.atlas\nmap one maps/one.tmx\nlight cone spot cookie a.none\n") ==
               REDDO2D_READ) &&
                  (atlas_of(s_atlas_text) == REDDO2D_READ) && (map_of(s_map_text) == REDDO2D_READ) &&
                  (scene_of(&line) == REDDO2D_NAME_UNKNOWN) && (line == 5u),
              "a light whose cookie the atlas does not hold does not draw, at the line of the light");
}

// A game whose hero and ball cast the outlines of their sprites, under the spot of the hero
static const char s_outline_text[] = "game outline\n"
                                     "view 32 24\n"
                                     "atlas a a.atlas\n"
                                     "map one maps/one.tmx\n"
                                     "light torch spot outer_radius 10 direction 0\n"
                                     "object hero sprite_index a.hero light torch light_x 2 light_y -1 "
                                     "shadow_caster sprite_renderer\n"
                                     "object ball sprite_index a.disc shadow_caster sprite_renderer\n"
                                     "object shade sprite_index a.hero mask_index a.disc alpha_cutoff 0.5 "
                                     "shadow_caster sprite_renderer\n";

// The hero in two frames with its pivot at 1, 4. Its first frame is an L of 7 pixels, and its second a square of 2
// under a row of 2 at a quarter of an alpha. Last is the disc of radius 30 about its pivot at 32, 32
static const char s_outline_atlas_text[] = "a.png\n"
                                           "size: 72, 64\n"
                                           "disc\n"
                                           "  bounds: 8, 0, 64, 64\n"
                                           "  pivot: 32, 32\n"
                                           "hero\n"
                                           "  bounds: 0, 0, 4, 4\n"
                                           "  index: 0\n"
                                           "  pivot: 1, 4\n"
                                           "hero\n"
                                           "  bounds: 4, 0, 4, 4\n"
                                           "  index: 1\n"
                                           "  pivot: 1, 4\n";

static Color s_shape[72u * 64u];
static Raster s_shapes[REDDO2D_SCENE_IMAGES];

// The page of the outlines. It holds the L of the first frame of the hero down its first column and along its last
// row. The second frame holds a square in its last two rows, under a row at a quarter of an alpha. Then comes the disc
static void shapes_painted(void)
{
    for (unsigned int y = 0u; y < 64u; y += 1u)
    {
        for (unsigned int x = 0u; x < 72u; x += 1u)
        {
            const int across = (2 * (int)x) + 1 - 80;
            const int down = (2 * (int)y) + 1 - 64;
            const int hero = (x < 4u) && (y < 4u) && ((x == 0u) || (y == 3u));
            const int square = (x >= 4u) && (x < 6u) && (y >= 2u) && (y < 4u);
            const int faint = (x >= 4u) && (x < 6u) && (y == 1u);
            const int disc = (x >= 8u) && (((across * across) + (down * down)) <= 3600);
            s_shape[(y * 72u) + x] = (hero || square || disc) ? CHECK_WHITE : (faint ? 0x40404040u : 0u);
        }
    }
    s_shapes[0] = (Raster){72u, 64u, s_shape, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
}

// the outline of the frame `frame` of the sprite `sprite`, at the alpha cutoff of the object `object`
static const Reddo2dSceneOutline *outline_of(unsigned int object, unsigned int sprite, unsigned int frame)
{
    return &s_scene.outlines[(s_scene.caster_cutoff[object] * s_scene.frames_count) + s_scene.first[sprite] + frame];
}

// whether the point `at` of the outline `outline` is `x`, `y`
static int outline_is(const Reddo2dSceneOutline *outline, unsigned int at, embed_i32 x, embed_i32 y)
{
    return (at < outline->count) && (s_scene.outline_points[outline->first + at][0] == x) &&
           (s_scene.outline_points[outline->first + at][1] == y);
}

// Whether each point of the outline `outline` of the disc lies 28 to 32 pixels from its pivot. The trace of the disc
// has more than 200 corners, and the outline keeps fewer than 80 of them. The shape must also have the area of the
// disc, with the outside at the right of each edge
static int disc_outlined(const Reddo2dSceneOutline *outline)
{
    const unsigned int count = outline->count;
    int about = (count >= 8u) && (count < 80u);
    embed_i32 twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_i32 *const point = s_scene.outline_points[outline->first + at];
        const embed_i32 *const next = s_scene.outline_points[outline->first + ((at + 1u) % count)];
        const embed_i32 square = (point[0] * point[0]) + (point[1] * point[1]);
        about = about && (square >= (28 * 28)) && (square <= (32 * 32));
        twice += (point[0] * next[1]) - (next[0] * point[1]);
    }
    return about && (twice <= -5200) && (twice >= -5800);
}

static void outlines_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of(s_outline_text) == REDDO2D_READ) && (atlas_of(s_outline_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_lit_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game with sprite casters is made");
    const unsigned int hero =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = "hero"));
    const unsigned int ball =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = "ball"));
    const unsigned int shade =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = "shade"));
    cli_check((s_scene.caster_sprite[hero] == REDDO2D_NONE) && (s_scene.caster_sprite[ball] == REDDO2D_NONE) &&
                  (s_scene.caster_sprite[shade] == 0u),
              "a sprite caster has the place of the sprite of its mask, else none");
    cli_check((s_scene.cutoffs_count == 2u) && (s_scene.cutoffs[0] == 26u) && (s_scene.cutoffs[1] == 128u) &&
                  (s_scene.caster_cutoff[hero] == 0u) && (s_scene.caster_cutoff[ball] == 0u) &&
                  (s_scene.caster_cutoff[shade] == 1u),
              "each alpha cutoff of the sprite casters is a byte, rounded up, and casters of one cutoff share it");
    shapes_painted();
    cli_check(EMBED_CALL(reddo2d_scene.outlined, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                         .owner = g_view_owner, .images = s_shapes) == REDDO2D_READ,
              "the outlines of the sprite casters are traced");
    const Reddo2dSceneOutline *const first = outline_of(hero, 1u, 0u);
    cli_check((first->count == 6u) && outline_is(first, 0u, -1, 0) && outline_is(first, 1u, 3, 0) &&
                  outline_is(first, 2u, 3, -1) && outline_is(first, 3u, 0, -1) && outline_is(first, 4u, 0, -4) &&
                  outline_is(first, 5u, -1, -4),
              "an outline of few corners keeps each, from the origin of the sprite, with the shape at their left");
    cli_check(disc_outlined(outline_of(ball, 0u, 0u)),
              "an outline of many corners keeps fewer than 80, each near the edge of the shape, and keeps its area");
    const Reddo2dSceneOutline *const low = outline_of(hero, 1u, 1u);
    const Reddo2dSceneOutline *const high = outline_of(shade, 1u, 1u);
    cli_check((low->count == 4u) && outline_is(low, 0u, -1, 0) && outline_is(low, 1u, 1, 0) &&
                  outline_is(low, 2u, 1, -3) && outline_is(low, 3u, -1, -3),
              "each frame of a sprite has its outline, and a pixel at the cutoff or above it is in the shape");
    cli_check((high->count == 4u) && outline_is(high, 0u, -1, 0) && outline_is(high, 1u, 1, 0) &&
                  outline_is(high, 2u, 1, -2) && outline_is(high, 3u, -1, -2),
              "a pixel below the alpha cutoff is out of the outline at that cutoff");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u),
              "the compositor of the outlines begins");
    images_given();
    (void)EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                     .pixels = s_shape, .width = 72u, .height = 64u);
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world of the outlines begins");
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw gives each edge of the outlines");
    const CompositorSurface *const surface = &s_compositor.surface[0];
    cli_check((surface->edges == 16u) && edge_is(0u, 11.0f, 12.0f, 15.0f, 12.0f) &&
                  edge_is(5u, 11.0f, 8.0f, 11.0f, 12.0f),
              "a sprite caster gives an edge for each side of its outline, at the place of the instance");
    cli_check(edge_shaped(0u, 0u, 6u) && edge_shaped(5u, 0u, 6u) && edge_shaped(6u, 0u, 0u) && edge_shaped(15u, 0u, 0u),
              "the edges of an outline name that outline as their shape, and the sides of the ground name none");
    s_world.image_index[row_of("hero")] = REDDO2D_FIXED(1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check((surface->edges == 14u) && edge_is(0u, 11.0f, 12.0f, 13.0f, 12.0f) &&
                  edge_is(3u, 11.0f, 9.0f, 11.0f, 12.0f),
              "a sprite caster casts the outline of the frame on show");
    s_world.image_index[row_of("hero")] = 0;
    s_world.image_xscale[row_of("hero")] = REDDO2D_FIXED(-1);
    (void)drawn(REDDO2D_FIXED(1));
    cli_check(edge_is(0u, 9.0f, 12.0f, 13.0f, 12.0f) && edge_is(5u, 13.0f, 12.0f, 13.0f, 8.0f),
              "a negative scale mirrors the outline, and its edges go the other way to keep the outside at the right");
    EMBED_CALL(reddo2d_scene.ended, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner);
    cli_check((s_scene.outlines == EMBED_NULL) && (s_scene.outline_cell == EMBED_NULL),
              "the end of the outlines gives their cell back");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of("game g\nview 32 24\natlas a a.atlas\nmap one maps/one.tmx\nobject ghost shadow_caster "
                       "sprite_renderer\n") == REDDO2D_READ) &&
                  (atlas_of(s_atlas_text) == REDDO2D_READ) && (map_of(s_map_text) == REDDO2D_READ) &&
                  (scene_of(&line) == REDDO2D_NAME_UNKNOWN) && (line == 5u),
              "a sprite caster with no mask and no sprite does not draw, at the line of its object");
}

// A game whose hero carries a mesh light of one triangle, with a falloff band and the coin as its cookie
static const char s_mesh_text[] = "game mesh\n"
                                  "view 32 24\n"
                                  "atlas a a.atlas\n"
                                  "map one maps/one.tmx\n"
                                  "light tri mesh falloff 10 cookie a.coin\n"
                                  "light_point tri 0 0\n"
                                  "light_point tri 4 0\n"
                                  "light_point tri 0 4\n"
                                  "object hero sprite_index a.hero light tri\n";

// whether the point `at` of the lamp `lamp` of the surface is `x`, `y`
static int lamp_point_is(const CompositorLamp *lamp, unsigned int at, float x, float y)
{
    const CompositorPoint *const point = &s_compositor.surface[0].point[lamp->first_point + at];
    return near(point->x, x) && near(point->y, y);
}

static void meshes_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of(s_mesh_text) == REDDO2D_READ) && (atlas_of(s_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_lit_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game with a mesh light is made");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u),
              "the compositor of the mesh light begins");
    images_given();
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world of the mesh light begins");
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw gives the lamp of the mesh light");
    const CompositorSurface *const surface = &s_compositor.surface[0];
    const CompositorLamp *const lamp = surface->lamp;
    cli_check((surface->lamps == 1u) && (lamp->kind == COMPOSITOR_LAMP_MESH) && (lamp->point_count == 3u) &&
                  lamp_point_is(lamp, 0u, 12.0f, 12.0f) && lamp_point_is(lamp, 1u, 16.0f, 12.0f) &&
                  lamp_point_is(lamp, 2u, 12.0f, 16.0f),
              "a mesh light gives its triangle at the place of its instance");
    cli_check((lamp->cookie == 1u) && near(lamp->left, 12.0f) && near(lamp->top, 12.0f) && near(lamp->wide, 4.0f) &&
                  near(lamp->high, 4.0f),
              "the cookie of a mesh light covers the box of its points, with no band of falloff");
}

// A game whose hero carries a spot light with three keys that name variables of the hero. The alpha of 2 is past its
// range, and the inner radius of 30 is past the outer radius of 20 that the variable gives
static const char s_bound_text[] = "game bound\n"
                                   "view 32 24\n"
                                   "atlas a a.atlas\n"
                                   "map one maps/one.tmx\n"
                                   "light torch spot intensity power alpha glow outer_radius reach inner_radius 30\n"
                                   "object hero sprite_index a.hero light torch\n"
                                   "variable hero power 3\n"
                                   "variable hero glow 2\n"
                                   "variable hero reach 20\n";

static void bounds_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of(s_bound_text) == REDDO2D_READ) && (atlas_of(s_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_lit_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game with a light whose keys name variables is made");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u),
              "the compositor of the bound light begins");
    images_given();
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world of the bound light begins");
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw gives the lamp of the bound light");
    const CompositorSurface *const surface = &s_compositor.surface[0];
    const CompositorLamp *const lamp = surface->lamp;
    cli_check((surface->lamps == 1u) && near(lamp->intensity, 3.0f) && near(lamp->outer_radius, 20.0f),
              "a key of a light that names a variable takes the value of that variable of the instance");
    cli_check(((lamp->color >> 24u) == 255u) && near(lamp->inner_radius, 20.0f),
              "a value of a variable past the range of its key keeps to the range");
}

// A game whose hero carries a sprite light of the hero sprite, which has two frames. Its coin carries a spot light with
// the same sprite as its cookie
static const char s_framed_text[] = "game framed\n"
                                    "view 32 24\n"
                                    "atlas a a.atlas\n"
                                    "map one maps/one.tmx\n"
                                    "light glow sprite sprite a.hero\n"
                                    "light torch spot cookie a.hero\n"
                                    "object hero sprite_index a.hero light glow\n"
                                    "object coin sprite_index a.coin light torch\n"
                                    "instance coin 4 4\n";

static void frames_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((game_of(s_framed_text) == REDDO2D_READ) && (atlas_of(s_atlas_text) == REDDO2D_READ) &&
                  (map_of(s_lit_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_READ),
              "the scene of a game with a sprite light and a cookie of two frames is made");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u),
              "the compositor of the framed lights begins");
    images_given();
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                         .sprites = s_scene.sprites, .sprites_count = s_scene.sprites_count, .maps = s_maps,
                         .line_out = &line) == REDDO2D_READ,
              "the world of the framed lights begins");
    // an image index past the last frame shows the last frame, as the draw of a sprite does
    for (unsigned int row = 0u; row < s_world.count; row += 1u)
    {
        s_world.image_index[row] = REDDO2D_FIXED(5);
    }
    cli_check(drawn(REDDO2D_FIXED(1)) == 0u, "the draw gives the framed lamps");
    const CompositorSurface *const surface = &s_compositor.surface[0];
    unsigned int framed = 0u;
    for (unsigned int lamp = 0u; lamp < surface->lamps; lamp += 1u)
    {
        framed += (surface->lamp[lamp].source_x == 4u) ? 1u : 0u;
    }
    cli_check((surface->lamps == 2u) && (framed == 2u),
              "a sprite light and a cookie show the frame of the image index of their instance");
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check((atlas_of("a.png\nsize: 8, 8\nturned\n  bounds: 0, 0, 4, 4\n  rotate: 90\n") == REDDO2D_READ) &&
                  (map_of(s_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_RANGE) && (line == 3u),
              "a turned region does not draw, at the line of its atlas");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(
        (atlas_of(s_atlas_text) == REDDO2D_READ) &&
            (map_of("<map width=\"1\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">"
                    "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\"/></map>") ==
             REDDO2D_READ) &&
            (scene_of(&line) == REDDO2D_UNKNOWN) && (line == 4u),
        "a tileset of single images, with no image of its own, does not draw");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    cli_check(
        (game_of(
             "game g\natlas "
             "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
             "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa a.atlas\nmap one one.tmx\n") == REDDO2D_READ) &&
            (atlas_of(
                 "a.png\nsize: 8, 8\n"
                 "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
                 "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n  bounds: 0, 0, 4, 4\n") == REDDO2D_READ) &&
            (map_of(s_map_text) == REDDO2D_READ) && (scene_of(&line) == REDDO2D_TEXT_LONG) && (line == 2u),
        "a sprite whose name passes its bound does not draw, at the line of its atlas");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
}

// An atlas with one page more than a scene takes, each of the same file. A scene that took it would write the image of
// the last page past the table of its atlas
static void pages_checked(void)
{
    static char s_many[CHECK_ATLAS_PAGES * 8u];
    VerbaLinea many = mmgr_line_over(s_many, EMBED_SIZEOF(s_many));
    for (unsigned int page = 0u; page < CHECK_ATLAS_PAGES; page += 1u)
    {
        mmgr_line_put(&many, "a.png\n\n");
    }
    unsigned int line = 0u;
    cli_check((mmgr_line_finish(&many) != 0u) && (game_of(s_text) == REDDO2D_READ) &&
                  (atlas_of(s_many) == REDDO2D_READ) && (s_atlas.pages_count == CHECK_ATLAS_PAGES) &&
                  (map_of(s_map_text) == REDDO2D_READ),
              "an atlas with more pages than a scene takes reads");
    cli_check((scene_of(&line) == REDDO2D_TABLE_FULL) && (line == 3u),
              "a scene refuses an atlas with more pages than it takes, at the line of the atlas");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    made_checked();
    drawn_checked();
    snapped_checked();
    lights_checked();
    outlines_checked();
    meshes_checked();
    bounds_checked();
    frames_checked();
    refusals_checked();
    pages_checked();
    return cli_on_check();
}
