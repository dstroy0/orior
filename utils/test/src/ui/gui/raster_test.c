// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_test.c: the raster's check. A raster made is clear. A fill colors its rectangle and nothing about it, stops at
// the raster's sides and blends by its alpha. A mask blends by its coverage inside the clip. Two rectangles meet in
// their overlap, and a round fill leaves its corners short.
//
// A line colors its ends, and a dot has a soft edge. A stamp draws a dot to the same pixels as the dot itself
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/graphics/raster/raster.h"
#include "../../../../../includes/window/block.h"
#include "../cli/cli_check.h"

static void row_positioned(Raster *raster, const unsigned char *cover, unsigned int width, int left, int right, int y,
                           Color color);

// the red channel of a pixel
static unsigned int red_of(Color color)
{
    return (color >> 16u) & 0xffu;
}

// The stamps of a dot at each quarter place of its center, made for the largest radius. Each draws a dot of each
// radius to the same pixels as the dot drawn whole at that place, over a ground of mixed pixels
static void stamps_checked(void)
{
    const float radii[5] = {0.5f, 0.563f, 0.64f, 0.716f, 2.0f};
    Raster whole_dots;
    Raster stamped_dots;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &whole_dots, .width = 12u, .height = 12u) &&
                  EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &stamped_dots, .width = 12u, .height = 12u),
              "two rasters for the stamps are made");
    const unsigned long long bytes = (unsigned long long)whole_dots.width * whole_dots.height * EMBED_SIZEOF(Color);
    unsigned int same = 1u;
    for (unsigned int place = 0u; place < 16u; place += 1u)
    {
        RasterStampPixel pixels[81];
        // a quarter step is a small whole number over 4, which a float holds
        const float x = (float)(place % 4u) / 4.0f;
        const float y = (float)(place / 4u) / 4.0f;
        const unsigned int count = EMBED_CALL(raster_stamp_table.made, RasterStampCfg, .x_f32 = x, .y_f32 = y,
                                              .radius_f32 = 2.0f, .pixels_out = pixels, .capacity = 81u);
        same &= (count <= 81u) ? 1u : 0u;
        for (unsigned int radius = 0u; (radius < 5u) && (count <= 81u); radius += 1u)
        {
            for (unsigned int ground = 0u; ground < 2u; ground += 1u)
            {
                const Color under =
                    (ground == 0u) ? FORMATS_RGB(0x10u, 0x20u, 0x30u) : FORMATS_RGB(0x90u, 0x40u, 0xc0u);
                EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &whole_dots,
                           .rect = (Rect){0, 0, 12, 12}, .color = under);
                EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &stamped_dots,
                           .rect = (Rect){0, 0, 12, 12}, .color = under);
                const Color color = RGBA(0xe0u, 0x70u + (place * 8u), 0x18u, 0x40u + (radius * 40u));
                // the dot at 5, 6 and at the raster's corner, so that its stamp also crosses the raster's sides
                EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = &whole_dots, .x_f32 = 5.0f + x,
                           .y_f32 = 6.0f + y, .radius_f32 = radii[radius], .color = color);
                EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = &whole_dots, .x_f32 = 0.0f + x,
                           .y_f32 = 11.0f + y, .radius_f32 = radii[radius], .color = color);
                EMBED_CALL(raster_stamp_table.draw, RasterStampCfg, .raster = &stamped_dots, .color = color,
                           .column = 5, .row = 6, .radius_f32 = radii[radius], .pixels = pixels, .count = count);
                EMBED_CALL(raster_stamp_table.draw, RasterStampCfg, .raster = &stamped_dots, .color = color,
                           .column = 0, .row = 11, .radius_f32 = radii[radius], .pixels = pixels, .count = count);
                same &=
                    (memor.cmp(&(MemoriaCfg){.src = whole_dots.pixels, .other = stamped_dots.pixels, .bytes = bytes}) ==
                     0)
                        ? 1u
                        : 0u;
            }
        }
    }
    cli_check(same != 0u, "a stamp draws a dot of each radius to the same pixels as the dot drawn whole at its place");
    whole_dots.pixels = EMBED_NULL;
    stamped_dots.pixels = EMBED_NULL;
}

