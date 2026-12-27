// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_turn_test.c: the check of the draw of an instance with a turn or a scale. A turn moves the pixels of the frame
// about the origin of the sprite, and a scale repeats them. Such an instance records a sprite, and an instance with a
// scale of 1 or -1 and no turn records a region.
//
// The place of a turned instance goes between its places before and after a step. The frame is in the pixels of the
// window, and thus the scale of the window goes on the place alone. The filter of the page of the atlas gives the
// pixels between two texels.
//
// A child with a turn in a parent with two sizes of scale draws with its skew.
//
// The light of an instance and the points of its caster take the scale and the turn too. The radius of a spot keeps
// its pixels at each scale. A sprite light gives a box that turns about its middle, with its way up in the way that it
// faces.
//
// The live limbs of an instance with no ragdoll take the scale and the turn at each end of a capsule. The radius of a
// capsule takes the greater of the two scales. Live limbs with a ragdoll take the mirror alone
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view, and the regions of an atlas of the check
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u
#define CHECK_REGIONS 16u
// the pages of the atlas of the check at most
#define CHECK_ATLAS_PAGES 4u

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

// The game of the check with the lines `lights` before its objects, and the keys `keys` on the line of the hero. The
// hero stands at 12, 12
#define CHECK_LIT(lights, keys)                                                                                        \
    "game turn\n"                                                                                                      \
    "view 32 24\n"                                                                                                     \
    "atlas a a.atlas\n"                                                                                                \
    "map one maps/one.tmx\n" lights "object hero sprite_index a.hero" keys "\n"                                        \
    "object coin sprite_index a.coin depth 10\n"                                                                       \
    "instance coin 4 4\n"

// the game of the check with no light
#define CHECK_GAME(keys) CHECK_LIT("", keys)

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
    Raster raster = {CHECK_WIDTH, CHECK_HEIGHT, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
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
    cli_check(shown_of(CHECK_GAME(" active_self false"), s_atlas_text) && (instances_shown()->shown_count == 1u) &&
                  !red_at(11u, 8u),
              "an instance that is not active does not draw");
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

// The leaf has a scale of 2 and a turn of 45 degrees, and its parent is two times as wide as it is tall. The square of
// 8 pixels is thus a diamond about 12.2, 11.8, with 11.3 pixels to its left and right and 5.7 up and down. A turned box
// with no skew covers other pixels
static void skewed_checked(void)
{
    const int shown =
        shown_of(CHECK_LIT("object frame\nobject leaf sprite_index a.hero\n",
                           "") "instance frame 15 16 name wide image_xscale 2\n"
                               "instance leaf 0 0 image_xscale 2 image_yscale 2 image_angle 45 parent wide\n",
                 s_atlas_text);
    cli_check(shown && red_at(3u, 11u) && red_at(21u, 11u) && red_at(12u, 7u) && red_at(12u, 16u),
              "a child with a turn in a wide parent draws to each corner of its diamond");
    cli_check(!red_at(3u, 8u) && !red_at(21u, 8u) && !red_at(3u, 15u) && !red_at(21u, 15u) && !red_at(12u, 5u) &&
                  !red_at(12u, 18u),
              "the skew leaves the pixels past the sides of the diamond");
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

// whether `value` lies inside a thousandth of `expected`
static int near(float value, float expected)
{
    const float gap = value - expected;
    return (gap < 0.001f) && (gap > -0.001f);
}

// whether the first lamp of the surface is at `x`, `y` and faces `facing_x`, `facing_y`
static int lamp_is(float x, float y, float facing_x, float facing_y)
{
    const CompositorLamp *const lamp = &s_compositor.surface[0].lamp[0];
    return (s_compositor.surface[0].lamps == 1u) && near(lamp->x, x) && near(lamp->y, y) &&
           near(lamp->facing_x, facing_x) && near(lamp->facing_y, facing_y);
}

// whether the first lamp of the surface has a box from `left`, `top` of `wide` by `high` pixels, turned as `cookie`
// says
static int lamp_boxed(float left, float top, float wide, float high, embed_u32 cookie)
{
    const CompositorLamp *const lamp = &s_compositor.surface[0].lamp[0];
    return near(lamp->left, left) && near(lamp->top, top) && near(lamp->wide, wide) && near(lamp->high, high) &&
           (lamp->cookie == cookie);
}

// whether the edge `edge` of the surface goes from x0, y0 to x1, y1
static int edge_is(unsigned int edge, float x0, float y0, float x1, float y1)
{
    const CompositorEdge *const at = &s_compositor.surface[0].edge[edge];
    return (edge < s_compositor.surface[0].edges) && near(at->x0, x0) && near(at->y0, y0) && near(at->x1, x1) &&
           near(at->y1, y1);
}

// whether the point `point` of the lamps of the surface is `x`, `y`
static int point_is(unsigned int point, float x, float y)
{
    const CompositorPoint *const at = &s_compositor.surface[0].point[point];
    return near(at->x, x) && near(at->y, y);
}

// the spot that the hero carries, and the keys of the hero that name it, 2 pixels across and 1 pixel up
#define CHECK_TORCH "light torch spot outer_radius 10 inner_radius 4 shadow_angle 0 direction 0\n"
#define CHECK_CARRIES " light torch light_x 2 light_y -1"

// the three points of the caster of the hero, after the keys `keys` of its line
#define CHECK_CASTER(keys)                                                                                             \
    CHECK_CARRIES " shadow_caster shape_editor" keys                                                                   \
                  "\ncaster_point hero 0 0\ncaster_point hero 4 0\ncaster_point hero 4 2"

// The first lamp of the surface. A draw can move the lamps into a new room, and so each read takes the pointer again
static const CompositorLamp *first_lamp(void)
{
    return &s_compositor.surface[0].lamp[0];
}

static void spot_checked(void)
{
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES), s_atlas_text) && lamp_is(14.0f, 11.0f, 1.0f, 0.0f),
              "the light of an instance with no turn is at the place of the light and faces its direction");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " image_angle 90"), s_atlas_text) &&
                  lamp_is(11.0f, 10.0f, 0.0f, -1.0f) && near(first_lamp()->shadow_way_x, 0.0f) &&
                  near(first_lamp()->shadow_way_y, -1.0f),
              "the turn of an instance turns the place, the direction and the shadow angle of its light");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " image_xscale 2"), s_atlas_text) &&
                  lamp_is(16.0f, 11.0f, 1.0f, 0.0f) && near(first_lamp()->outer_radius, 10.0f) &&
                  near(first_lamp()->inner_radius, 4.0f),
              "the scale of an instance moves its light and keeps the radius and the length of the direction");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " image_xscale -1"), s_atlas_text) &&
                  lamp_is(10.0f, 11.0f, -1.0f, 0.0f),
              "a scale of -1 mirrors the place and the direction of the light");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES), s_atlas_text) && (s_compositor.surface[0].lamps == 1u) &&
                  shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " active_self false"), s_atlas_text) &&
                  (s_compositor.surface[0].lamps == 0u),
              "an instance that is not active carries no light");
}

