// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_mesh_test.c: the check of the textured triangles of the compositor. Two triangles that share an edge
// fill each pixel of their quad once, at any angle. A quad over the whole image at its size gives each texel at its
// pixel, with the nearest texel and with the mix of four. The mix of a stretched image gives the shares of its two
// texels.
//
// The call multiplies a texel by its alpha where the image does not. A whole texel has an alpha of 255, and a
// kept texel puts its four channels in the place of the pixel. A count that is no multiple of 3, a place past the
// vertices, or a vertex past 65535 pixels draws nothing
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../../../../../includes/graphics/raster/raster_smooth.h"
#include "../cli/cli_check.h"

#define TEST_SIDE 16u

static embed_u32 s_pixels[TEST_SIDE * TEST_SIDE];
static Raster s_target = {TEST_SIDE, TEST_SIDE, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
static const embed_u32 s_quad[6] = {0u, 1u, 2u, 0u, 2u, 3u};
static const float s_whole[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};

// the target made clear
static void cleared(void)
{
    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        s_pixels[at] = 0u;
    }
}

// the quad at `corners` drawn from all of `image`. The answer of the call
static int quad_drawn(const float *corners, const Raster *image, int linear, int premultiplied)
{
    return EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target, .source = image,
                      .positions = corners, .uvs = s_whole, .triangles = s_quad, .vertices = 4u, .count = 6u,
                      .linear = linear, .premultiplied = premultiplied);
}

// Two triangles at an angle, each of half alpha: no pixel takes both, and some take one
static void seams_checked(void)
{
    static embed_u32 s_half[1] = {0x80000080u};
    const Raster half = {1u, 1u, s_half, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {1.3f, 0.7f, 13.6f, 2.1f, 12.2f, 14.4f, 0.4f, 12.9f};
    cleared();
    cli_check(quad_drawn(corners, &half, 1, 1), "a quad of two triangles draws");
    embed_u32 once = 0u;
    embed_u32 twice = 0u;
    for (embed_u32 at = 0u; at < (TEST_SIDE * TEST_SIDE); at += 1u)
    {
        once += ((s_pixels[at] >> 24u) == 0x80u) ? 1u : 0u;
        twice += ((s_pixels[at] >> 24u) > 0x80u) ? 1u : 0u;
    }
    cli_check((once > 100u) && (twice == 0u), "the two triangles fill each pixel of the quad once, with no seam");
}

// A quad over a 4 by 4 image at its size gives each texel at its pixel
static void texels_checked(int linear)
{
    static embed_u32 s_image[16];
    for (embed_u32 at = 0u; at < 16u; at += 1u)
    {
        s_image[at] = 0xff000000u | (at * 0x00101010u);
    }
    const Raster image = {4u, 4u, s_image, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    cleared();
    (void)quad_drawn(corners, &image, linear, 1);
    int same = 1;
    for (embed_u32 y = 0u; y < 4u; y += 1u)
    {
        for (embed_u32 x = 0u; x < 4u; x += 1u)
        {
            same &= (s_pixels[(y * TEST_SIDE) + x] == s_image[(y * 4u) + x]);
        }
    }
    cli_check(same && (s_pixels[4] == 0u) && (s_pixels[4u * TEST_SIDE] == 0u),
              linear ? "the mix of four gives each texel at its pixel" : "the nearest texel lands at its pixel");
}

// An image of a black texel and a white one, stretched four pixels wide, mixes in shares of a quarter
static void mix_checked(void)
{
    static embed_u32 s_pair[2] = {0xff000000u, 0xffffffffu};
    const Raster pair = {2u, 1u, s_pair, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 1.0f, 0.0f, 1.0f};
    cleared();
    (void)quad_drawn(corners, &pair, 1, 1);
    cli_check((s_pixels[0] == 0xff000000u) && (s_pixels[1] == 0xff404040u) && (s_pixels[2] == 0xffbfbfbfu) &&
                  (s_pixels[3] == 0xffffffffu),
              "the mix of a stretched image takes each texel by its share");
}

// The pair of texels stretched by each Smoothing. The nearest texel has one hard edge, and ten tenths are the whole
// mix. Five tenths are half way, and the cubic goes past the mix at both sides of the edge
static void smoothing_checked(void)
{
    static embed_u32 s_pair[2] = {0xff000000u, 0xffffffffu};
    const Raster pair = {2u, 1u, s_pair, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 8.0f, 0.0f, 8.0f, 1.0f, 0.0f, 1.0f};
    static const embed_u32 s_steps[4] = {0u, 5u, 10u, 11u};
    embed_u32 made[4][2] = {{0u}};
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        cleared();
        (void)EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target, .source = &pair,
                         .positions = corners, .uvs = s_whole, .triangles = s_quad, .vertices = 4u, .count = 6u,
                         .premultiplied = 1, .smoothing = RASTER_SMOOTHED(s_steps[at]));
        made[at][0] = s_pixels[3] & 0xffu;
        made[at][1] = s_pixels[4] & 0xffu;
    }
    cli_check((made[0][0] == 0u) && (made[0][1] == 255u) && (made[1][0] == 48u) && (made[1][1] == 207u) &&
                  (made[2][0] == 96u) && (made[2][1] == 159u) && (made[3][0] == 88u) && (made[3][1] == 167u),
              "Smoothing goes from the nearest texel through the shares of the mix to the cubic");
}

