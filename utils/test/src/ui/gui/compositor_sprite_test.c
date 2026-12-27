// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_sprite_test.c: the check of the sprite of the compositor, the rectangle of an image through a matrix. A
// scale repeats each texel, a turn moves the first texel, and a mirror puts the last texel first. A sprite with no
// scale and no turn gives the pixels of a region. A reach past the rectangle repeats it, and the linear filter blends
// four texels.
//
// The same sprite again marks no tile, and each field that changes marks its tiles. A matrix of no area draws nothing.
// The lamps read the normal map and the mask of a sprite through its matrix. Its normals turn with it. A region with
// the diagonal flip has the pixels, the normals and the mask of the sprite of the same turn. Last, sprites of many
// matrices draw, and each pixel is the texel that a lamp reads there
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../../../../../includes/graphics/compositor/compositor_internal.h"
#include "../cli/cli_check.h"

#define TEST_WIDTH 128u
#define TEST_HEIGHT 64u
#define TEST_GROUND 0xff101010u
#define TEST_RED 0xffff0000u
#define TEST_GREEN 0xff00ff00u
#define TEST_BLUE 0xff0000ffu
#define TEST_WHITE 0xffffffffu
#define TEST_BLACK 0xff000000u
#define TEST_YELLOW 0xffffff00u
#define TEST_CYAN 0xff00ffffu
#define TEST_MAGENTA 0xffff00ffu

// the images of the check: the eight colors, a white and a black texel, a gray, the normals and the mask of the gray
#define TEST_COLORS 0u
#define TEST_PAIR 1u
#define TEST_GRAY 2u
#define TEST_NORMALS 3u
#define TEST_ACROSS 4u
#define TEST_MASK 5u

static unsigned char s_block[1u << 22u];
static unsigned char s_room[1u << 16u];
static Compositor s_compositor;
static embed_u32 s_pixels[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_region[TEST_WIDTH * TEST_HEIGHT];

static const embed_u32 s_colors[8] = {TEST_RED,   TEST_GREEN,  TEST_BLUE, TEST_WHITE,
                                      TEST_BLACK, TEST_YELLOW, TEST_CYAN, TEST_MAGENTA};
static const embed_u32 s_pair[2] = {TEST_WHITE, TEST_BLACK};
static const embed_u32 s_gray[8] = {0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u,
                                    0xff808080u, 0xff808080u, 0xff808080u, 0xff808080u};
// a normal of each way and share, no two texels the same
static const embed_u32 s_normals[8] = {0xffff80c0u, 0xff80ffa0u, 0xff0080e0u, 0xff8000b0u,
                                       0xffc0c0d0u, 0xff40c0f0u, 0xffc040ffu, 0xff4040c8u};
// the normal across the image, out of no plane
static const embed_u32 s_across[8] = {0xffff8080u, 0xffff8080u, 0xffff8080u, 0xffff8080u,
                                      0xffff8080u, 0xffff8080u, 0xffff8080u, 0xffff8080u};
// the red of the mask is whole on the first column alone
static const embed_u32 s_mask[8] = {TEST_RED, TEST_BLACK, TEST_BLACK, TEST_BLACK,
                                    TEST_RED, TEST_BLACK, TEST_BLACK, TEST_BLACK};

// the pixel at x, y
static embed_u32 pixel(embed_u32 x, embed_u32 y)
{
    return s_pixels[(y * TEST_WIDTH) + x];
}

static void begun(void)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
}

// the record of the content layer ended and composed. The answer is the count of the tiles that the end marked
static embed_u32 ended(void)
{
    const embed_u32 marked = EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg,
                                        .compositor = &s_compositor, .surface = 0u, .layer = COMPOSITOR_CONTENT);
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return marked;
}

// The content layer recorded with the sprite `sprite` alone, then composed. The answer is the answer of the record, and
// `marked` takes the tiles that the end of the record marked
static int sprite_composed(const CompositorSpriteCfg *sprite, embed_u32 *marked)
{
    begun();
    const int recorded = compositor_compositor_record.sprite(sprite);
    *marked = ended();
    return recorded;
}