static void caster_checked(void)
{
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CASTER("")), s_atlas_text) &&
                  edge_is(0u, 12.0f, 12.0f, 16.0f, 12.0f),
              "the points of a caster with no turn go from the place of the instance");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CASTER(" image_angle 90")), s_atlas_text) &&
                  edge_is(0u, 12.0f, 12.0f, 12.0f, 8.0f) && edge_is(1u, 12.0f, 8.0f, 14.0f, 8.0f),
              "the turn of an instance turns the points of its caster");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CASTER(" image_angle 90 image_xscale -2")), s_atlas_text) &&
                  edge_is(0u, 12.0f, 20.0f, 12.0f, 12.0f),
              "a caster that a scale mirrors keeps its outside at the right of each edge at each turn");
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CASTER(" image_yscale 0")), s_atlas_text) &&
                  (s_compositor.surface[0].edges == 0u),
              "a caster of an instance with a scale of 0 casts nothing");
    // the mark carries the light alone, and the hero is a caster that is not active
    cli_check(shown_of(CHECK_LIT(CHECK_TORCH, CHECK_CASTER(" active_self false")) "object mark light torch\n"
                                                                                  "instance mark 12 12\n",
                       s_atlas_text) &&
                  (s_compositor.surface[0].lamps == 1u) && (s_compositor.surface[0].edges == 0u),
              "an instance that is not active casts no shadow");
    // The mask goes 36000 pixels to the left of the hero, and its box stops at -32756, 32768 pixels to the left
    // of it. The view then goes to 20 pixels, past the hero
    const int whole =
        shown_of(CHECK_LIT(CHECK_TORCH, " light torch shadow_caster collider_2d image_xscale -12000"), s_atlas_text);
    s_world.view_x = REDDO2D_FIXED(20);
    s_world.view_xprevious = REDDO2D_FIXED(20);
    cli_check(whole && (drawn(REDDO2D_FIXED(1)) == 0u) && edge_is(0u, -32776.0f, 8.0f, -32776.0f, 12.0f) &&
                  edge_is(2u, 11992.0f, 12.0f, 11992.0f, 8.0f),
              "a caster keeps the box of its mask where an edge lies at the end of the places");
}

