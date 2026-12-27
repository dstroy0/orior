// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_blend_test.c: the check of the blend modes, the two-color tint and the regions of the compositor. The
// vector row gives the same pixels as the scalar row, in each mode, with a tint and without. Each mode gives the
// pixels of its formula. The tint gives the dark color to the dark parts and the light color to the light parts. A
// cover keeps each channel of a pixel by its share.
//
// A region draws its rectangle of an image at its place, turned over as its flip says, across the edge of a tile. The
// flip across the diagonal draws the rows of the rectangle as columns. A region recorded again marks nothing, and one
// with another tint marks its tile. A region past its image, or with a mode or a flip past its table, records nothing
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../cli/cli_check.h"

#define TEST_WIDTH 128u
#define TEST_HEIGHT 64u
#define TEST_CLEAR FORMATS_RGB(0x10u, 0x10u, 0x10u)
#define TEST_ROW_PIXELS 1027u
#define TEST_IMAGE_WIDTH 8u
#define TEST_IMAGE_HEIGHT 2u

static unsigned char s_block[1u << 20u];
static Compositor s_compositor;
static embed_u32 s_raster[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_target[TEST_ROW_PIXELS];
static embed_u32 s_scalar[TEST_ROW_PIXELS];
static embed_u32 s_source[TEST_ROW_PIXELS];
static embed_u32 s_image[TEST_IMAGE_WIDTH * TEST_IMAGE_HEIGHT];

// a pixel multiplied by its alpha from `seed`: no channel above its alpha
static embed_u32 premultiplied(embed_u32 seed)
{
    const embed_u32 alpha = (seed >> 24u) & 0xffu;
    const embed_u32 red = ((seed >> 16u) & 0xffu) % (alpha + 1u);
    const embed_u32 green = ((seed >> 8u) & 0xffu) % (alpha + 1u);
    const embed_u32 blue = (seed & 0xffu) % (alpha + 1u);
    return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
}

// whether the vector row and the scalar row give the same pixels in `mode` through the tint of `light` and `dark`
static int rows_same(embed_u32 mode, embed_u32 light, embed_u32 dark)
{
    embed_u32 seed = 0x2545f491u + mode;
    for (embed_u32 at = 0u; at < TEST_ROW_PIXELS; at += 1u)
    {
        seed = (seed * 1664525u) + 1013904223u;
        s_source[at] = premultiplied(seed);
        seed = (seed * 1664525u) + 1013904223u;
        s_target[at] = premultiplied(seed);
        s_scalar[at] = s_target[at];
    }
    EMBED_CALL(compositor_blend.row, CompositorBlendCfg, .target = s_target, .source = s_source,
               .count = TEST_ROW_PIXELS, .light = light, .dark = dark, .mode = mode);
    EMBED_CALL(compositor_blend.row_scalar, CompositorBlendCfg, .target = s_scalar, .source = s_source,
               .count = TEST_ROW_PIXELS, .light = light, .dark = dark, .mode = mode);
    int same = 1;
    for (embed_u32 at = 0u; at < TEST_ROW_PIXELS; at += 1u)
    {
        same &= (s_target[at] == s_scalar[at]);
    }
    return same;
}

// `source` blended over `target` by `mode` through the tint of `light` and `dark`, one pixel, by the scalar row
static embed_u32 blended(embed_u32 target, embed_u32 source, embed_u32 mode, embed_u32 light, embed_u32 dark)
{
    embed_u32 made = target;
    EMBED_CALL(compositor_blend.row_scalar, CompositorBlendCfg, .target = &made, .source = &source, .count = 1u,
               .light = light, .dark = dark, .mode = mode);
    return made;
}

// `source` put over a clear pixel through the tint of `light` and `dark`: the tinted pixel
static embed_u32 tinted(embed_u32 source, embed_u32 light, embed_u32 dark)
{
    return blended(0u, source, COMPOSITOR_NORMAL, light, dark);
}

// the pixel at x, y of the check's raster
static embed_u32 pixel(embed_u32 x, embed_u32 y)
{
    return s_raster[(y * TEST_WIDTH) + x];
}

// the content layer of surface 0 recorded with one region of the image, and ended: the tiles it marked
static embed_u32 region_recorded(embed_i32 x, embed_i32 y, embed_u32 source_x, embed_u32 width, embed_u32 light,
                                 embed_u32 flip)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    (void)EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                     .surface = 0u, .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(x), .y = COMPOSITOR_FIXED(y),
                     .image = 0u, .source_x = source_x, .source_y = 0u, .width = width, .height = TEST_IMAGE_HEIGHT,
                     .light = light, .dark = COMPOSITOR_DARK_NONE, .mode = COMPOSITOR_NORMAL, .flip = flip);
    return EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                      .layer = COMPOSITOR_CONTENT);
}

