// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_capsule_test.c: the check of the capsule of the compositor. A capsule across covers the pixels inside its
// radius whole, and a pixel at its edge by the share that its distance gives. Its round ends reach past its ends. A
// line of no length is a disc. A slant line goes from its top end to its bottom end, at the right or at the left.
//
// The vector row gives the pixels of the scalar row. The same capsule again marks no tile, and a capsule that moves
// marks its tiles. A radius below 0 records nothing, and a box with a side past 32767 pixels
// records nothing
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../cli/cli_check.h"

#define TEST_WIDTH 128u
#define TEST_HEIGHT 64u
#define TEST_ROW 37u
#define TEST_RED 0xffff0000u

static unsigned char s_block[1u << 20u];
static Compositor s_compositor;
static embed_u32 s_pixels[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_row[TEST_ROW];
static embed_u32 s_row_scalar[TEST_ROW];

// the pixel at x, y
static embed_u32 pixel(embed_u32 x, embed_u32 y)
{
    return s_pixels[(y * TEST_WIDTH) + x];
}

// The content layer recorded with the capsule from x0, y0 to x1, y1 with the radius `radius`, all in pixels, then
// composed. The answer of the record, and the tiles that the end of the record marked in `marked`
static int capsule_composed(float x0, float y0, float x1, float y1, float radius, embed_u32 *marked)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    // a place of the check is a few pixels, which 16.16 holds
    const int recorded =
        EMBED_CALL(compositor_compositor_record.capsule, CompositorCapsuleCfg, .compositor = &s_compositor,
                   .surface = 0u, .layer = COMPOSITOR_CONTENT, .x0 = (embed_i32)(x0 * 65536.0f),
                   .y0 = (embed_i32)(y0 * 65536.0f), .x1 = (embed_i32)(x1 * 65536.0f), .y1 = (embed_i32)(y1 * 65536.0f),
                   .radius = (embed_i32)(radius * 65536.0f), .color = TEST_RED);
    *marked = EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor,
                         .surface = 0u, .layer = COMPOSITOR_CONTENT);
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &raster);
    return recorded;
}

// the red of a pixel over the clear black of the surface
static embed_u32 red_of(embed_u32 value)
{
    return (value >> 16u) & 0xffu;
}

static void across_checked(void)
{
    embed_u32 marked = 0u;
    cli_check(capsule_composed(10.0f, 10.5f, 30.0f, 10.5f, 2.25f, &marked), "a capsule records");
    cli_check((pixel(20u, 10u) == TEST_RED) && (pixel(20u, 9u) == TEST_RED) && (pixel(20u, 11u) == TEST_RED),
              "the pixels inside the radius take the whole color");
    cli_check((red_of(pixel(20u, 12u)) >= 0xbeu) && (red_of(pixel(20u, 12u)) <= 0xc0u) &&
                  (red_of(pixel(20u, 13u)) == 0u),
              "a pixel at the edge takes the share of its distance, and a pixel past it takes none");
    cli_check((pixel(8u, 10u) == TEST_RED) && (red_of(pixel(7u, 10u)) != 0u) && (red_of(pixel(6u, 10u)) == 0u),
              "the round end reaches the radius past the end of the line");
    cli_check(capsule_composed(10.0f, 10.5f, 30.0f, 10.5f, 2.25f, &marked) && (marked == 0u),
              "the same capsule again marks no tile");
}

static void disc_checked(void)
{
    embed_u32 marked = 0u;
    cli_check(capsule_composed(80.5f, 40.5f, 80.5f, 40.5f, 3.0f, &marked) && (marked != 0u) &&
                  (pixel(80u, 40u) == TEST_RED) && (pixel(82u, 40u) == TEST_RED) &&
                  (red_of(pixel(83u, 40u)) >= 0x7fu) && (red_of(pixel(83u, 40u)) <= 0x80u) &&
                  (red_of(pixel(84u, 40u)) == 0u),
              "a line of no length is a disc, and a capsule that moves marks its tiles");
}

static void slant_checked(void)
{
    embed_u32 marked = 0u;
    (void)capsule_composed(60.5f, 10.5f, 40.5f, 30.5f, 1.0f, &marked);
    cli_check((pixel(60u, 10u) == TEST_RED) && (pixel(40u, 30u) == TEST_RED) && (pixel(50u, 20u) == TEST_RED) &&
                  (red_of(pixel(40u, 10u)) == 0u) && (red_of(pixel(60u, 30u)) == 0u),
              "a line down to the left goes from its top end at the right");
    (void)capsule_composed(40.5f, 10.5f, 60.5f, 30.5f, 1.0f, &marked);
    cli_check((pixel(40u, 10u) == TEST_RED) && (pixel(60u, 30u) == TEST_RED) && (red_of(pixel(60u, 10u)) == 0u),
              "a line down to the right goes from its top end at the left");
}

static void rows_checked(void)
{
    static const float s_ends[3][5] = {
        {1.25f, 3.5f, 30.75f, 9.0f, 2.5f}, {12.0f, 0.0f, 12.0f, 0.0f, 4.0f}, {33.0f, -6.0f, 2.0f, 7.25f, 0.75f}};
    int same = 1;
    for (embed_u32 at = 0u; at < 3u; at += 1u)
    {
        for (embed_u32 row = 0u; row < 8u; row += 1u)
        {
            const float y = (float)row + 0.5f;
            EMBED_CALL(compositor_capsule_table.row, CompositorCapsuleRowCfg, .pixels = s_row, .count = TEST_ROW,
                       .x = 0.5f, .y = y, .from_x = s_ends[at][0], .from_y = s_ends[at][1], .to_x = s_ends[at][2],
                       .to_y = s_ends[at][3], .radius = s_ends[at][4], .color = TEST_RED);
            EMBED_CALL(compositor_capsule_table.row_scalar, CompositorCapsuleRowCfg, .pixels = s_row_scalar,
                       .count = TEST_ROW, .x = 0.5f, .y = y, .from_x = s_ends[at][0], .from_y = s_ends[at][1],
                       .to_x = s_ends[at][2], .to_y = s_ends[at][3], .radius = s_ends[at][4], .color = TEST_RED);
            for (embed_u32 place = 0u; place < TEST_ROW; place += 1u)
            {
                same &= (s_row[place] == s_row_scalar[place]);
            }
        }
    }
    cli_check(same, "the vector row gives the pixels of the scalar row");
}

static void refusals_checked(void)
{
    embed_u32 marked = 0u;
    cli_check(!capsule_composed(10.0f, 10.0f, 20.0f, 10.0f, -1.0f, &marked) &&
                  !capsule_composed(10.0f, 10.0f, 32767.0f, 10.0f, 1.0f, &marked),
              "a radius below 0 or a place past 32767 pixels records nothing");
    cli_check(!capsule_composed(-20000.0f, 10.0f, 20000.0f, 10.0f, 1.0f, &marked) &&
                  !capsule_composed(10.0f, -20000.0f, 10.0f, 20000.0f, 1.0f, &marked),
              "a box with a side past 32767 pixels records nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const CompositorLimitsCfg limits = {256u, 192u, 64u, 4u, 32u, 64u, 2u, 64u, 64u};
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                         .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = 0xff000000u, .retained = 0u),
              "the compositor and its surface open");
    across_checked();
    disc_checked();
    slant_checked();
    rows_checked();
    refusals_checked();
    return cli_on_check();
}
