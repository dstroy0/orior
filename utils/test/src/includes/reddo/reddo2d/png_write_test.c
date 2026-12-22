// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write_test.c: the check of the write of a PNG file. A raster of many colors and alphas goes through the write,
// then through the read of png.h, and comes back pixel for pixel. The file opens with the signature and fits its
// bound. A page of one color packs far below its rows. A side of 0 or past the most is a refusal, and so is a room
// below the bound
#include "../../../../../../includes/formats/png/png.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_SIDE 1024u
#define CHECK_PLAIN_SIDE 64u

// the raster that the check writes, the raster that the read fills, and the file between them
static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
static Color s_read_pixels[CHECK_SIDE * CHECK_SIDE];
static unsigned char s_file[(1u << 22u) + (1u << 16u)];

// the raster of the check at `width` by `height`
static Raster raster_of(Color *pixels, unsigned int width, unsigned int height)
{
    return (Raster){.width = width, .height = height, .pixels = pixels};
}

// The raster of `width` by `height` written into the file of the check, with its bytes into `size`: the answer
static unsigned int written(unsigned int width, unsigned int height, unsigned long long room, unsigned long long *size)
{
    const Raster raster = raster_of(s_pixels, width, height);
    return EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = width, .height = height, .raster = &raster,
                      .out = s_file, .room = room, .size_out = size, .owner = g_view_owner);
}

// whether the file of `size` bytes reads back as the raster of `width` by `height`, pixel for pixel
static int read_back(unsigned long long size, unsigned int width, unsigned int height)
{
    Raster raster = raster_of(s_read_pixels, 0u, 0u);
    if ((EMBED_CALL(formats_png.read, PngCfg, .bytes = s_file, .size = size, .raster = &raster,
                    .capacity = CHECK_SIDE * CHECK_SIDE, .width_max = CHECK_SIDE, .height_max = CHECK_SIDE,
                    .owner = g_view_owner) != PNG_READ) ||
        (raster.width != width) || (raster.height != height))
    {
        return 0;
    }
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_read_pixels, .other = s_pixels,
                      .bytes = (size_t)width * height * sizeof(Color)) == 0;
}

static void colors_checked(void)
{
    const unsigned int width = 37u;
    const unsigned int height = 23u;
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const unsigned int alpha = (x == 5u) ? 0u : (((x * 7u) + (y * 3u)) & 0xffu) | 1u;
            const Color color =
                (((x * 9u) & 0xffu) << 16u) | (((y * 11u) & 0xffu) << 8u) | (((x * y) + 17u) & 0xffu);
            s_pixels[(y * width) + x] = (alpha == 0u) ? 0u : ((alpha << 24u) | color);
        }
    }
    const unsigned long long bound = EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = width, .height = height);
    unsigned long long size = 0ULL;
    cli_check((bound != 0ULL) && (bound <= sizeof(s_file)) &&
                  (written(width, height, sizeof(s_file), &size) == REDDO2D_READ) && (size <= bound),
              "a raster writes as a file inside its bound");
    const unsigned char signature[8] = {0x89u, 'P', 'N', 'G', '\r', '\n', 0x1au, '\n'};
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_file, .other = signature, .bytes = 8u) == 0,
              "the file opens with the signature of the format");
    cli_check(read_back(size, width, height), "the file reads back pixel for pixel, each alpha with it");
}

static void plain_checked(void)
{
    for (unsigned int at = 0u; at < (CHECK_PLAIN_SIDE * CHECK_PLAIN_SIDE); at += 1u)
    {
        s_pixels[at] = 0xff3060c0u;
    }
    unsigned long long size = 0ULL;
    cli_check((written(CHECK_PLAIN_SIDE, CHECK_PLAIN_SIDE, sizeof(s_file), &size) == REDDO2D_READ) &&
                  (size < 1024ULL) && read_back(size, CHECK_PLAIN_SIDE, CHECK_PLAIN_SIDE),
              "a page of one color packs far below its rows, and reads back");
}