// a row of coverage stretched between two places: positioned one pixel to one byte, spread, squeezed and on fractions
static void rows_checked(void)
{
    const unsigned char row[2] = {255u, 0u};
    const unsigned char full[1] = {255u};
    const Color over = FORMATS_RGB(0xffu, 0xffu, 0xffu);
    const Color under = FORMATS_RGB(0u, 0u, 0u);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 8u, .height = 2u),
              "a raster for the rows is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 2},
               .color = under);
    row_positioned(&raster, row, 2u, 1 << 16, 3 << 16, 0, over);
    cli_check((raster.pixels[0] == under) && (raster.pixels[1] == over) && (raster.pixels[2] == under),
              "a row positioned one to one is its bytes");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 2},
               .color = under);
    row_positioned(&raster, row, 2u, 0, 4 << 16, 1, over);
    cli_check((raster.pixels[8] == over) && (raster.pixels[9] == over) && (raster.pixels[10] == under) &&
                  (raster.pixels[11] == under),
              "a row spread to twice its width takes two pixels a byte");
    cli_check(raster.pixels[0] == under, "and touches its own row alone");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 2},
               .color = under);
    row_positioned(&raster, row, 2u, 0, 1 << 16, 0, over);
    cli_check((red_of(raster.pixels[0]) >= 127u) && (red_of(raster.pixels[0]) <= 128u) && (raster.pixels[1] == under),
              "a row squeezed to one pixel is the mean of its bytes");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 2},
               .color = under);
    row_positioned(&raster, full, 1u, 1 << 15, (1 << 16) + (1 << 15), 0, over);
    cli_check((red_of(raster.pixels[0]) >= 127u) && (red_of(raster.pixels[0]) <= 128u) &&
                  (red_of(raster.pixels[1]) >= 127u) && (red_of(raster.pixels[1]) <= 128u) &&
                  (raster.pixels[2] == under),
              "a pixel a row's end falls in takes its share");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 2},
               .color = under);
    row_positioned(&raster, full, 1u, -(4 << 16), 20 << 16, 0, over);
    cli_check((raster.pixels[0] == over) && (raster.pixels[7] == over), "a row is clipped to the raster's sides");
    row_positioned(&raster, full, 1u, 0, 8 << 16, 5, over);
    row_positioned(&raster, full, 1u, 0, 8 << 16, -1, over);
    row_positioned(&raster, full, 1u, 5 << 16, 5 << 16, 1, over);
    cli_check(raster.pixels[13] == under, "a row off the raster or of no width positions nothing");
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
}

// a picture with its own alpha: masks over it save it straight, and it goes down by its alpha and an opacity
static void pictures_checked(void)
{
    const Color under = FORMATS_RGB(0u, 0u, 0u);
    Raster raster;
    Raster picture;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &picture, .width = 2u, .height = 1u,
                         .part = BLOCK_FRAMES, .segment = 1u),
              "a picture is made clear");
    unsigned char solid[2] = {255u, 255u};
    const RasterMask both = {2u, 1u, 0, 0, solid};
    EMBED_CALL(raster_xy.stenciled_over, RasterXYCfg, .picture = &picture, .mask_bits = &both, .x = 0, .y = 0,
               .color = RGBA(0x80u, 0u, 0u, 0x80u));
    cli_check(picture.pixels[0] == RGBA(0x80u, 0u, 0u, 0x80u), "a mask over clear is its color straight");
    unsigned char whole[1] = {255u};
    const RasterMask one = {1u, 1u, 0, 0, whole};
    EMBED_CALL(raster_xy.stenciled_over, RasterXYCfg, .picture = &picture, .mask_bits = &one, .x = 1, .y = 0,
               .color = FORMATS_RGB(0u, 0u, 0xffu));
    cli_check(picture.pixels[1] == FORMATS_RGB(0u, 0u, 0xffu), "an opaque mask takes the pixel whole");
    EMBED_CALL(raster_xy.stenciled_over, RasterXYCfg, .picture = &picture, .mask_bits = &one, .x = 5, .y = 0,
               .color = FORMATS_RGB(0u, 0u, 0xffu));
    cli_check(picture.pixels[0] == RGBA(0x80u, 0u, 0u, 0x80u), "a mask off the picture positions nothing");
    EMBED_CALL(raster_xy.stenciled_over, RasterXYCfg, .picture = &picture, .mask_bits = &one, .x = 0, .y = 0,
               .color = RGBA(0u, 0xffu, 0u, 0x80u));
    cli_check((ALPHA_OF(picture.pixels[0]) >= 0xbfu) && (ALPHA_OF(picture.pixels[0]) <= 0xc1u) &&
                  (GREEN_OF(picture.pixels[0]) > RED_OF(picture.pixels[0])),
              "a mask over part of an alpha adds to the alpha and leads the color");
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 4u, .height = 1u),
              "a raster for the picture is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 4, 1},
               .color = under);
    EMBED_CALL(raster_x.picture_layout, RasterXCfg, .raster = &raster, .picture_read = &picture, .x = 1, .y = 0,
               .opacity = 255u);
    cli_check((raster.pixels[0] == under) && (raster.pixels[2] == FORMATS_RGB(0u, 0u, 0xffu)) &&
                  (raster.pixels[3] == under),
              "a picture is positioned at its place, an opaque pixel whole");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 4, 1},
               .color = under);
    EMBED_CALL(raster_x.picture_layout, RasterXCfg, .raster = &raster, .picture_read = &picture, .x = 1, .y = 0,
               .opacity = 128u);
    cli_check((BLUE_OF(raster.pixels[2]) >= 127u) && (BLUE_OF(raster.pixels[2]) <= 129u),
              "an opacity takes its share of it");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 4, 1},
               .color = under);
    EMBED_CALL(raster_x.picture_layout, RasterXCfg, .raster = &raster, .picture_read = &picture, .x = 3, .y = 0,
               .opacity = 255u);
    cli_check((raster.pixels[3] != under) && (raster.pixels[0] == under), "a picture is clipped to the raster");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 4, 1},
               .color = under);
    EMBED_CALL(raster_x.picture_layout, RasterXCfg, .raster = &raster, .picture_read = &picture, .x = -9, .y = 0,
               .opacity = 255u);
    cli_check(raster.pixels[0] == under, "and one off it positions nothing");
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    picture.pixels = EMBED_NULL;
    picture.width = 0u;
    picture.height = 0u;
}

