// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_light_test.c: the check of the blur, the shadow, the normal maps and the lights of the compositor. The
// vector blur and the vector light give the same pixels as their scalar forms. A blur keeps a flat field flat and
// spreads a point the same way on each side. A blur too wide, or with short work, changes nothing.
//
// A field of flat heights gives flat normals, and a slope leans its normals away. A light gives the pixels of its
// formula. A normal turned to a light takes more of it, and a flip turns the normals with the region. A lit region
// draws through the lights of its surface, and a change of the lights draws it again
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../cli/cli_check.h"

#define TEST_FIELD_WIDTH 37u
#define TEST_FIELD_HEIGHT 23u
#define TEST_SIDE 31u
#define TEST_ROW_PIXELS 1027u
#define TEST_WORK_PIXELS 4096u
#define TEST_WIDTH 64u
#define TEST_HEIGHT 64u
#define TEST_CLEAR FORMATS_RGB(0x10u, 0x10u, 0x10u)

static embed_u32 s_field[TEST_SIDE * TEST_SIDE * 4u];
static embed_u32 s_other[TEST_SIDE * TEST_SIDE * 4u];
static embed_u32 s_work[TEST_WORK_PIXELS];
static embed_u32 s_pixels[TEST_ROW_PIXELS];
static embed_u32 s_scalar[TEST_ROW_PIXELS];
static embed_u32 s_normals[TEST_ROW_PIXELS];
static unsigned char s_block[1u << 20u];
static Compositor s_compositor;
static embed_u32 s_raster[TEST_WIDTH * TEST_HEIGHT];
static const embed_u32 s_image[4] = {0xff404040u, 0xff404040u, 0xff404040u, 0xff404040u};
static const embed_u32 s_flat[4] = {COMPOSITOR_FLAT, COMPOSITOR_FLAT, COMPOSITOR_FLAT, COMPOSITOR_FLAT};

// the next value of a seed, as a linear congruence steps it
static embed_u32 stepped(embed_u32 *seed)
{
    *seed = (*seed * 1664525u) + 1013904223u;
    return *seed;
}

// a pixel multiplied by its alpha from `seed`: no channel above its alpha
static embed_u32 premultiplied(embed_u32 seed)
{
    const embed_u32 alpha = (seed >> 24u) & 0xffu;
    const embed_u32 red = ((seed >> 16u) & 0xffu) % (alpha + 1u);
    const embed_u32 green = ((seed >> 8u) & 0xffu) % (alpha + 1u);
    const embed_u32 blue = (seed & 0xffu) % (alpha + 1u);
    return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
}

// the field of `width` by `height` blurred by `sigma` in the vector form, or the scalar form: 1 where it blurred
static int blurred(embed_u32 *field, embed_u32 width, embed_u32 height, float sigma, int scalar)
{
    const CompositorBlurCfg blur = {.pixels = field,
                                    .width = width,
                                    .height = height,
                                    .stride = width,
                                    .work = s_work,
                                    .work_bytes = EMBED_SIZEOF(s_work),
                                    .sigma = sigma};
    return scalar ? compositor_blur_table.blur_scalar(&blur) : compositor_blur_table.blur(&blur);
}

// whether the vector blur and the scalar blur give the same pixels for `sigma`, and no channel passes its alpha
static int blurs_same(float sigma)
{
    embed_u32 seed = 0x9e3779b9u;
    const embed_u32 pixels = TEST_FIELD_WIDTH * TEST_FIELD_HEIGHT;
    for (embed_u32 at = 0u; at < pixels; at += 1u)
    {
        s_field[at] = premultiplied(stepped(&seed));
        s_other[at] = s_field[at];
    }
    const int made = blurred(s_field, TEST_FIELD_WIDTH, TEST_FIELD_HEIGHT, sigma, 0) &&
                     blurred(s_other, TEST_FIELD_WIDTH, TEST_FIELD_HEIGHT, sigma, 1);
    int same = made;
    for (embed_u32 at = 0u; at < pixels; at += 1u)
    {
        const embed_u32 alpha = s_field[at] >> 24u;
        same &= (s_field[at] == s_other[at]) && (((s_field[at] >> 16u) & 0xffu) <= alpha) &&
                (((s_field[at] >> 8u) & 0xffu) <= alpha) && ((s_field[at] & 0xffu) <= alpha);
    }
    return same;
}