// the dirty tiles of surface 0 made into the check's raster
static embed_u32 composed(void)
{
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, s_raster, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    return EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                      .raster = &raster);
}

// the formulas of the modes and of the tint, on pixels with results worked by hand
static void formulas_checked(void)
{
    cli_check(blended(0x40404040u, 0x40404040u, COMPOSITOR_ADDITIVE, COMPOSITOR_LIGHT_NONE, 0u) == 0x80808080u,
              "additive adds each channel");
    cli_check(blended(0xc0c0c0c0u, 0xc0c0c0c0u, COMPOSITOR_ADDITIVE, COMPOSITOR_LIGHT_NONE, 0u) == 0xffffffffu,
              "additive stops at 255");
    cli_check(blended(0xffffffffu, 0xff808080u, COMPOSITOR_MULTIPLY, COMPOSITOR_LIGHT_NONE, 0u) == 0xff808080u,
              "multiply of an opaque grey over white is the grey");
    cli_check(blended(0xffffffffu, 0x80404040u, COMPOSITOR_MULTIPLY, COMPOSITOR_LIGHT_NONE, 0u) == 0xffbfbfbfu,
              "multiply of a half grey keeps the rest of the white, and the alpha goes over");
    cli_check(blended(0xff808080u, 0xff808080u, COMPOSITOR_SCREEN, COMPOSITOR_LIGHT_NONE, 0u) == 0xffc0c0c0u,
              "screen of a grey over the same grey lights it");
    cli_check(blended(0xff204060u, 0x80402010u, COMPOSITOR_NORMAL, COMPOSITOR_LIGHT_NONE, 0u) == 0xff504040u,
              "normal keeps the target by the alpha that the source leaves");
    cli_check(tinted(0xff000000u, COMPOSITOR_LIGHT_NONE, 0x00ff0000u) == 0xffff0000u,
              "the dark color takes the place of black");
    cli_check(tinted(0xffffffffu, 0xff00ff00u, 0x00ff0000u) == 0xff00ff00u,
              "the light color takes the place of white, and the dark color gives it nothing");
    cli_check(tinted(0xffffffffu, 0x80808080u, COMPOSITOR_DARK_NONE) == 0x80808080u,
              "the alpha of the light color is the opacity");
    cli_check(tinted(0xff123456u, COMPOSITOR_LIGHT_NONE, COMPOSITOR_DARK_NONE) == 0xff123456u,
              "the tint of no change changes nothing");
    embed_u32 pixels[3] = {0xff804020u, 0xff804020u, 0xff804020u};
    const float cover[3] = {1.0f, 0.5f, 0.0f};
    EMBED_CALL(compositor_blend.covered, CompositorCoverCfg, .target = pixels, .cover = cover, .count = 3u);
    cli_check((pixels[0] == 0xff804020u) && (pixels[1] == 0x80402010u) && (pixels[2] == 0u),
              "a cover keeps each channel of a pixel by its share");
}