// a row stretched to coverage and that coverage put down, as the code makes and blits a stage of a movement
static void row_positioned(Raster *raster, const unsigned char *cover, unsigned int width, int left, int right, int y,
                           Color color)
{
    static unsigned char s_out[256];
    int x = 0;
    const unsigned int count =
        EMBED_CALL(frame_buffer_raster_width.row_cover, RasterWidthCfg, .cover = cover, .width = width, .left = left,
                   .right = right, .raster_width = raster->width, .out = s_out, .x_pointer = &x);
    EMBED_CALL(raster_xy_color_count.span_layout, RasterXYColorCountCfg, .raster = raster, .x = x, .y = y,
               .cover = s_out, .count = count, .color = color);
}

// A source of 3 by 2 scaled into a target of 11 by 7 has a factor of 3. It has a band of 1 on each side, and a band of
// 1 below with none above. Then a source wider than the target scales nothing
static void scaled_checked(void)
{
    static const Color s_source[6] = {1u, 2u, 3u, 4u, 5u, 6u};
    static Color s_target[11u * 7u];
    const Raster source = {3u, 2u, (Color *)s_source, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    Raster target = {11u, 7u, s_target, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const Color clear = FORMATS_RGB(9u, 9u, 9u);
    const unsigned int factor =
        EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = &target, .source = &source, .clear = clear);
    cli_check((factor == 3u) && (s_target[0] == clear) && (s_target[1] == 1u) && (s_target[(2u * 11u) + 3u] == 1u) &&
                  (s_target[(2u * 11u) + 4u] == 2u) && (s_target[(3u * 11u) + 9u] == 6u) &&
                  (s_target[(5u * 11u) + 9u] == 6u) && (s_target[(4u * 11u) + 10u] == clear) &&
                  (s_target[(6u * 11u) + 5u] == clear),
              "a raster scales by the largest whole factor, at the middle, with clear bands round it");
    for (unsigned int at = 0u; at < (11u * 7u); at += 1u)
    {
        s_target[at] = 0u;
    }
    const Rect part = {2, 1, 5, 5};
    Rect written = {0, 0, 0, 0};
    cli_check((EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = &target, .source = &source, .clear = clear,
                          .part = &part, .written_out = &written) == 3u) &&
                  (written.x == 7) && (written.y == 3) && (written.width == 3) && (written.height == 3) &&
                  (s_target[(3u * 11u) + 7u] == 6u) && (s_target[(5u * 11u) + 9u] == 6u) &&
                  (s_target[(3u * 11u) + 6u] == 0u) && (s_target[(2u * 11u) + 7u] == 0u) && (s_target[0] == 0u),
              "a part of a raster scales alone, cut to the source, and gives the rectangle that it wrote");
    target.width = 2u;
    s_target[0] = 0u;
    cli_check((EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = &target, .source = &source, .clear = clear) ==
               0u) &&
                  (s_target[0] == 0u),
              "a source larger than the target scales nothing and writes nothing");
}

// A source of 2 by 1, black and white, stretched to 4 by 1. The middles of the target read -0.25, 0.25, 0.75 and 1.25
static void stretched_checked(void)
{
    static const Color s_source[2] = {0xff000000u, 0xffffffffu};
    static Color s_target[4];
    const Raster source = {2u, 1u, (Color *)s_source, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    Raster target = {4u, 1u, s_target, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    cli_check((EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                          .from_width = 2 * 65536, .from_height = 65536, .place = {0, 0, 4, 1}, .linear = 1u) == 1u) &&
                  (s_target[0] == 0xff000000u) && (s_target[1] == 0xff404040u) && (s_target[2] == 0xffbfbfbfu) &&
                  (s_target[3] == 0xffffffffu),
              "a blended stretch reads the middle of each pixel and keeps the edges");
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 2 * 65536, .from_height = 65536, .place = {0, 0, 4, 1});
    cli_check((s_target[1] == 0xff000000u) && (s_target[2] == 0xffffffffu), "a stretch by points takes whole pixels");
    s_target[0] = 7u;
    s_target[3] = 7u;
    const Rect part = {1, 0, 2, 1};
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source, .from_x = 65536,
                     .from_width = 65536, .from_height = 65536, .place = {0, 0, 4, 1}, .part = &part);
    cli_check((s_target[0] == 7u) && (s_target[1] == 0xffffffffu) && (s_target[2] == 0xffffffffu) &&
                  (s_target[3] == 7u),
              "a part changes its own pixels alone");
    cli_check(EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                         .from_width = 65536, .from_height = 65536, .place = {1, 0, 4, 1}) == 0u,
              "a place past the target is refused");
    cli_check((EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                          .from_height = 65536, .place = {0, 0, 4, 1}) == 0u) &&
                  (EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                              .from_width = 65536, .from_height = 65536, .place = {0, 0, 4, 0}) == 0u) &&
                  (s_target[0] == 7u) && (s_target[3] == 7u),
              "a stretch with no size is refused and writes nothing");
}

// A target of 3 by 1 over a source of 2 by 1 has the middle of its second pixel at the place 1 exactly. That place is
// the start of the second pixel of the source, and half way between the middles of the two
static void stretched_middles_checked(void)
{
    static const Color s_source[2] = {0xff000000u, 0xffffffffu};
    static Color s_target[3];
    const Raster source = {2u, 1u, (Color *)s_source, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    Raster target = {3u, 1u, s_target, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 2 * 65536, .from_height = 65536, .place = {0, 0, 3, 1});
    cli_check((s_target[0] == 0xff000000u) && (s_target[1] == 0xffffffffu) && (s_target[2] == 0xffffffffu),
              "a place at the start of a pixel takes that pixel");
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 2 * 65536, .from_height = 65536, .place = {0, 0, 3, 1}, .linear = 1u);
    cli_check(s_target[1] == 0xff808080u, "a place half way between two pixels blends half of each");
}