// the field of the side of the check, all of `color`, with `point` at its center where it is not 0
static void field_filled(embed_u32 color, embed_u32 point)
{
    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        s_field[at] = color;
    }
    s_field[((TEST_SIDE / 2u) * TEST_SIDE) + (TEST_SIDE / 2u)] |= point;
}

// the pixel at x, y of the field of the side of the check
static embed_u32 at_field(embed_u32 x, embed_u32 y)
{
    return s_field[(y * TEST_SIDE) + x];
}

static void blurs_checked(void)
{
    cli_check(blurs_same(0.8f) && blurs_same(2.5f) && blurs_same(9.0f),
              "the vector blur gives the same pixels as the scalar blur, with no channel past its alpha");
    field_filled(0xff808080u, 0u);
    cli_check(blurred(s_field, TEST_SIDE, TEST_SIDE, 2.0f, 0) && (at_field(15u, 15u) == 0xff808080u),
              "a blur keeps a flat field flat");
    field_filled(0u, 0xffffffffu);
    cli_check(blurred(s_field, TEST_SIDE, TEST_SIDE, 0.3f, 0) && (at_field(15u, 15u) == 0xffffffffu) &&
                  (at_field(14u, 15u) == 0u),
              "a sigma below 0.5 changes nothing");
    cli_check(!blurred(s_field, TEST_SIDE, TEST_SIDE, 200.0f, 0) && (at_field(15u, 15u) == 0xffffffffu),
              "a blur wider than the widest box changes nothing");
    const CompositorBlurCfg short_work = {.pixels = s_field,
                                          .width = TEST_SIDE,
                                          .height = TEST_SIDE,
                                          .stride = TEST_SIDE,
                                          .work = s_work,
                                          .work_bytes = 16ULL,
                                          .sigma = 2.0f};
    cli_check(!compositor_blur_table.blur(&short_work) && (at_field(15u, 15u) == 0xffffffffu),
              "a blur with short work changes nothing");
    cli_check(blurred(s_field, TEST_SIDE, TEST_SIDE, 2.0f, 0) && (at_field(15u, 15u) < 0xffffffffu) &&
                  (at_field(15u, 15u) != 0u) && (at_field(12u, 15u) == at_field(18u, 15u)) &&
                  (at_field(15u, 12u) == at_field(15u, 18u)) && (at_field(0u, 0u) == 0u),
              "a blur spreads a point the same way left and right, and up and down, and not to the far corner");
    field_filled(0u, 0xffffffffu);
    cli_check(EMBED_CALL(compositor_blur_table.blur, CompositorBlurCfg, .pixels = s_field, .width = TEST_SIDE,
                         .height = TEST_SIDE, .stride = TEST_SIDE, .work = s_work, .work_bytes = EMBED_SIZEOF(s_work),
                         .sigma = 2.0f, .sigma_down = 0.0f, .apart = 1u) &&
                  (at_field(13u, 15u) != 0u) && (at_field(13u, 15u) == at_field(17u, 15u)) &&
                  (at_field(15u, 14u) == 0u) && (at_field(15u, 16u) == 0u),
              "a blur with its sigmas apart spreads a point across alone where the sigma down is 0");
    field_filled(0u, 0xffffffffu);
    cli_check(EMBED_CALL(compositor_blur_table.blur_scalar, CompositorBlurCfg, .pixels = s_field, .width = TEST_SIDE,
                         .height = TEST_SIDE, .stride = TEST_SIDE, .work = s_work, .work_bytes = EMBED_SIZEOF(s_work),
                         .sigma = 0.0f, .sigma_down = 2.0f, .apart = 1u) &&
                  (at_field(15u, 13u) != 0u) && (at_field(14u, 15u) == 0u),
              "a blur with its sigmas apart spreads a point down alone where the sigma across is 0");

    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        const embed_u32 x = at % TEST_SIDE;
        const embed_u32 y = at / TEST_SIDE;
        s_other[at] = ((x >= 5u) && (x < 26u) && (y >= 5u) && (y < 26u)) ? 0xffff0000u : 0u;
    }
    cli_check(EMBED_CALL(compositor_blur_table.shadow, CompositorShadowCfg, .target = s_field, .source = s_other,
                         .width = TEST_SIDE, .height = TEST_SIDE, .stride = TEST_SIDE, .work = s_work,
                         .work_bytes = EMBED_SIZEOF(s_work), .sigma = 1.5f, .color = 0x80000000u) &&
                  (at_field(15u, 15u) == 0x80000000u) && (at_field(0u, 0u) == 0u) &&
                  ((at_field(5u, 15u) >> 24u) < 0x80u) && ((at_field(5u, 15u) >> 24u) > 0u),
              "a shadow is its color inside the sprite, soft at its edge, and clear far from it");
}