static void pool_checked(void)
{
    static const char s_points[] = CHECK_LIT("light pool freeform falloff 2\nlight_point pool 0 0\n"
                                             "light_point pool 4 0\nlight_point pool 4 2\n",
                                             " light pool image_angle 90 image_xscale 2");
    cli_check(shown_of(s_points, s_atlas_text) && point_is(0u, 12.0f, 12.0f) && point_is(1u, 12.0f, 4.0f) &&
                  point_is(2u, 14.0f, 4.0f) && near(s_compositor.surface[0].lamp[0].falloff, 2.0f),
              "the points of a freeform light take the scale and the turn, and its falloff keeps its pixels");
    static const char s_cookie[] = CHECK_LIT("light pool freeform falloff 2 cookie a.coin\nlight_point pool 0 0\n"
                                             "light_point pool 4 0\nlight_point pool 4 2\n",
                                             " light pool image_angle 90 image_xscale 2");
    cli_check(shown_of(s_cookie, s_atlas_text) && lamp_boxed(7.0f, 5.0f, 12.0f, 6.0f, 1u) &&
                  lamp_is(12.0f, 12.0f, -1.0f, 0.0f),
              "the cookie of a freeform light covers the box of the light before the turn, and turns with it");
}

static void halo_checked(void)
{
    const CompositorSurface *const surface = &s_compositor.surface[0];
    cli_check(shown_of(CHECK_LIT("light halo sprite sprite a.hero\n", " light halo"), s_atlas_text) &&
                  lamp_boxed(11.0f, 8.0f, 4.0f, 4.0f, 0u),
              "a sprite light with no turn covers the box of its sprite");
    cli_check(shown_of(CHECK_LIT("light halo sprite sprite a.hero\n", " light halo image_xscale -1"), s_atlas_text) &&
                  lamp_boxed(9.0f, 8.0f, 4.0f, 4.0f, 0u),
              "a scale of -1 moves the box of a sprite light to the other side");
    static const char s_turned[] = CHECK_LIT("light_render_scale 1\nlight halo sprite sprite a.hero\n",
                                             " light halo image_angle 90 image_xscale 2");
    cli_check(shown_of(s_turned, s_atlas_text) && lamp_boxed(6.0f, 8.0f, 8.0f, 4.0f, 1u) &&
                  lamp_is(12.0f, 12.0f, -1.0f, 0.0f),
              "a sprite light turns the scaled box of its sprite about its middle");
    cli_check(red_at(8u, 6u) && red_at(11u, 13u) && !red_at(7u, 10u) && !red_at(12u, 10u) && !red_at(8u, 5u),
              "a turned sprite light lights the turned sprite and no pixel past it");
    static const char s_flat[] =
        CHECK_LIT("light sun global\nlight halo sprite sprite a.hero\n", " light halo image_xscale 0");
    cli_check(shown_of(s_flat, s_atlas_text) && (surface->lamps == 1u) &&
                  (surface->lamp[0].kind == COMPOSITOR_LAMP_GLOBAL) && (s_pixels[CHECK_WIDTH + 1u] == CHECK_WHITE),
              "a sprite light on an instance with a scale of 0 gives no lamp, and the sun still lights");
    static const char s_line[] = CHECK_LIT("light sun global\nlight sheet mesh\nlight_point sheet 0 0\n"
                                           "light_point sheet 4 0\nlight_point sheet 4 2\n",
                                           " light sheet image_xscale 0 image_angle 45");
    cli_check(shown_of(s_line, s_atlas_text) && (surface->lamps == 1u) &&
                  (surface->lamp[0].kind == COMPOSITOR_LAMP_GLOBAL),
              "a mesh light on an instance with a scale of 0 gives no lamp");
}