// the regions of the image, composed
static void regions_checked(void)
{
    for (embed_u32 at = 0u; at < (TEST_IMAGE_WIDTH * TEST_IMAGE_HEIGHT); at += 1u)
    {
        s_image[at] = FORMATS_RGB(at + 1u, 2u * at, 3u * at);
    }
    cli_check(EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                         .pixels = s_image, .width = TEST_IMAGE_WIDTH, .height = TEST_IMAGE_HEIGHT),
              "the image is named");
    (void)composed();
    cli_check(region_recorded(10, 10, 1u, 3u, COMPOSITOR_LIGHT_NONE, 0u) == 1u,
              "a region inside a tile marks that tile");
    cli_check((composed() == 1u) && (pixel(10u, 10u) == s_image[1]) && (pixel(12u, 11u) == s_image[11]) &&
                  (pixel(13u, 10u) == TEST_CLEAR) && (pixel(9u, 10u) == TEST_CLEAR),
              "a region draws its rectangle of the image at its place");
    cli_check(region_recorded(10, 10, 1u, 3u, COMPOSITOR_LIGHT_NONE, 0u) == 0u,
              "the same region recorded again marks nothing");
    cli_check(region_recorded(10, 10, 1u, 3u, 0x80808080u, 0u) == 1u, "a region with another tint marks its tile");
    cli_check((composed() == 1u) &&
                  (pixel(10u, 10u) == blended(TEST_CLEAR, s_image[1], COMPOSITOR_NORMAL, 0x80808080u, 0u)),
              "the region draws through its tint");
    (void)region_recorded(10, 10, 1u, 3u, COMPOSITOR_LIGHT_NONE, COMPOSITOR_FLIP_DIAGONAL);
    (void)composed();
    cli_check((pixel(10u, 10u) == s_image[1]) && (pixel(11u, 10u) == s_image[9]) && (pixel(10u, 12u) == s_image[3]) &&
                  (pixel(11u, 12u) == s_image[11]) && (pixel(12u, 10u) == TEST_CLEAR) &&
                  (pixel(10u, 13u) == TEST_CLEAR),
              "a region of 3 by 2 turned across its diagonal draws 2 by 3, its rows as columns");
    (void)region_recorded(10, 10, 1u, 3u, COMPOSITOR_LIGHT_NONE, COMPOSITOR_FLIP_DIAGONAL | COMPOSITOR_FLIP_ACROSS);
    (void)composed();
    cli_check((pixel(11u, 10u) == s_image[1]) && (pixel(10u, 10u) == s_image[9]) && (pixel(10u, 12u) == s_image[11]),
              "the diagonal and then across is a quarter turn clockwise");
    (void)region_recorded(10, 10, 1u, 3u, COMPOSITOR_LIGHT_NONE, COMPOSITOR_FLIP_DIAGONAL | COMPOSITOR_FLIP_DOWN);
    (void)composed();
    cli_check((pixel(10u, 10u) == s_image[3]) && (pixel(10u, 12u) == s_image[1]) && (pixel(11u, 10u) == s_image[11]),
              "the diagonal and then down is a quarter turn the other way");
    cli_check(region_recorded(20, 60, 0u, TEST_IMAGE_WIDTH, COMPOSITOR_LIGHT_NONE, COMPOSITOR_FLIP_DIAGONAL) == 1u,
              "a region that turns below the surface marks the tile that it moved from and that it covers");
    (void)composed();
    cli_check((pixel(20u, 60u) == s_image[0]) && (pixel(21u, 63u) == s_image[11]) && (pixel(22u, 60u) == TEST_CLEAR),
              "a region that turns past the edge of the surface draws its part on the surface");
    (void)region_recorded(63, 20, 0u, TEST_IMAGE_WIDTH, COMPOSITOR_LIGHT_NONE, COMPOSITOR_FLIPS);
    (void)composed();
    cli_check((pixel(63u, 20u) == s_image[15]) && (pixel(64u, 20u) == s_image[7]) && (pixel(63u, 27u) == s_image[8]) &&
                  (pixel(64u, 27u) == s_image[0]) && (pixel(65u, 20u) == TEST_CLEAR),
              "a region with all three flips draws across the edge of a tile");
    cli_check(region_recorded(60, 20, 0u, TEST_IMAGE_WIDTH, COMPOSITOR_LIGHT_NONE,
                              COMPOSITOR_FLIP_ACROSS | COMPOSITOR_FLIP_DOWN) == 2u,
              "a region across the edge of a tile marks both tiles, and the region it moved from");
    (void)composed();
    cli_check((pixel(60u, 20u) == s_image[15]) && (pixel(63u, 20u) == s_image[12]) &&
                  (pixel(64u, 20u) == s_image[11]) && (pixel(67u, 21u) == s_image[0]) &&
                  (pixel(10u, 10u) == TEST_CLEAR),
              "a region turned over across and down reads its image from the far corner, across the tile's edge");
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    cli_check(!EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                          .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u, .source_x = 6u, .width = 3u,
                          .height = 1u, .light = COMPOSITOR_LIGHT_NONE) &&
                  !EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                              .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u, .width = 1u, .height = 1u,
                              .light = COMPOSITOR_LIGHT_NONE, .mode = COMPOSITOR_MODES) &&
                  !EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                              .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u, .width = 1u, .height = 1u,
                              .light = COMPOSITOR_LIGHT_NONE, .flip = 8u) &&
                  !EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                              .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 1u, .width = 1u, .height = 1u,
                              .light = COMPOSITOR_LIGHT_NONE),
              "a region past its image, of a mode or a flip that has no meaning, or of no image, records nothing");
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    for (embed_u32 mode = 0u; mode < COMPOSITOR_MODES; mode += 1u)
    {
        cli_check(rows_same(mode, COMPOSITOR_LIGHT_NONE, COMPOSITOR_DARK_NONE),
                  "the vector row gives the same pixels as the scalar row in each mode");
        cli_check(rows_same(mode, 0xc0806040u, 0x00305070u),
                  "and the same pixels with a tint of two colors in each mode");
    }
    formulas_checked();
    const CompositorLimitsCfg limits = {TEST_WIDTH, TEST_HEIGHT, 64u, 4u, 16u, 64u, 2u, 64u, 64u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_CLEAR),
              "the compositor is placed and a surface opens");
    regions_checked();
    return cli_on_check();
}