static void normals_checked(void)
{
    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        s_other[at] = 0x80000000u;
    }
    EMBED_CALL(compositor_light.normals, CompositorNormalsCfg, .normals = s_field, .heights = s_other,
               .width = TEST_SIDE, .height = TEST_SIDE, .stride = TEST_SIDE, .depth = 4.0f);
    cli_check(at_field(15u, 15u) == COMPOSITOR_FLAT, "a field of flat heights gives flat normals");
    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        s_other[at] = ((at % TEST_SIDE) * 8u) << 24u;
    }
    EMBED_CALL(compositor_light.normals, CompositorNormalsCfg, .normals = s_field, .heights = s_other,
               .width = TEST_SIDE, .height = TEST_SIDE, .stride = TEST_SIDE, .depth = 4.0f);
    cli_check((((at_field(15u, 15u) >> 16u) & 0xffu) < 128u) && (((at_field(15u, 15u) >> 8u) & 0xffu) == 128u) &&
                  ((at_field(15u, 15u) >> 24u) == 0xffu),
              "a slope up across leans its normals back across, and not up or down");
}

// one pixel lit with a light of `light_count` at x, y, z, and the ambient light
static embed_u32 lit(embed_u32 pixel, embed_u32 normal, embed_u32 flip, embed_u32 light_count, float x, float z,
                     embed_u32 ambient)
{
    const CompositorLight light = {.x = x, .y = 0.5f, .z = z, .strength = 1.0f, .color = 0xffffffu};
    embed_u32 made = pixel;
    EMBED_CALL(compositor_light.row_scalar, CompositorLightRowCfg, .pixels = &made, .normals = &normal, .count = 1u,
               .x = 0.5f, .y = 0.5f, .flip = flip, .lights = &light, .light_count = light_count, .ambient = ambient);
    return made;
}

// whether the vector light and the scalar light give the same pixels with the flip `flip`
static int lights_same(embed_u32 flip)
{
    embed_u32 seed = 0x2545f491u + flip;
    CompositorLight lights[COMPOSITOR_LIGHTS];
    for (embed_u32 at = 0u; at < COMPOSITOR_LIGHTS; at += 1u)
    {
        // a light from -512 to 511 across and down, 1 to 256 up, with a strength from 0 to 2
        lights[at] = (CompositorLight){.x = (float)(int)(stepped(&seed) % 1024u) - 512.0f,
                                       .y = (float)(int)(stepped(&seed) % 1024u) - 512.0f,
                                       .z = (float)(stepped(&seed) % 256u) + 1.0f,
                                       .strength = (float)(stepped(&seed) % 512u) / 256.0f,
                                       .color = stepped(&seed) & 0xffffffu};
    }
    for (embed_u32 at = 0u; at < TEST_ROW_PIXELS; at += 1u)
    {
        s_pixels[at] = premultiplied(stepped(&seed));
        s_scalar[at] = s_pixels[at];
        s_normals[at] = stepped(&seed) | 0xff000000u;
    }
    const CompositorLightRowCfg row = {.pixels = s_pixels,
                                       .normals = s_normals,
                                       .count = TEST_ROW_PIXELS,
                                       .x = -300.5f,
                                       .y = 17.5f,
                                       .flip = flip,
                                       .lights = lights,
                                       .light_count = COMPOSITOR_LIGHTS,
                                       .ambient = 0x203040u};
    compositor_light.row(&row);
    CompositorLightRowCfg scalar = row;
    scalar.pixels = s_scalar;
    compositor_light.row_scalar(&scalar);
    int same = 1;
    for (embed_u32 at = 0u; at < TEST_ROW_PIXELS; at += 1u)
    {
        const embed_u32 alpha = s_pixels[at] >> 24u;
        same &= (s_pixels[at] == s_scalar[at]) && (((s_pixels[at] >> 16u) & 0xffu) <= alpha);
    }
    return same;
}