// A source of 2 by 2 goes down in the same way as it goes across. At its own size it goes over pixel for pixel, and a
// rectangle that starts past an edge takes the pixels of the edge. The clip of the target stops each write outside it
static void stretched_rows_checked(void)
{
    static const Color s_source[4] = {0x10203040u, 0x50607080u, 0x90a0b0c0u, 0xd0e0f000u};
    static Color s_target[4u * 4u];
    const Raster source = {2u, 2u, (Color *)s_source, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    Raster target = {4u, 4u, s_target, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 2 * 65536, .from_height = 2 * 65536, .place = {1, 1, 2, 2}, .linear = 1u);
    cli_check((s_target[5] == s_source[0]) && (s_target[6] == s_source[1]) && (s_target[9] == s_source[2]) &&
                  (s_target[10] == s_source[3]) && (s_target[4] == 0u) && (s_target[7] == 0u) && (s_target[1] == 0u) &&
                  (s_target[13] == 0u),
              "a stretch to the same size copies each pixel");
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source, .from_x = -65536,
                     .from_y = 65536, .from_width = 2 * 65536, .from_height = 2 * 65536, .place = {1, 1, 2, 2});
    cli_check((s_target[5] == s_source[2]) && (s_target[6] == s_source[2]) && (s_target[9] == s_source[2]) &&
                  (s_target[10] == s_source[2]),
              "a place past an edge takes the pixel of the edge");
    // the middles of the rows read -0.25, 0.25, 0.75 and 1.25, and each channel blends by itself
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 65536, .from_height = 2 * 65536, .place = {0, 0, 1, 4}, .linear = 1u);
    cli_check((s_target[0] == 0x10203040u) && (s_target[4] == 0x30405060u) && (s_target[8] == 0x708090a0u) &&
                  (s_target[12] == 0x90a0b0c0u),
              "a blended stretch goes down as it goes across, each channel alone");
    target.clip = (Rect){2, 0, 1, 1};
    s_target[1] = 7u;
    s_target[3] = 7u;
    s_target[6] = 7u;
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                     .from_width = 2 * 65536, .from_height = 2 * 65536, .place = {0, 0, 4, 4});
    cli_check((s_target[2] == s_source[1]) && (s_target[1] == 7u) && (s_target[3] == 7u) && (s_target[6] == 7u),
              "the clip of the target stops each write outside it");
    const Rect apart = {3, 3, 1, 1};
    s_target[15] = 7u;
    cli_check(
        (EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                    .from_width = 2 * 65536, .from_height = 2 * 65536, .place = {0, 0, 4, 4}, .part = &apart) == 1u) &&
            (s_target[15] == 7u),
        "a part outside the clip changes nothing");
    target.pixels = EMBED_NULL;
    cli_check(EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &target, .source = &source,
                         .from_width = 65536, .from_height = 65536, .place = {0, 0, 1, 1}) == 0u,
              "a stretch into a raster with no pixels is refused");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    scaled_checked();
    stretched_checked();
    stretched_middles_checked();
    stretched_rows_checked();
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 8u, .height = 4u),
              "a raster of eight by four is made");
    cli_check((raster.width == 8u) && (raster.height == 4u), "a raster made retains its size");
    cli_check((raster.pixels[0] == 0u) && (raster.pixels[31] == 0u), "a raster made is clear");

    const Color text_color = FORMATS_RGB(0x10u, 0x20u, 0x30u);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){2, 1, 3, 2},
               .color = text_color);
    cli_check(raster.pixels[(1u * 8u) + 2u] == 0xff102030u, "a fill colors its top left pixel, opaque");
    cli_check(raster.pixels[(2u * 8u) + 4u] == 0xff102030u, "a fill colors its bottom right pixel");
    cli_check((raster.pixels[(1u * 8u) + 1u] == 0u) && (raster.pixels[(1u * 8u) + 5u] == 0u) &&
                  (raster.pixels[2u] == 0u) && (raster.pixels[(3u * 8u) + 2u] == 0u),
              "a fill leaves the pixels about its rectangle");

    const Color black = FORMATS_RGB(0u, 0u, 0u);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){-2, -2, 100, 100},
               .color = black);
    cli_check((raster.pixels[0] == 0xff000000u) && (raster.pixels[31] == 0xff000000u),
              "a fill past the raster's edges is clipped to the raster");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 8, 4},
               .color = RGBA(0xffu, 0xffu, 0xffu, 0x80u));
    cli_check(red_of(raster.pixels[0]) == 0x80u, "a half-clear white over black is mid gray");

    // Every blend is exact: each channel is the color's share of 255 over the ground's rest, rounded. That holds over
    // every ground value, color value and share, with different values in the three channels at once
    unsigned long long wrong = 0ULL;
    for (unsigned int under = 0u; under < 256u; under += 1u)
    {
        for (unsigned int over = 0u; over < 256u; over += 1u)
        {
            for (unsigned int share = 0u; share < 256u; share += 1u)
            {
                const unsigned int background_red = under;
                const unsigned int background_green = 255u - under;
                const unsigned int background_blue = (under * 7u) & 255u;
                const unsigned int color_red = over;
                const unsigned int color_green = (over * 3u) & 255u;
                const unsigned int color_blue = 255u - over;
                raster.pixels[0] = FORMATS_RGB(background_red, background_green, background_blue);
                EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1, 1},
                           .color = RGBA(color_red, color_green, color_blue, share));
                const Color required =
                    FORMATS_RGB(((color_red * share) + (background_red * (255u - share)) + 127u) / 255u,
                                ((color_green * share) + (background_green * (255u - share)) + 127u) / 255u,
                                ((color_blue * share) + (background_blue * (255u - share)) + 127u) / 255u);
                wrong += (raster.pixels[0] != required) ? 1ULL : 0ULL;
            }
        }
    }
    cli_check(wrong == 0ULL, "every blend of every channel value by every share is the exact share of 255");

    unsigned char cover[4] = {255u, 0u, 128u, 64u};
    const RasterMask mask = {2u, 2u, 0, 0, cover};
    const Color white = FORMATS_RGB(0xffu, 0xffu, 0xffu);
    const Rect whole = {0, 0, 8, 4};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = &raster, .mask_bits = &mask, .x = 3, .y = 1,
               .color = white, .clip = whole);
    cli_check(raster.pixels[(1u * 8u) + 3u] == 0xffffffffu, "a pixel a mask covers whole takes the color whole");
    cli_check(raster.pixels[(1u * 8u) + 4u] == 0xff000000u, "a pixel a mask leaves bare retains its ground");
    cli_check(red_of(raster.pixels[(2u * 8u) + 3u]) == 0x80u, "a pixel a mask covers by half takes half the color");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = &raster, .mask_bits = &mask, .x = 3, .y = 1,
               .color = white, .clip = (Rect){4, 0, 4, 4});
    cli_check(raster.pixels[(1u * 8u) + 3u] == 0xff000000u, "a mask draws nothing outside the clip");
    cli_check(raster.pixels[(1u * 8u) + 4u] == 0xff000000u, "a mask's bare pixel inside the clip stays bare");
    EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = &raster, .mask_bits = &mask, .x = -1, .y = -1,
               .color = white, .clip = whole);
    cli_check(red_of(raster.pixels[0]) == 0x40u, "a mask partly off the raster draws the pixel of it that is on");

    Rect met = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole, .other = (Rect){5, 2, 10, 10});
    cli_check((met.x == 5) && (met.y == 2) && (met.width == 3) && (met.height == 2),
              "two rectangles meet in their overlap");
    met = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = (Rect){0, 0, 2, 2}, .other = (Rect){5, 5, 1, 1});
    cli_check(EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = met), "rectangles apart meet in none");
    cli_check(EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = whole, .x = 7, .y = 3) &&
                  !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = whole, .x = 8, .y = 3),
              "a rectangle holds its last pixel, not the one after");

    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = &raster, .rect = whole, .radius = 2u,
               .color = white);
    cli_check(raster.pixels[0] != 0xffffffffu, "a rounded fill leaves its corner pixel short of the color");
    cli_check(raster.pixels[0] != 0xff000000u, "a rounded fill covers its corner pixel in part");
    cli_check(raster.pixels[(1u * 8u) + 3u] == 0xffffffffu, "a rounded fill colors its middle whole");
    cli_check(raster.pixels[3u] == 0xffffffffu, "a rounded fill colors its top edge between the corners whole");
    cli_check((raster.pixels[(3u * 8u) + 0u] != 0xffffffffu) && (raster.pixels[(3u * 8u) + 7u] != 0xffffffffu),
              "a rounded fill leaves its bottom corner pixels short of the color");
    cli_check(raster.pixels[(3u * 8u) + 0u] == raster.pixels[0],
              "a rounded fill covers its bottom corner as it covers its top");

    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = white);
    const Under plain = {EMBED_NULL, black};
    EMBED_CALL(raster_rect_radius_background.corners_cut, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .rect = whole, .radius = 2u, .background_fill = plain);
    cli_check(red_of(raster.pixels[0]) < red_of(raster.pixels[1u]),
              "a corner cut takes more ground at the corner pixel than beside it");
    cli_check(raster.pixels[(1u * 8u) + 3u] == 0xffffffffu, "a corner cut leaves the middle");
    cli_check((raster.pixels[1u] != 0xffffffffu) && (raster.pixels[1u] != 0xff000000u),
              "a corner cut blends along the arc");

    // a corner cut to a ground raster takes that raster's pixel, with a color over it where the call has one
    Raster under;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &under, .width = 8u, .height = 4u,
                         .part = BLOCK_FRAMES, .segment = 1u),
              "a ground raster is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &under, .rect = whole,
               .color = FORMATS_RGB(0x00u, 0x80u, 0x00u));
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = white);
    EMBED_CALL(raster_rect_radius_background.corners_cut, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .rect = whole, .radius = 3u, .background_fill = (Under){&under, 0u});
    cli_check((red_of(raster.pixels[0]) < 0x40u) && (((raster.pixels[0] >> 8u) & 0xffu) > 0x40u),
              "a corner cut to a ground raster positions its pixel bare");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = white);
    EMBED_CALL(raster_rect_radius_background.corners_cut, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .rect = whole, .radius = 3u, .background_fill = (Under){&under, RGBA(0xffu, 0x00u, 0x00u, 0x80u)});
    cli_check((red_of(raster.pixels[0]) > 0x40u) && (((raster.pixels[0] >> 8u) & 0xffu) > 0x20u),
              "a color over the ground raster is blended into the corner");
    under.pixels = EMBED_NULL;
    under.width = 0u;
    under.height = 0u;

    // the grain: a tile of alphas positioned from the raster's top left, repeated, inside the corners
    const unsigned char grain[4] = {0u, 255u, 0u, 0u};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_rect_radius.grain, RasterRectRadiusCfg, .raster = &raster, .rect = whole, .radius = 0u,
               .alpha = grain, .tile = 2u, .color = FORMATS_RGB(0xffu, 0xffu, 0xffu));
    cli_check((raster.pixels[1u] == 0xffffffffu) && (raster.pixels[0] == 0xff000000u) &&
                  (raster.pixels[3u] == 0xffffffffu) && (raster.pixels[(1u * 8u) + 1u] == 0xff000000u),
              "the grain positions its tile's alphas over the raster, repeated");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_rect_radius.grain, RasterRectRadiusCfg, .raster = &raster, .rect = whole, .radius = 3u,
               .alpha = grain, .tile = 2u, .color = FORMATS_RGB(0xffu, 0xffu, 0xffu));
    cli_check(red_of(raster.pixels[1u]) < 0xffu, "the grain is short at a rounded corner");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 40u, .height = 30u),
              "a raster of forty by thirty is made for a notch");
    const Rect big = {0, 0, 40, 30};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = big, .color = white);
    EMBED_CALL(raster_radius_background.notch, RasterRadiusBackgroundCfg, .raster = &raster, .work = big,
               .notch = (Rect){10, 0, 20, 12}, .radius = 4u, .background_fill = plain);
    cli_check(raster.pixels[(5u * 40u) + 20u] == 0xff000000u, "a notch at the top is cut to the ground");
    cli_check(raster.pixels[(5u * 40u) + 5u] == 0xffffffffu, "the work beside the notch is");
    cli_check(raster.pixels[(20u * 40u) + 20u] == 0xffffffffu, "the work below the notch is");
    cli_check(red_of(raster.pixels[(11u * 40u) + 10u]) > 0x80u,
              "the turn into the notch's corner inside the work is filleted, the work's color left at the corner");
    cli_check(red_of(raster.pixels[(0u * 40u) + 9u]) < 0x80u,
              "the turn at the work's edge beside the notch is cut round");
    cli_check(raster.pixels[(8u * 40u) + 20u] == 0xff000000u, "the notch's middle is the ground whole");
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 8u, .height = 4u),
              "the small raster is made again");

    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &raster, .x0 = 0, .y0 = 3, .x1 = 7, .y1 = 3,
               .color = text_color);
    cli_check((raster.pixels[(3u * 8u) + 0u] == 0xff102030u) && (raster.pixels[(3u * 8u) + 7u] == 0xff102030u),
              "a line colors both its ends");
    cli_check(raster.pixels[(2u * 8u) + 3u] == 0xff000000u, "a line colors nothing off its path");
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &raster, .x0 = 0, .y0 = 0, .x1 = 3, .y1 = 3,
               .color = text_color);
    cli_check(raster.pixels[(2u * 8u) + 2u] == 0xff102030u, "a diagonal colors the pixels it crosses");

    const unsigned char stencil_cover[32] = {0u, 255u, 128u, 0u};
    const RasterMask stencil = {8u, 4u, 0, 0, (unsigned char *)stencil_cover};
    EMBED_CALL(raster_xy_color.stencil, RasterXYColorCfg, .raster = &raster, .mask_bits = &stencil,
               .color = FORMATS_RGB(0x10u, 0x20u, 0x30u));
    cli_check((raster.pixels[0] == 0x00102030u) && (raster.pixels[1u] == 0xff102030u) &&
                  (raster.pixels[2u] == 0x80102030u),
              "a stencil positions the color with the mask's cover as each pixel's alpha");

    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = &raster, .x_f32 = 4.0f, .y_f32 = 2.0f,
               .radius_f32 = 1.5f, .color = white);
    cli_check(red_of(raster.pixels[(2u * 8u) + 4u]) >= 254u, "a dot's middle takes the whole color, within the dither");
    cli_check((red_of(raster.pixels[(1u * 8u) + 2u]) > 80u) && (red_of(raster.pixels[(1u * 8u) + 2u]) < 140u),
              "a pixel on the dot's edge takes its share of the color");
    cli_check((raster.pixels[0] == 0xff000000u) && (raster.pixels[(2u * 8u) + 7u] == 0xff000000u),
              "a pixel a pixel out of the dot retains its ground");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = &raster, .x_f32 = 4.0f, .y_f32 = 2.0f,
               .radius_f32 = 1.5f, .color = RGBA(0xffu, 0xffu, 0xffu, 0x80u));
    cli_check((red_of(raster.pixels[(2u * 8u) + 4u]) > 120u) && (red_of(raster.pixels[(2u * 8u) + 4u]) < 136u),
              "a dot's ink is its color's alpha");
    EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = &raster, .x_f32 = -3.0f, .y_f32 = 20.0f,
               .radius_f32 = 1.0f, .color = white);
    cli_check(raster.pixels[0] == 0xff000000u, "a dot off the raster draws nothing");

    // Lanes put down: a pixel whose rest is 0 takes the ink whole, and one whose rest is 255 saves its ground. One
    // between takes its share, and nothing goes down outside the clip
    const unsigned int lanes_red_blue[4] = {(0x10u << 16u) * 255u + 0x30u * 255u + 0x00800080u, 0x00800080u,
                                            (0x10u << 16u) * 128u + 0x30u * 128u + 0x00800080u, 0x00800080u};
    const unsigned int lanes_green[4] = {0x20u * 255u + 0x80u, 0x80u, 0x20u * 128u + 0x80u, 0x80u};
    const unsigned int lanes_remainder[4] = {0u, 255u, 127u, 255u};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_width_x.lanes_layout, RasterWidthXCfg, .raster = &raster, .red_blue = lanes_red_blue,
               .green = lanes_green, .rest = lanes_remainder, .width = 2u, .height = 2u, .x = 1, .y = 1, .clip = whole);
    cli_check(raster.pixels[(1u * 8u) + 1u] == 0xff102030u, "a lane of no rest positions the ink whole");
    cli_check(raster.pixels[(1u * 8u) + 2u] == 0xff000000u, "a lane of all rest retains the ground");
    cli_check(red_of(raster.pixels[(2u * 8u) + 1u]) == 0x08u, "a lane of half rest takes half the ink");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_width_x.lanes_layout, RasterWidthXCfg, .raster = &raster, .red_blue = lanes_red_blue,
               .green = lanes_green, .rest = lanes_remainder, .width = 2u, .height = 2u, .x = 1, .y = 1,
               .clip = (Rect){2, 0, 6, 4});
    cli_check((raster.pixels[(1u * 8u) + 1u] == 0xff000000u) && (raster.pixels[(1u * 8u) + 2u] == 0xff000000u),
              "lanes position nothing outside the clip");

    // a ground with a grain: the tint over the ground's color, and white over that by the grain's tile
    cli_check(EMBED_CALL(raster_color.over, RasterCfg, .background_color = black,
                         .color = RGBA(0xffu, 0xffu, 0xffu, 0x80u)) == 0xff808080u,
              "a half-clear white over black is mid gray");
    const unsigned char grained[4] = {0u, 255u, 0u, 0u};
    const Under table = {EMBED_NULL, RGBA(0xffu, 0x00u, 0x00u, 0x80u), grained, 2u,
                         black,      FORMATS_RGB(0xffu, 0xffu, 0xffu)};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = black);
    EMBED_CALL(raster_rect_radius_background.corners_cut, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .rect = whole, .radius = 3u, .background_fill = table);
    cli_check((red_of(raster.pixels[0]) > 0x70u) && (red_of(raster.pixels[0]) < 0x90u) &&
                  (((raster.pixels[0] >> 8u) & 0xffu) < 0x10u),
              "a corner cut to a grained table positions the tint over the table's color where the grain is 0");
    cli_check((raster.pixels[1u] != 0xff000000u) && (red_of(raster.pixels[1u]) == ((raster.pixels[1u] >> 8u) & 0xffu)),
              "and the grain's white where its tile gives it");

    // a pane on the table: its tint inside the arcs, the table's outside, and the ink thicker between
    const Under plain_table = {EMBED_NULL, RGBA(0x00u, 0x00u, 0xffu, 0x40u), EMBED_NULL, 0u, black};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = white);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .background_fill = plain_table, .rect = whole, .radius = 2u, .inner = RGBA(0x00u, 0x00u, 0xffu, 0xc0u),
               .corners_only = 0);
    cli_check((raster.pixels[(1u * 8u) + 3u] & 0xffu) == 0xc0u,
              "a pane's middle is the ink at the pane's alpha over the table's color");
    cli_check((raster.pixels[0] & 0xffu) < 0x90u, "a pane's corner pixel lies between the table's tint and the pane's");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole, .color = white);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = &raster,
               .background_fill = plain_table, .rect = whole, .radius = 2u, .inner = RGBA(0x00u, 0x00u, 0xffu, 0xc0u),
               .corners_only = 1);
    cli_check(raster.pixels[(1u * 8u) + 3u] == 0xffffffffu, "a pane's corners alone leave its middle");
    cli_check((raster.pixels[0] & 0xffu) < 0x90u, "and position its corner pixel");

    // the fillets of a notch: the squares of its corners inside the work
    Rect fillets[4];
    cli_check(EMBED_CALL(raster_radius.notch_fillets, RasterRadiusCfg, .work = (Rect){0, 0, 40, 30},
                         .notch = (Rect){10, 0, 20, 12}, .radius = 4u, .squares = fillets) == 2u,
              "a notch at the top has two fillets");
    cli_check((fillets[0].x == 10) && (fillets[0].y == 8) && (fillets[0].width == 4) && (fillets[1].x == 26) &&
                  (fillets[1].y == 8),
              "each the radius's square inside the hole at its corner");
    cli_check(EMBED_CALL(raster_radius.notch_fillets, RasterRadiusCfg, .work = (Rect){0, 0, 40, 30},
                         .notch = (Rect){10, 10, 20, 12}, .radius = 4u, .squares = fillets) == 4u,
              "a hole inside the work has four");
    cli_check(EMBED_CALL(raster_radius.notch_fillets, RasterRadiusCfg, .work = (Rect){0, 0, 40, 30},
                         .notch = (Rect){50, 0, 20, 12}, .radius = 4u, .squares = fillets) == 0u,
              "a notch off the work has none");
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;

    // the work's outline: its lines along each edge, bent round its corners to the table, and round a hole
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 40u, .height = 30u),
              "a raster of forty by thirty is made for the outline");
    const Rect work = {2, 2, 36, 26};
    const Rect inside = {3, 4, 33, 23};
    const Color top = FORMATS_RGB(0x10u, 0xe0u, 0xa0u);
    const Color side = FORMATS_RGB(0x40u, 0x60u, 0xa0u);
    const RasterOutline lines = {top, side, side, RGBA(0x10u, 0xe0u, 0xa0u, 0x80u), 2, 2, 1, 1};
    const Under dark = {EMBED_NULL, 0u, EMBED_NULL, 0u, black};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 40, 30},
               .color = white);
    EMBED_CALL(raster_radius_work.outline, RasterRadiusWorkCfg, .raster = &raster, .work = work, .inside = inside,
               .radius = 4u, .lines = &lines, .holes = EMBED_NULL, .count = 0u, .table = plain, .clear = dark);
    cli_check((raster.pixels[(2u * 40u) + 20u] == top) && (raster.pixels[(3u * 40u) + 20u] == top),
              "the head's line is two pixels of the signal");
    cli_check(raster.pixels[(4u * 40u) + 20u] == 0xffffffffu, "the work's inside is under the head's line");
    cli_check((raster.pixels[(27u * 40u) + 20u] == side) && (raster.pixels[(26u * 40u) + 20u] == 0xffffffffu),
              "the foot's line is one pixel of the darkened link");
    cli_check((raster.pixels[(15u * 40u) + 36u] == side) && (raster.pixels[(15u * 40u) + 37u] == side),
              "the right's line is two pixels of it");
    cli_check((raster.pixels[(15u * 40u) + 2u] != 0xffffffffu) && (raster.pixels[(15u * 40u) + 2u] != top),
              "the left's line is the signal at a share over the ground");
    cli_check(raster.pixels[(2u * 40u) + 2u] == 0xff000000u, "the work's corner pixel is the table");
    cli_check(raster.pixels[(15u * 40u) + 20u] == 0xffffffffu, "the work's middle is");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 40, 30},
               .color = white);
    const Rect notch = {12, 2, 16, 10};
    EMBED_CALL(raster_radius_work.outline, RasterRadiusWorkCfg, .raster = &raster, .work = work, .inside = inside,
               .radius = 4u, .lines = &lines, .holes = &notch, .count = 1u, .table = plain, .clear = dark);
    cli_check(raster.pixels[(5u * 40u) + 20u] == 0xffffffffu, "a hole's middle is left to the base");
    cli_check(red_of(raster.pixels[(11u * 40u) + 12u]) < 0x20u, "inside a fillet's arc the hole is the table");
    cli_check(raster.pixels[(2u * 40u) + 7u] == top, "the head's line runs up to the hole's turn");
    cli_check((raster.pixels[(7u * 40u) + 11u] == top) && (raster.pixels[(7u * 40u) + 10u] == top),
              "the hole's side inside the work carries the head's line down");
    cli_check((raster.pixels[(12u * 40u) + 20u] == top) && (raster.pixels[(13u * 40u) + 20u] == top),
              "and its foot carries it across");
    cli_check(raster.pixels[(20u * 40u) + 20u] == 0xffffffffu, "the work below the hole is");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    cli_check(raster.pixels == EMBED_NULL, "a raster given back holds no pixels");
    rows_checked();
    stamps_checked();
    pictures_checked();
    // the arcs read from their tables are the distance from each pixel's middle to the arc, at every reach a frame uses
    int arcs_right = 1;
    for (unsigned int reach = 0u; reach <= 36u; reach += 1u)
    {
        for (unsigned int down = 0u; down <= reach + 1u; down += 1u)
        {
            for (unsigned int across = 0u; across <= reach + 1u; across += 1u)
            {
                const float inside = (float)reach + 0.5f - arith_hypot_f32((float)across + 0.5f, (float)down + 0.5f);
                const float saved = (inside < 0.0f) ? 0.0f : ((inside > 1.0f) ? 1.0f : inside);
                const unsigned int required = (unsigned int)((255.0f * saved) + 0.5f);
                arcs_right = arcs_right && (EMBED_CALL(raster_reach.arc_cover, RasterReachCfg, .reach = reach,
                                                       .across = across, .down = down) == required);
            }
        }
    }
    cli_check(arcs_right, "an arc's table holds each pixel's share inside it, at every reach");
    cli_check((EMBED_CALL(raster_reach.arc_cover, RasterReachCfg, .reach = 7u, .across = 0u, .down = 0u) == 255u) &&
                  (EMBED_CALL(raster_reach.arc_cover, RasterReachCfg, .reach = 7u, .across = 7u, .down = 7u) == 0u),
              "a pixel by the center is whole inside and one past the arc is out");
    cli_check(EMBED_CALL(raster_reach.arc_cover, RasterReachCfg, .reach = 90u, .across = 0u, .down = 0u) == 255u,
              "a reach past the tables is worked out");
    cli_check(EMBED_CALL(window_block_size.raster_bytes, BlockSizeCfg) != 0ULL,
              "a raster's bytes are a segment's capacity once the block has pages");
    mmgr_ring *const positioned = EMBED_CALL(block_part.ring, BlockPartCfg, .part = BLOCK_BACKGROUND, .bytes = 4096ULL);
    cli_check((positioned != EMBED_NULL) &&
                  (EMBED_CALL(block_part.ring_read, BlockPartCfg, .part = BLOCK_BACKGROUND) == positioned),
              "a part's ring read as it is is the ring positioned over the part");
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