// the whole rectangle of the colors at x, y through the matrix of the four numbers, with the nearest filter
static CompositorSpriteCfg colors_sprite(double x, double y, double across_x, double down_x, double across_y,
                                         double down_y)
{
    return (CompositorSpriteCfg){.compositor = &s_compositor,
                                 .surface = 0u,
                                 .layer = COMPOSITOR_CONTENT,
                                 .x = x,
                                 .y = y,
                                 .matrix = {across_x, down_x, across_y, down_y},
                                 .reach_x = 4.0,
                                 .reach_y = 2.0,
                                 .image = TEST_COLORS,
                                 .width = 4u,
                                 .height = 2u,
                                 .light = COMPOSITOR_LIGHT_NONE};
}

// 1 where each pixel of the last compose is the pixel of `other`
static int pixels_same(const embed_u32 *other)
{
    int same = 1;
    for (embed_u32 at = 0u; at < (TEST_WIDTH * TEST_HEIGHT); at += 1u)
    {
        same &= (s_pixels[at] == other[at]);
    }
    return same;
}

// The whole rectangle of the image `image` as a region at x, y with the flip `flip`, composed into s_region. It reads
// the normals of the check where `lit` is 1, and the mask of the check where `masked` is 1
static int region_composed(embed_u32 image, embed_i32 x, embed_i32 y, embed_u32 flip, int lit, int masked)
{
    begun();
    const int recorded =
        EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor, .surface = 0u,
                   .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(x), .y = COMPOSITOR_FIXED(y), .image = image,
                   .width = 4u, .height = 2u, .light = COMPOSITOR_LIGHT_NONE, .flip = flip, .lit = lit,
                   .normals = lit ? TEST_NORMALS : 0u, .masked = masked, .mask = masked ? TEST_MASK : 0u);
    (void)ended();
    __builtin_memcpy(s_region, s_pixels, EMBED_SIZEOF(s_region));
    return recorded;
}