static void lights_checked(void)
{
    cli_check(lights_same(0u) && lights_same(COMPOSITOR_FLIP_ACROSS) && lights_same(COMPOSITOR_FLIP_DOWN) &&
                  lights_same(COMPOSITOR_FLIP_ACROSS | COMPOSITOR_FLIP_DOWN) && lights_same(COMPOSITOR_FLIP_DIAGONAL) &&
                  lights_same(COMPOSITOR_FLIPS),
              "the vector light gives the same pixels as the scalar light with each flip");
    cli_check(lit(0xff404040u, COMPOSITOR_FLAT, 0u, 0u, 0.0f, 1.0f, 0xffffffu) == 0xff404040u,
              "a white light from no place and no other light changes nothing");
    cli_check(lit(0xc0404040u, COMPOSITOR_FLAT, 0u, 0u, 0.0f, 1.0f, 0u) == 0xc0000000u,
              "with no light a pixel is black, and keeps its alpha");
    cli_check(lit(0xff404040u, COMPOSITOR_FLAT, 0u, 1u, 0.5f, 100.0f, 0u) == 0xffc0c0c0u,
              "a white light straight above a flat normal gives the color whole, and half of a white glint");
    const embed_u32 toward = lit(0xff808080u, 0xffff8080u, 0u, 1u, 1000.0f, 1.0f, 0u);
    const embed_u32 away = lit(0xff808080u, 0xff018080u, 0u, 1u, 1000.0f, 1.0f, 0u);
    cli_check(((toward & 0xffu) > (away & 0xffu)) && ((away & 0xffu) == 0u),
              "a normal turned to a light takes more of it than a normal turned away");
    cli_check(lit(0xff808080u, 0xffff8080u, COMPOSITOR_FLIP_ACROSS, 1u, 1000.0f, 1.0f, 0u) == away,
              "a flip across turns the normals across");
    // a normal with green alone leans up the image. The diagonal turns it to the left of the surface
    cli_check(lit(0xffffffffu, 0xff80ff80u, COMPOSITOR_FLIP_DIAGONAL, 1u, -99.5f, 0.0f, 0u) == 0xffffffffu,
              "a turned region takes the light at its left through the normal that leans up its image");
    cli_check(lit(0xffffffffu, 0xff80ff80u, COMPOSITOR_FLIP_DIAGONAL, 1u, 100.5f, 0.0f, 0u) == 0xff000000u,
              "and no light from its right");
}

// the dirty tiles of surface 0 made into the check's raster
static embed_u32 composed(void)
{
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, s_raster, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    return EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                      .raster = &raster);
}

static void regions_checked(void)
{
    const CompositorLimitsCfg limits = {TEST_WIDTH, TEST_HEIGHT, 64u, 4u, 16u, 64u, 2u, 64u, 64u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_CLEAR) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                             .pixels = s_image, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 1u,
                             .pixels = s_flat, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 2u,
                             .pixels = s_flat, .width = 1u, .height = 2u),
              "the compositor is placed, a surface opens, and the image and its normals are named");
    (void)composed();
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    const int recorded =
        EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor, .surface = 0u,
                   .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(8), .y = COMPOSITOR_FIXED(8), .image = 0u,
                   .width = 2u, .height = 2u, .light = COMPOSITOR_LIGHT_NONE, .lit = 1, .normals = 1u);
    const int refused = EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg,
                                   .compositor = &s_compositor, .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u,
                                   .width = 2u, .height = 2u, .light = COMPOSITOR_LIGHT_NONE, .lit = 1, .normals = 2u);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    cli_check(recorded && !refused, "a region lights through normals of its size, and not through others");
    cli_check((composed() == 1u) && (s_raster[(8u * TEST_WIDTH) + 8u] == 0xff404040u),
              "a surface opens with a white light from no place, and a lit region shows as it is");
    cli_check(EMBED_CALL(compositor_light.set, CompositorLightsCfg, .compositor = &s_compositor, .surface = 0u,
                         .lights = EMBED_NULL, .count = 0u, .ambient = 0u) &&
                  (composed() == 1u) && (s_raster[(9u * TEST_WIDTH) + 9u] == 0xff000000u) &&
                  !EMBED_CALL(compositor_light.set, CompositorLightsCfg, .compositor = &s_compositor, .surface = 0u,
                              .lights = EMBED_NULL, .count = COMPOSITOR_LIGHTS + 1u),
              "a change of the lights draws a lit region again, and more lights than the table holds change nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    blurs_checked();
    normals_checked();
    lights_checked();
    regions_checked();
    return cli_on_check();
}