// the rows from `first` to `end` of a raster of the side of the check, each pixel a step of a linear congruence
static void noise_put(unsigned int first, unsigned int end)
{
    unsigned int step = 12345u;
    for (unsigned int at = first * CHECK_SIDE; at < (end * CHECK_SIDE); at += 1u)
    {
        step = (step * 1664525u) + 1013904223u;
        // the high bits of a step are the ones with no short period
        const unsigned int high = step >> 16u;
        step = (step * 1664525u) + 1013904223u;
        s_pixels[at] = (high << 16u) | (step >> 16u) | 0xff000000u;
    }
}

static void noise_checked(void)
{
    noise_put(0u, CHECK_SIDE);
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = CHECK_SIDE, .height = CHECK_SIDE);
    unsigned long long size = 0ULL;
    cli_check((written(CHECK_SIDE, CHECK_SIDE, bound, &size) == REDDO2D_READ) && (size <= bound) &&
                  read_back(size, CHECK_SIDE, CHECK_SIDE),
              "a page of noise takes many blocks in 3 parts, stays inside its bound, and reads back");
}

// a group of rows of noise that repeats down the page: each repeat lies thousands of bytes after the last one
static void repeat_checked(void)
{
    const unsigned int group = 4u;
    const unsigned int height = CHECK_SIDE;
    noise_put(0u, group);
    for (unsigned int y = group; y < height; y += group)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_pixels + ((size_t)y * CHECK_SIDE), .src = s_pixels,
                   .bytes = (size_t)group * CHECK_SIDE * sizeof(Color));
    }
    unsigned long long size = 0ULL;
    cli_check((written(CHECK_SIDE, height, sizeof(s_file), &size) == REDDO2D_READ) && (size < 131072ULL) &&
                  read_back(size, CHECK_SIDE, height),
              "rows that repeat 16 KiB apart over 3 parts pack to 1 in 32 of their bytes at most, and read back");
}

// a page whose top half has pixels of 8 colors, and whose bottom half has a noisy ramp of one color
static void mixed_checked(void)
{
    noise_put(0u, CHECK_SIDE);
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        const unsigned int pick = (s_pixels[at] >> 16u) & 7u;
        const unsigned int ramp = 0x20u + ((at % CHECK_SIDE) / 8u) + pick;
        s_pixels[at] = (at < ((CHECK_SIDE / 2u) * CHECK_SIDE)) ? (0xff102030u + (pick * 0x00150b07u))
                                                               : (0xff000000u | (ramp << 8u));
    }
    unsigned long long size = 0ULL;
    cli_check((written(CHECK_SIDE, CHECK_SIDE, sizeof(s_file), &size) == REDDO2D_READ) && (size < (1ULL << 21u)) &&
                  read_back(size, CHECK_SIDE, CHECK_SIDE),
              "a page of short matches and of noise packs to half of its bytes at most, and reads back");
}

static void small_checked(void)
{
    noise_put(0u, 1u);
    unsigned int right = 0u;
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        const unsigned int width = 1u + (at % 8u);
        const unsigned int height = 1u + (at / 8u);
        unsigned long long size = 0ULL;
        right += ((written(width, height, sizeof(s_file), &size) == REDDO2D_READ) && read_back(size, width, height)) ? 1u
                                                                                                                  : 0u;
    }
    cli_check(right == 64u, "each page of 1 to 8 pixels a side reads back");
}

static void refusals_checked(void)
{
    cli_check((EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = 0u, .height = 4u) == 0ULL) &&
                  (EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = REDDO2D_PNG_SIDE + 1u, .height = 4u) == 0ULL),
              "a side of 0 or past the most has no bound");
    unsigned long long size = 7ULL;
    cli_check((written(0u, 4u, sizeof(s_file), &size) == REDDO2D_RANGE) &&
                  (written(4u, 4u, 40u, &size) == REDDO2D_TOO_LARGE) && (size == 7ULL),
              "a side of 0 and a room below the bound are refusals that write no size");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    colors_checked();
    plain_checked();
    noise_checked();
    repeat_checked();
    mixed_checked();
    small_checked();
    refusals_checked();
    return cli_on_check();
}