// The live limbs of the hero: one slot of one capsule from 0, 0 to 4, 2, on a bone at 1, -3 from the root. Its rig has
// 3 points: the root, a point 4 pixels across and a point 2 pixels down. The body of the slot goes from the first point
// to the second
static Reddo2dLiveCapsule s_limb = {0, 0, REDDO2D_FIXED(4), REDDO2D_FIXED(2), REDDO2D_FIXED(1), CHECK_RED};
static Reddo2dLiveJoint s_limb_joint = {0u,
                                        1u,
                                        {REDDO2D_FIXED(1), 0, 0, REDDO2D_FIXED(1), REDDO2D_FIXED(1), REDDO2D_FIXED(-3)},
                                        REDDO2D_FIXED(1),
                                        CHECK_WHITE};
static unsigned char s_limb_order[1] = {0u};
static Reddo2dLiveRig s_limb_rig = {3u, {REDDO2D_LIVE_NO_POINT, 0u, 0u}, {0u}, {0u}, {{0, 0}},
                                    0u, {{{0}, 0u, 0u, 0u, 0, 0}}};
static Reddo2dLiveBody s_limb_body[1] = {{0u, 1u}};
static embed_i32 s_limb_targets[REDDO2D_LIVE_POINTS * 2u] = {0, 0, REDDO2D_FIXED(4), 0, 0, REDDO2D_FIXED(2)};
static const Reddo2dLive s_limbs = {&s_limb, 1u,          &s_limb_joint, s_limb_order,   1u,
                                    1u,      &s_limb_rig, s_limb_body,   s_limb_targets, s_limb_targets};

// The game `text` shown with the live limbs of the check as the sprite of the hero: the answer. The torch reaches them
static int limbs_shown(const char *text)
{
    if (!shown_of(text, s_atlas_text))
    {
        return 0;
    }
    const unsigned int sprite = s_world.sprite[row_of("hero")];
    s_scene.live_frame[s_scene.first[sprite]] = 0u;
    s_scene.live[sprite] = &s_limbs;
    const int whole = drawn(REDDO2D_FIXED(1)) == 0u;
    s_scene.live[sprite] = EMBED_NULL;
    return whole;
}

// Whether the hero shows one capsule of the radius `radius` from x0, y0 to x1, y1, all in pixels. The first end is the
// top one. The box of a capsule goes the radius and half a pixel past each end
static int capsule_is(embed_i32 x0, embed_i32 y0, embed_i32 x1, embed_i32 y1, embed_i32 radius)
{
    const CompositorCommand *const command = &instances_shown()->shown[1];
    const embed_i32 out = REDDO2D_FIXED(radius) + (REDDO2D_FIXED(1) / 2);
    const embed_i32 left = (x0 < x1) ? x0 : x1;
    const embed_i32 right = (x0 < x1) ? x1 : x0;
    const embed_u32 flip = (x0 > x1) ? COMPOSITOR_FLIP_ACROSS : 0u;
    return (instances_shown()->shown_count == 2u) && (command->type == COMPOSITOR_CAPSULE) &&
           (command->x == (REDDO2D_FIXED(left) - out)) && (command->y == (REDDO2D_FIXED(y0) - out)) &&
           (command->width == (REDDO2D_FIXED(right - left) + (2 * out))) &&
           (command->height == (REDDO2D_FIXED(y1 - y0) + (2 * out))) && (command->flip == flip) &&
           (command->count == (embed_u32)REDDO2D_FIXED(radius));
}

static void limbs_checked(void)
{
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, "")) && capsule_is(13, 9, 17, 11, 1),
              "live limbs with no turn stand at the place of their pose");
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, " image_xscale -1")) && capsule_is(11, 9, 7, 11, 1),
              "a scale of -1 mirrors live limbs");
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, " image_angle 90")) && capsule_is(11, 7, 9, 11, 1),
              "a turn of 90 degrees turns each end of live limbs about the instance");
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, " image_angle 90 image_xscale 2 image_yscale 3")) &&
                  capsule_is(9, 2, 3, 10, 3),
              "live limbs take the scale and then the turn, and their radius takes the greater scale");
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, " image_yscale 0")) && (instances_shown()->shown_count == 1u),
              "live limbs with a scale of 0 draw nothing");
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " shadow_caster sprite_skin image_angle 90")) &&
                  edge_is(0u, 12.0f, 8.0f, 12.0f, 12.0f) && edge_is(2u, 14.0f, 12.0f, 14.0f, 8.0f),
              "a sprite skin casts the box of the turned points of its bones");
    cli_check(
        limbs_shown(CHECK_LIT(CHECK_TORCH, CHECK_CARRIES " shadow_caster sprite_skin image_angle 45 image_xscale 0")) &&
            (s_compositor.surface[0].edges == 0u),
        "a sprite skin with a scale of 0 casts nothing");
}