static void matrix_checked(void)
{
    embed_u32 marked = 0u;
    const CompositorSpriteCfg scaled = colors_sprite(30.0, 10.0, 2.0, 0.0, 0.0, 2.0);
    cli_check(sprite_composed(&scaled, &marked) && (pixel(30u, 10u) == TEST_RED) && (pixel(31u, 11u) == TEST_RED) &&
                  (pixel(32u, 10u) == TEST_GREEN) && (pixel(37u, 13u) == TEST_MAGENTA) &&
                  (pixel(38u, 10u) == TEST_GROUND) && (pixel(30u, 14u) == TEST_GROUND),
              "a scale of 2 gives each texel two pixels across and down");
    const CompositorSpriteCfg turned = colors_sprite(10.0, 20.0, 0.0, 1.0, -1.0, 0.0);
    cli_check(sprite_composed(&turned, &marked) && (pixel(10u, 19u) == TEST_RED) && (pixel(10u, 16u) == TEST_WHITE) &&
                  (pixel(11u, 19u) == TEST_BLACK) && (pixel(12u, 19u) == TEST_GROUND) &&
                  (pixel(10u, 20u) == TEST_GROUND),
              "a quarter turn puts the first texel at the bottom and the last at the top");
    const CompositorSpriteCfg mirrored = colors_sprite(50.0, 10.0, -1.0, 0.0, 0.0, 1.0);
    cli_check(sprite_composed(&mirrored, &marked) && (pixel(49u, 10u) == TEST_RED) && (pixel(46u, 10u) == TEST_WHITE) &&
                  (pixel(50u, 10u) == TEST_GROUND) && (pixel(45u, 10u) == TEST_GROUND),
              "a scale of -1 across puts the last texel first");
    const int region = region_composed(TEST_COLORS, 62, 10, 0u, 0, 0);
    const CompositorSpriteCfg plain = colors_sprite(62.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    cli_check(region && sprite_composed(&plain, &marked) && pixels_same(s_region),
              "a sprite with no scale and no turn gives the pixels of a region, over two tiles");
}

static void reach_checked(void)
{
    embed_u32 marked = 0u;
    CompositorSpriteCfg repeated = colors_sprite(70.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    repeated.reach_x = 10.0;
    cli_check(sprite_composed(&repeated, &marked) && (pixel(74u, 10u) == TEST_RED) && (pixel(79u, 10u) == TEST_GREEN) &&
                  (pixel(80u, 10u) == TEST_GROUND),
              "a reach past the rectangle repeats it, and it ends at the reach");
    CompositorSpriteCfg filtered = colors_sprite(20.0, 40.0, 4.0, 0.0, 0.0, 1.0);
    filtered.image = TEST_PAIR;
    filtered.width = 2u;
    filtered.height = 1u;
    filtered.reach_x = 2.0;
    filtered.reach_y = 1.0;
    filtered.filter = COMPOSITOR_FILTER_LINEAR;
    cli_check(sprite_composed(&filtered, &marked) && (pixel(20u, 40u) == TEST_WHITE) &&
                  (pixel(23u, 40u) == 0xff9f9f9fu) && (pixel(27u, 40u) == TEST_BLACK),
              "the linear filter blends the two texels about a pixel by their shares");
    filtered.filter = COMPOSITOR_FILTER_NEAREST;
    cli_check(sprite_composed(&filtered, &marked) && (marked != 0u) && (pixel(23u, 40u) == TEST_WHITE) &&
                  (pixel(24u, 40u) == TEST_BLACK),
              "the nearest filter gives one of the two texels, and a new filter marks the tile");
}

// Each pair keeps the box of its command. Thus the field that differs alone marks the tile
static void changes_checked(void)
{
    embed_u32 marked = 0u;
    CompositorSpriteCfg sprite = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    (void)sprite_composed(&sprite, &marked);
    cli_check(sprite_composed(&sprite, &marked) && (marked == 0u), "the same sprite again marks no tile");
    sprite.matrix[0] = 1.5;
    cli_check(sprite_composed(&sprite, &marked) && (marked != 0u), "one number of the matrix that changes marks tiles");
    const CompositorSpriteCfg plain = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    const CompositorSpriteCfg mirrored = colors_sprite(14.0, 10.0, -1.0, 0.0, 0.0, 1.0);
    (void)sprite_composed(&plain, &marked);
    cli_check(sprite_composed(&mirrored, &marked) && (marked != 0u) && (pixel(10u, 10u) == TEST_WHITE),
              "a mirror inside the same box marks the tile");
    CompositorSpriteCfg narrow = plain;
    narrow.width = 2u;
    (void)sprite_composed(&plain, &marked);
    cli_check(sprite_composed(&narrow, &marked) && (marked != 0u) && (pixel(12u, 10u) == TEST_RED),
              "a narrower rectangle inside the same box marks the tile");
    CompositorSpriteCfg low = plain;
    low.height = 1u;
    (void)sprite_composed(&plain, &marked);
    cli_check(sprite_composed(&low, &marked) && (marked != 0u) && (pixel(10u, 11u) == TEST_RED),
              "a lower rectangle inside the same box marks the tile");
}

static void refusals_checked(void)
{
    embed_u32 marked = 0u;
    begun();
    (void)ended();
    __builtin_memcpy(s_region, s_pixels, EMBED_SIZEOF(s_region));
    const CompositorSpriteCfg empty = colors_sprite(10.0, 10.0, 0.0, 0.0, 0.0, 0.0);
    CompositorSpriteCfg none = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    none.reach_x = 0.0;
    const CompositorSpriteCfg apart = colors_sprite(1.0e9, -1.0e9, 1.0, 0.0, 0.0, 1.0);
    cli_check(sprite_composed(&empty, &marked) && sprite_composed(&none, &marked) && sprite_composed(&apart, &marked) &&
                  (marked == 0u) && pixels_same(s_region),
              "a matrix or a reach of no area, or a place off each surface, draws nothing and is no refusal");
    const CompositorSpriteCfg large = colors_sprite(-60000.0, -20000.0, 30000.0, 0.0, 0.0, 30000.0);
    cli_check(sprite_composed(&large, &marked) && (pixel(0u, 0u) == TEST_BLUE) && (pixel(127u, 63u) == TEST_BLUE),
              "a sprite far larger than the surface covers it with the texel that lies there");
    CompositorSpriteCfg past = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    past.source_x = 3u;
    CompositorSpriteCfg wide = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    wide.reach_x = 1.0e9;
    CompositorSpriteCfg strange = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    strange.filter = COMPOSITOR_FILTER_LINEAR + 1u;
    CompositorSpriteCfg unnamed = colors_sprite(10.0, 10.0, 1.0, 0.0, 0.0, 1.0);
    unnamed.lit = 1;
    unnamed.normals = TEST_PAIR;
    cli_check(!sprite_composed(&past, &marked) && !sprite_composed(&wide, &marked) &&
                  !sprite_composed(&strange, &marked) && !sprite_composed(&unnamed, &marked),
              "a rectangle past its image, a reach past its bound, no such filter, or normals of other sides refuse");
}

// a white spot at x, y in the style `style`, all round, whole over its disc. It reads the normals at each pixel
static int spot_set(float x, float y, embed_u32 style)
{
    const CompositorLamp lamp = {.kind = COMPOSITOR_LAMP_SPOT,
                                 .layers = 1u << COMPOSITOR_CONTENT,
                                 .style = style,
                                 .color = TEST_WHITE,
                                 .intensity = 1.0f,
                                 .x = x,
                                 .y = y,
                                 .inner_radius = 60.0f,
                                 .outer_radius = 60.0f,
                                 .inner_angle = 360.0f,
                                 .outer_angle = 360.0f,
                                 .falloff_strength = 0.5f,
                                 .normals = COMPOSITOR_NORMALS_ACCURATE,
                                 .normal_distance = 4.0f};
    return EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                      .lamps = &lamp, .count = 1u, .points = EMBED_NULL, .point_count = 0u, .styles = EMBED_NULL);
}

// the gray at x, y through the matrix of the four numbers, with the normals of the image `normals`
static CompositorSpriteCfg gray_sprite(double x, double y, double across_x, double down_x, double across_y,
                                       double down_y, embed_u32 normals)
{
    CompositorSpriteCfg sprite = colors_sprite(x, y, across_x, down_x, across_y, down_y);
    sprite.image = TEST_GRAY;
    sprite.lit = 1;
    sprite.normals = normals;
    return sprite;
}

// A region with the diagonal flip is the sprite whose matrix takes the way across the image down, and the way down the
// image across. The two have the same pixels with no light on them. They have the same pixels where a lamp reads their
// normals, and where a style reads their mask. The region of 2 by 4 pixels goes over the edge of a tile
static void diagonals_checked(void)
{
    embed_u32 marked = 0u;
    int same[3] = {1, 1, 1};
    for (embed_u32 turn = 0u; turn < 4u; turn += 1u)
    {
        const embed_u32 flip = COMPOSITOR_FLIP_DIAGONAL | turn;
        const double across = ((flip & COMPOSITOR_FLIP_ACROSS) != 0u) ? -1.0 : 1.0;
        const double down = ((flip & COMPOSITOR_FLIP_DOWN) != 0u) ? -1.0 : 1.0;
        const double x = (across < 0.0) ? 65.0 : 63.0;
        const double y = (down < 0.0) ? 34.0 : 30.0;
        const CompositorSpriteCfg plain = colors_sprite(x, y, 0.0, across, down, 0.0);
        same[0] &= spot_set(70.0f, 20.0f, 0u) && region_composed(TEST_COLORS, 63, 30, flip, 0, 0) &&
                   sprite_composed(&plain, &marked) && pixels_same(s_region) && (pixel(63u, 30u) != TEST_GROUND);
        const CompositorSpriteCfg lit = gray_sprite(x, y, 0.0, across, down, 0.0, TEST_NORMALS);
        same[1] &= region_composed(TEST_GRAY, 63, 30, flip, 1, 0) && sprite_composed(&lit, &marked) &&
                   pixels_same(s_region) && (pixel(63u, 30u) != TEST_GROUND);
        CompositorSpriteCfg masked = lit;
        masked.lit = 0;
        masked.masked = 1;
        masked.mask = TEST_MASK;
        same[2] &= spot_set(64.0f, 32.0f, 2u) && region_composed(TEST_GRAY, 63, 30, flip, 0, 1) &&
                   sprite_composed(&masked, &marked) && pixels_same(s_region);
        // the first column of the mask is the first row of the region, or its last where the region turns over down
        const embed_u32 whole = (down < 0.0) ? 33u : 30u;
        same[2] &= ((pixel(63u, whole) & 0xffu) != 0u) && ((pixel(64u, whole) & 0xffu) != 0u) &&
                   ((pixel(63u, 63u - whole) & 0xffu) == 0u);
    }
    cli_check(same[0], "a region turned across its diagonal has the pixels of the sprite of the same turn");
    cli_check(same[1], "a lamp lights its normals as it lights those of that sprite");
    cli_check(same[2], "a style reads its mask as it reads the mask of that sprite");
}

static void lamps_checked(void)
{
    embed_u32 marked = 0u;
    int same = spot_set(70.0f, 20.0f, 0u);
    for (embed_u32 flip = 0u; flip < 4u; flip += 1u)
    {
        const double across = ((flip & COMPOSITOR_FLIP_ACROSS) != 0u) ? -1.0 : 1.0;
        const double down = ((flip & COMPOSITOR_FLIP_DOWN) != 0u) ? -1.0 : 1.0;
        same &= region_composed(TEST_GRAY, 62, 30, flip, 1, 0);
        const CompositorSpriteCfg sprite =
            gray_sprite((across < 0.0) ? 66.0 : 62.0, (down < 0.0) ? 32.0 : 30.0, across, 0.0, 0.0, down, TEST_NORMALS);
        same &= sprite_composed(&sprite, &marked) && pixels_same(s_region) && (pixel(62u, 30u) != TEST_GROUND);
    }
    cli_check(same, "a lamp lights a mirrored sprite as it lights the region of the same flip");
    diagonals_checked();
    // the normal goes across the image, and the turn takes that way up on the surface
    const CompositorSpriteCfg turned = gray_sprite(40.0, 34.0, 0.0, 1.0, -1.0, 0.0, TEST_ACROSS);
    const int above = spot_set(41.0f, 8.0f, 0u) && sprite_composed(&turned, &marked);
    const embed_u32 lit = pixel(40u, 32u) & 0xffu;
    const int below = spot_set(41.0f, 56.0f, 0u) && sprite_composed(&turned, &marked);
    const embed_u32 dark = pixel(40u, 32u) & 0xffu;
    cli_check(above && below && (lit > 0x70u) && (dark == 0u),
              "the normals of a turned sprite turn with it: a lamp above lights them, and a lamp below does not");
    // a scale that differs across and down does not change the length of a way
    const CompositorSpriteCfg stretched = gray_sprite(40.0, 34.0, 0.0, 8.0, -1.0, 0.0, TEST_ACROSS);
    cli_check(spot_set(41.0f, 8.0f, 0u) && sprite_composed(&stretched, &marked) && ((pixel(40u, 32u) & 0xffu) == lit),
              "a scale does not change the length of the normals");
    CompositorSpriteCfg masked = gray_sprite(40.0, 30.0, 2.0, 0.0, 0.0, 2.0, TEST_ACROSS);
    masked.lit = 0;
    masked.masked = 1;
    masked.mask = TEST_MASK;
    cli_check(spot_set(41.0f, 31.0f, 2u) && sprite_composed(&masked, &marked) && ((pixel(41u, 32u) & 0xffu) != 0u) &&
                  ((pixel(42u, 32u) & 0xffu) == 0u),
              "a style with the red mask reads the mask through the matrix");
}

// the next number of the sequence of the check, from `least` to `most`
static double drawn_number(embed_u32 *state, double least, double most)
{
    *state = (*state * 1664525u) + 1013904223u;
    return least + ((most - least) * ((double)(*state >> 8u) / 16777216.0));
}

// 1 where each pixel of the last compose is the texel of the command `command`, or the ground where the texel is clear
static int texels_same(const CompositorCommand *command)
{
    const CompositorImage *const image = &s_compositor.image[command->image];
    int same = 1;
    for (embed_i32 at = 0; at < (embed_i32)(TEST_WIDTH * TEST_HEIGHT); at += 1)
    {
        const embed_u32 texel =
            compositor_sprite_texel(command, image, at % (embed_i32)TEST_WIDTH, at / (embed_i32)TEST_WIDTH);
        same &= (s_pixels[at] == ((texel == 0u) ? TEST_GROUND : texel));
    }
    return same;
}

// Sprites of the opaque colors through many matrices, with each filter, whole and in parts, and with a reach that
// repeats
static void rows_checked(void)
{
    embed_u32 state = 7u;
    embed_u32 marked = 0u;
    int same = 1;
    for (embed_u32 at = 0u; at < 600u; at += 1u)
    {
        const double most = ((at % 3u) == 0u) ? 1.5 : 30.0;
        CompositorSpriteCfg sprite = colors_sprite(
            drawn_number(&state, -40.0, 140.0), drawn_number(&state, -40.0, 100.0), drawn_number(&state, -most, most),
            drawn_number(&state, -most, most), drawn_number(&state, -most, most), drawn_number(&state, -most, most));
        // a scale with no turn has a row of the image for each row of the window
        sprite.matrix[1] = ((at % 5u) == 0u) ? 0.0 : sprite.matrix[1];
        sprite.matrix[2] = ((at % 5u) == 0u) ? 0.0 : sprite.matrix[2];
        sprite.filter = at % 2u;
        sprite.source_x = (at / 2u) % 2u;
        sprite.width = 1u + ((at / 4u) % 3u);
        sprite.source_y = (at / 8u) % 2u;
        sprite.height = 2u - sprite.source_y;
        sprite.reach_x = ((at % 4u) == 0u) ? drawn_number(&state, 0.1, 40.0) : (double)sprite.width;
        sprite.reach_y = ((at % 7u) == 0u) ? drawn_number(&state, 0.1, 40.0) : (double)sprite.height;
        const int recorded = sprite_composed(&sprite, &marked);
        const CompositorLayer *const layer = &s_compositor.surface[0].layer[COMPOSITOR_CONTENT];
        same &= recorded && ((layer->shown_count == 0u) || texels_same(&layer->shown[0]));
    }
    cli_check(same, "each pixel of a sprite is the texel that a lamp reads there, at each matrix, filter and reach");
}

// the image `handle` of the check named: `pixels`, `width` by `height`
static int image_named(embed_u32 handle, const embed_u32 *pixels, embed_u32 width, embed_u32 height)
{
    return EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = handle,
                      .pixels = pixels, .width = width, .height = height);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const CompositorLimitsCfg limits = {256u, 192u, 64u, 4u, 32u, 64u, 2u, 64u, 64u, 1u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_GROUND, .retained = 0u) &&
                  image_named(TEST_COLORS, s_colors, 4u, 2u) && image_named(TEST_PAIR, s_pair, 2u, 1u) &&
                  image_named(TEST_GRAY, s_gray, 4u, 2u) && image_named(TEST_NORMALS, s_normals, 4u, 2u) &&
                  image_named(TEST_ACROSS, s_across, 4u, 2u) && image_named(TEST_MASK, s_mask, 4u, 2u),
              "the compositor and its surface open, and the images are named");
    matrix_checked();
    reach_checked();
    changes_checked();
    refusals_checked();
    rows_checked();
    const CompositorRoomCfg room = {&s_compositor, s_room, EMBED_SIZEOF(s_room), 2u, 4u, 4u};
    cli_check(compositor_lamp.roomed(&room), "the compositor takes the room of its lamps");
    lamps_checked();
    return cli_on_check();
}