// The sample of a pixel moves the place that the quad must hold, and leaves its color
static void samples_checked(void)
{
    static embed_u32 s_pair[2] = {0xff000000u, 0xffffffffu};
    const Raster pair = {2u, 1u, s_pair, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 3.6f, 0.0f, 3.6f, 1.0f, 0.0f, 1.0f};
    embed_u32 made[2][2] = {{0u}};
    for (embed_u32 at = 0u; at < 2u; at += 1u)
    {
        cleared();
        (void)EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target, .source = &pair,
                         .positions = corners, .uvs = s_whole, .triangles = s_quad, .vertices = 4u, .count = 6u,
                         .linear = 1, .premultiplied = 1, .sample = {(at == 0u) ? 0 : 64, 0});
        made[at][0] = s_pixels[1];
        made[at][1] = s_pixels[3];
    }
    cli_check((made[0][0] == made[1][0]) && (made[0][1] != 0u) && (made[1][1] == 0u),
              "a sample past the edge leaves its pixel clear, and moves no color");
}

// The call multiplies a texel of half alpha by its alpha where the image does not
static void straight_checked(void)
{
    static embed_u32 s_red[1] = {0x80ff0000u};
    const Raster red = {1u, 1u, s_red, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 2.0f, 0.0f, 2.0f, 2.0f, 0.0f, 2.0f};
    cleared();
    (void)quad_drawn(corners, &red, 0, 0);
    cli_check(s_pixels[0] == 0x80800000u, "the call multiplies a texel by its alpha where the image does not");
}

// The quad drawn from `image` two times over a target of white, each texel read by `texels`. The first pixel
static embed_u32 texel_read(const Raster *image, embed_u32 texels)
{
    const float corners[8] = {0.0f, 0.0f, 2.0f, 0.0f, 2.0f, 2.0f, 0.0f, 2.0f};
    cleared();
    s_pixels[0] = 0xffffffffu;
    for (embed_u32 turn = 0u; turn < 2u; turn += 1u)
    {
        (void)EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target, .source = image,
                         .positions = corners, .uvs = s_whole, .triangles = s_quad, .vertices = 4u, .count = 6u,
                         .linear = 1, .texels = texels);
    }
    return s_pixels[0];
}