// Limbs at scales that take an end far past the window, under a light that keeps each color. The first limb goes from
// the root to 8, 2, and it is thin. The second goes from the root to 4, 2, and it covers the window. The third has no
// part near the window
static void far_limbs_checked(void)
{
    const Reddo2dLiveCapsule limb = s_limb;
    s_limb =
        (Reddo2dLiveCapsule){REDDO2D_FIXED(-1), REDDO2D_FIXED(3), REDDO2D_FIXED(7), REDDO2D_FIXED(5), 7, CHECK_RED};
    cli_check(limbs_shown(CHECK_LIT("light sun global\n", " image_xscale 10000 image_yscale 10000")) &&
                  red_at(20u, 14u) && red_at(28u, 16u) && !red_at(20u, 17u),
              "a limb keeps its way where its end goes far past the window");
    s_limb.x1 = REDDO2D_FIXED(3);
    s_limb.radius = REDDO2D_FIXED(1);
    cli_check(limbs_shown(CHECK_LIT("light sun global\n", " image_xscale 8000 image_yscale 8000")) && red_at(0u, 0u) &&
                  red_at(31u, 23u),
              "a wide limb draws where its end goes far past the window");
    s_limb = limb;
    s_limb.x0 = REDDO2D_FIXED(3);
    cli_check(limbs_shown(CHECK_LIT("light sun global\n", " image_xscale 10000")) &&
                  (instances_shown()->shown_count == 1u),
              "a limb with no part near the window records nothing");
    s_limb = limb;
}

// The hero takes a ragdoll whose bone goes down from 10, 10 to 10, 14, and then a turn and a scale
static void ragdoll_checked(void)
{
    cli_check(limbs_shown(CHECK_LIT(CHECK_TORCH, "")), "the live limbs of the ragdoll show");
    const unsigned int hero = row_of("hero");
    const unsigned int sprite = s_world.sprite[hero];
    PhysicsRagdoll *const ragdoll = &s_world.ragdolls[0];
    ragdoll->count = 2u;
    for (unsigned int point = 0u; point < 2u; point += 1u)
    {
        ragdoll->x[point] = REDDO2D_FIXED(10);
        ragdoll->y[point] = (point == 0u) ? REDDO2D_FIXED(10) : REDDO2D_FIXED(14);
        ragdoll->x_previous[point] = ragdoll->x[point];
        ragdoll->y_previous[point] = ragdoll->y[point];
    }
    s_world.ragdoll[hero] = 0u;
    s_world.ragdoll_live[0] = &s_limbs;
    s_scene.live[sprite] = &s_limbs;
    cli_check((drawn(REDDO2D_FIXED(1)) == 0u) && capsule_is(10, 10, 8, 14, 1),
              "the capsule of a body turns onto the bone of the ragdoll");
    s_world.image_xscale[hero] = REDDO2D_FIXED(2);
    s_world.turn_cosine[hero] = 0;
    s_world.turn_sine[hero] = REDDO2D_FIXED(1);
    s_world.rise_cosine[hero] = 0;
    s_world.rise_sine[hero] = REDDO2D_FIXED(1);
    cli_check((drawn(REDDO2D_FIXED(1)) == 0u) && capsule_is(10, 10, 8, 14, 1),
              "live limbs with a ragdoll take no scale and no turn");
    s_scene.live[sprite] = EMBED_NULL;
}

// The compositor of the check begun with its surface open, with lamps where `lit` is 1: the answer
static int compositor_begun(unsigned int lit)
{
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u, lit};
    const embed_u32 retained = (lit != 0u) ? 0u : ((1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR));
    const int begun =
        EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                   .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
        EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                   .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = retained);
    images_given();
    return begun;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check(compositor_begun(0u) && (map_read() == REDDO2D_READ),
              "the compositor of the check begins, and its map reads");
    turned_checked();
    scaled_checked();
    skewed_checked();
    filtered_checked();
    cli_check(compositor_begun(1u), "the compositor of the lights begins");
    spot_checked();
    caster_checked();
    pool_checked();
    halo_checked();
    limbs_checked();
    far_limbs_checked();
    ragdoll_checked();
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_map, .owner = g_view_owner);
    return cli_on_check();
}