// A whole texel and a kept texel lose nothing by their alpha, over a pixel that is there and over themselves
static void values_checked(void)
{
    static embed_u32 s_value[1] = {0x40c0e020u};
    const Raster value = {1u, 1u, s_value, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    cli_check(texel_read(&value, COMPOSITOR_TEXELS_WHOLE) == 0xffc0e020u, "a whole texel has an alpha of 255");
    cli_check(texel_read(&value, COMPOSITOR_TEXELS_KEPT) == 0x40c0e020u, "a kept texel has its four channels");
    s_value[0] = 0x00c0e020u;
    cli_check(texel_read(&value, COMPOSITOR_TEXELS_KEPT) == 0x00c0e020u,
              "a kept texel with an alpha of 0 takes the place of the pixel");
}

// The quad drawn from the value `value` over a target of white, by the alpha of the texel `weight` and through the turn
// `turn`. The first pixel
static embed_u32 weighed_read(embed_u32 value, embed_u32 weight, const float *turn)
{
    embed_u32 value_pixel[1] = {value};
    embed_u32 weight_pixel[1] = {weight};
    const Raster values = {1u, 1u, value_pixel, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const Raster weights = {1u, 1u, weight_pixel, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 2.0f, 0.0f, 2.0f, 2.0f, 0.0f, 2.0f};
    cleared();
    s_pixels[0] = 0xffffffffu;
    (void)EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target, .source = &values,
                     .positions = corners, .uvs = s_whole, .triangles = s_quad, .vertices = 4u, .count = 6u,
                     .linear = 1, .texels = COMPOSITOR_TEXELS_WEIGHED, .weights = &weights, .turn = turn);
    return s_pixels[0];
}

// A weighed texel goes over the target by the alpha of another image, and not by its own alpha. A turn changes the two
// ways of a normal first
static void weighed_checked(void)
{
    // the turn of 90 degrees: a step to the right goes down, and a step down goes to the left
    static const float s_turn[4] = {0.0f, 1.0f, -1.0f, 0.0f};
    cli_check(weighed_read(0x40c0e020u, 0xff102030u, EMBED_NULL) == 0x40c0e020u,
              "a weighed texel under a whole weight takes the place of the pixel with its four channels");
    cli_check(weighed_read(0x40c0e020u, 0x00ffffffu, EMBED_NULL) == 0xffffffffu,
              "a texel with no weight changes nothing");
    cli_check(weighed_read(0x40c0e020u, 0x80000000u, EMBED_NULL) == 0x9fdfef8fu,
              "a half weight takes half of the texel and half of the pixel");
    cli_check(weighed_read(0xffff8080u, 0xff000000u, s_turn) == 0xff800180u,
              "a turn of 90 points a normal to the right down");
}

// With `culled`, a quad draws from its front alone, whichever way its triangles list their corners
static void culled_checked(void)
{
    static embed_u32 s_white[1] = {0xffffffffu};
    static const embed_u32 s_turned[6] = {0u, 2u, 1u, 0u, 3u, 2u};
    const Raster white = {1u, 1u, s_white, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float front[8] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    const float back[8] = {4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 4.0f};
    for (unsigned int way = 0u; way < 4u; way += 1u)
    {
        const int faces = way < 2u;
        cleared();
        const int drawn = EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target,
                                     .source = &white, .positions = faces ? front : back, .uvs = s_whole,
                                     .triangles = ((way & 1u) != 0u) ? s_turned : s_quad, .vertices = 4u, .count = 6u,
                                     .premultiplied = 1, .culled = 1);
        cli_check(drawn && (s_pixels[0] == (faces ? 0xffffffffu : 0u)), "a culled mesh shows its front alone");
    }
    cleared();
    (void)quad_drawn(back, &white, 0, 1);
    cli_check(s_pixels[0] == 0xffffffffu, "a mesh with no `culled` shows its back");
}

// Each refusal draws nothing
static void refusals_checked(void)
{
    static embed_u32 s_white[1] = {0xffffffffu};
    const Raster white = {1u, 1u, s_white, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const float corners[8] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    const float far[8] = {0.0f, 0.0f, 70000.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    static const embed_u32 s_past[6] = {0u, 1u, 2u, 0u, 2u, 4u};
    cleared();
    const int four = EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target,
                                .source = &white, .positions = corners, .uvs = s_whole, .triangles = s_quad,
                                .vertices = 4u, .count = 4u, .linear = 0, .premultiplied = 1);
    const int past = EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &s_target,
                                .source = &white, .positions = corners, .uvs = s_whole, .triangles = s_past,
                                .vertices = 4u, .count = 6u, .linear = 0, .premultiplied = 1);
    const int further = quad_drawn(far, &white, 0, 1);
    cli_check(!four && !past && !further && (s_pixels[0] == 0u),
              "a count of no triangles, a place past the vertices, or a vertex too far draws nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    seams_checked();
    culled_checked();
    texels_checked(0);
    texels_checked(1);
    mix_checked();
    smoothing_checked();
    samples_checked();
    straight_checked();
    values_checked();
    weighed_checked();
    refusals_checked();
    return cli_on_check();
}
