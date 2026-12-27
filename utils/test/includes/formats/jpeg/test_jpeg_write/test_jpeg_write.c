// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jpeg_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/jpeg/jpeg_write.c
// The read of jpeg.h gives the pixels of each file back. That read has a photograph of another writer in its own suite
#include "includes/formats/jpeg/jpeg.h"
#include "includes/formats/jpeg/jpeg_write.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define SIDE 256u

static unsigned char s_file[1u << 22u];
static unsigned long long s_size;
static Color s_pixels[SIDE * SIDE];
static Color s_read[SIDE * SIDE];
static Raster s_raster;

void setUp(void)
{
    cli_unity_begun();
    s_size = 0ULL;
}

void tearDown(void)
{
}

// the call that writes the first `width` by `height` pixels at `quality` over white
static JpegWriteCfg write_call(unsigned int width, unsigned int height, unsigned int quality)
{
    s_raster = (Raster){.width = width, .height = height, .pixels = s_pixels};
    return (JpegWriteCfg){.width = width,
                          .height = height,
                          .raster = &s_raster,
                          .quality = quality,
                          .ground = 0xffffffffu,
                          .out = s_file,
                          .room = EMBED_SIZEOF(s_file),
                          .size_out = &s_size};
}

// the pixels written at `quality`, and the file read back into `s_read`
static void round_made(unsigned int width, unsigned int height, unsigned int quality)
{
    const JpegWriteCfg call = write_call(width, height, quality);
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITTEN, formats_jpeg_write.written(&call));
    TEST_ASSERT_TRUE(s_size <= formats_jpeg_write.bound(&call));
    Raster raster = {.pixels = s_read};
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size,
                                                 .raster = &raster, .capacity = SIDE * SIDE, .width_max = SIDE,
                                                 .height_max = SIDE, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(width, raster.width);
    TEST_ASSERT_EQUAL_UINT(height, raster.height);
}

// the largest distance of a channel between the pixels written and the pixels read, over the first `count`
static unsigned int apart_most(unsigned int count)
{
    unsigned int most = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int shift = 0u; shift < 24u; shift += 8u)
        {
            const int apart = (int)((s_pixels[at] >> shift) & 0xffu) - (int)((s_read[at] >> shift) & 0xffu);
            const unsigned int size = (unsigned int)((apart < 0) ? -apart : apart);
            most = (size > most) ? size : most;
        }
    }
    return most;
}

// the sum of the square distances of the channels over the first `count` pixels
static unsigned long long error_of(unsigned int count)
{
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int shift = 0u; shift < 24u; shift += 8u)
        {
            const int apart = (int)((s_pixels[at] >> shift) & 0xffu) - (int)((s_read[at] >> shift) & 0xffu);
            sum += (unsigned long long)(apart * apart);
        }
    }
    return sum;
}

// each pixel a step of a linear congruence, opaque
static void noise_put(unsigned int count)
{
    unsigned int step = 12345u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        step = (step * 1664525u) + 1013904223u;
        const unsigned int high = step >> 16u;
        step = (step * 1664525u) + 1013904223u;
        s_pixels[at] = 0xff000000u | ((high & 0xffu) << 16u) | (step >> 16u);
    }
}

// a slow ramp of each channel, `width` pixels a row
static void ramp_put(unsigned int width, unsigned int height)
{
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        const unsigned int x = at % width;
        const unsigned int y = at / width;
        s_pixels[at] = FORMATS_RGB((x * 255u) / SIDE, (y * 255u) / SIDE, ((x + y) * 255u) / (2u * SIDE));
    }
}

void test_the_file_has_its_markers_and_each_symbol_of_its_tables_once(void)
{
    ramp_put(20u, 10u);
    const JpegWriteCfg call = write_call(20u, 10u, 50u);
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITTEN, formats_jpeg_write.written(&call));
    static const unsigned char s_start[20] = {0xffu, 0xd8u, 0xffu, 0xe0u, 0u, 16u, 'J', 'F', 'I', 'F',
                                              0u,    1u,    1u,    0u,    0u, 1u,  0u,  1u,  0u,  0u};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_start, s_file, EMBED_SIZEOF(s_start));
    // at quality 50 the first steps are those of T.81, in the order of the scans
    static const unsigned char s_steps[9] = {0xffu, 0xdbu, 0u, 132u, 0u, 16u, 11u, 12u, 14u};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_steps, s_file + 20u, EMBED_SIZEOF(s_steps));
    // the frame at 8 bits a sample, 10 down and 20 across, with half the chroma
    static const unsigned char s_frame[19] = {0xffu, 0xc0u, 0u, 17u, 8u,    0u, 10u, 0u,    20u, 3u,
                                              1u,    0x22u, 0u, 2u,  0x11u, 1u, 3u,  0x11u, 1u};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_frame, s_file + 154u, EMBED_SIZEOF(s_frame));
    const unsigned char *table = s_file + 173u;
    TEST_ASSERT_EQUAL_HEX(0xc4u, table[1]);
    table += 4u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        static const unsigned char s_names[4] = {0x00u, 0x10u, 0x01u, 0x11u};
        TEST_ASSERT_EQUAL_HEX(s_names[at], table[0]);
        unsigned int count = 0u;
        unsigned int codes = 0u;
        for (unsigned int length = 1u; length <= 16u; length += 1u)
        {
            count += table[length];
            codes += (unsigned int)table[length] << (16u - length);
        }
        TEST_ASSERT_EQUAL_UINT(((at % 2u) == 0u) ? 12u : 162u, count);
        // the code of all ones is no code
        TEST_ASSERT_TRUE(codes < 65536u);
        unsigned char seen[256] = {0u};
        for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
        {
            const unsigned int value = table[17u + symbol];
            TEST_ASSERT_EQUAL_UINT(0u, seen[value]);
            seen[value] = 1u;
            TEST_ASSERT_TRUE((value & 15u) <= (((at % 2u) == 0u) ? 11u : 10u));
        }
        table += 17u + count;
    }
    TEST_ASSERT_EQUAL_HEX(0xffu, s_file[s_size - 2ULL]);
    TEST_ASSERT_EQUAL_HEX(0xd9u, s_file[s_size - 1ULL]);
}

// Whether the pixels read are as close as the roundings of the format at the best quality leave them. The samples, the
// coefficients and the samples of the read each round to a whole number, with a mean square error of 1 in 12. The
// colors take them with the shares of JFIF and round once more. A pixel thus has 2.43 over its three channels at most
static void close_checked(void)
{
    TEST_ASSERT_TRUE((error_of(SIDE * SIDE) * 100ULL) < (243ULL * SIDE * SIDE));
    TEST_ASSERT_TRUE(apart_most(SIDE * SIDE) <= 5u);
}

void test_the_best_quality_keeps_each_channel_close(void)
{
    ramp_put(SIDE, SIDE);
    round_made(SIDE, SIDE, JPEG_WRITE_BEST);
    close_checked();
    // noise takes the largest values of a block, and long codes with bytes of ones
    noise_put(SIDE * SIDE);
    round_made(SIDE, SIDE, JPEG_WRITE_BEST);
    close_checked();
    // a board of black and white pixels has the largest value of the last coefficient
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        s_pixels[at] = ((((at % SIDE) + (at / SIDE)) & 1u) != 0u) ? 0xffffffffu : 0xff000000u;
    }
    round_made(SIDE, SIDE, JPEG_WRITE_BEST);
    TEST_ASSERT_EQUAL_UINT(0u, apart_most(SIDE * SIDE));
}

void test_a_higher_quality_has_less_error_and_more_bytes(void)
{
    static const unsigned int s_quality[] = {5u, 25u, 50u, 75u, 90u, 100u};
    noise_put(SIDE * SIDE);
    // the ramp under a small part of the noise, as an image has detail over its shapes
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        const unsigned int noise = s_pixels[at] & 0x1fu;
        s_pixels[at] = FORMATS_RGB(((at % SIDE) * 7u / 8u) + noise, ((at / SIDE) * 7u / 8u) + noise, 100u + noise);
    }
    unsigned long long size = 0ULL;
    unsigned long long error = ~0ULL;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_quality) / EMBED_SIZEOF(s_quality[0])); at += 1u)
    {
        round_made(SIDE, SIDE, s_quality[at]);
        const unsigned long long made = error_of(SIDE * SIDE);
        TEST_ASSERT_TRUE(s_size > size);
        TEST_ASSERT_TRUE(made < error);
        size = s_size;
        error = made;
    }
}

void test_each_small_size_reads_back(void)
{
    static const unsigned int s_quality[2] = {80u, 95u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        for (unsigned int width = 1u; width <= 18u; width += 1u)
        {
            for (unsigned int height = 1u; height <= 18u; height += 1u)
            {
                ramp_put(width, height);
                round_made(width, height, s_quality[at]);
                TEST_ASSERT_TRUE(apart_most(width * height) <= 12u);
            }
        }
    }
}

void test_a_translucent_pixel_goes_over_the_ground(void)
{
    // red at a half, premultiplied, over blue. Each side of the image is one color, and thus a unit of it is exact
    for (unsigned int at = 0u; at < (32u * 16u); at += 1u)
    {
        s_pixels[at] = ((at % 32u) < 16u) ? 0x80800000u : 0u;
    }
    JpegWriteCfg call = write_call(32u, 16u, JPEG_WRITE_BEST);
    call.ground = 0xff0000ffu;
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITTEN, formats_jpeg_write.written(&call));
    Raster raster = {.pixels = s_read};
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size,
                                                 .raster = &raster, .capacity = SIDE * SIDE, .width_max = SIDE,
                                                 .height_max = SIDE, .owner = g_checks_owner));
    TEST_ASSERT_INT_WITHIN(2, 128, (int)RED_OF(s_read[5]));
    TEST_ASSERT_INT_WITHIN(2, 0, (int)GREEN_OF(s_read[5]));
    TEST_ASSERT_INT_WITHIN(2, 127, (int)BLUE_OF(s_read[5]));
    TEST_ASSERT_INT_WITHIN(2, 0, (int)RED_OF(s_read[20]));
    TEST_ASSERT_INT_WITHIN(2, 255, (int)BLUE_OF(s_read[20]));
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    ramp_put(8u, 8u);
    s_size = 7ULL;
    const JpegWriteCfg call = write_call(8u, 8u, 75u);
    JpegWriteCfg wrong = call;
    wrong.quality = 0u;
    TEST_ASSERT_TRUE(formats_jpeg_write.bound(&wrong) == 0ULL);
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITE_RANGE, formats_jpeg_write.written(&wrong));
    wrong.quality = JPEG_WRITE_BEST + 1u;
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITE_RANGE, formats_jpeg_write.written(&wrong));
    wrong = call;
    wrong.width = 0u;
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITE_RANGE, formats_jpeg_write.written(&wrong));
    wrong.width = JPEG_WRITE_SIDE + 1u;
    TEST_ASSERT_TRUE(formats_jpeg_write.bound(&wrong) == 0ULL);
    wrong.width = 9u;
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITE_RANGE, formats_jpeg_write.written(&wrong));
    wrong = call;
    wrong.room = formats_jpeg_write.bound(&call) - 1ULL;
    TEST_ASSERT_EQUAL_UINT(JPEG_WRITE_LARGE, formats_jpeg_write.written(&wrong));
    TEST_ASSERT_TRUE(s_size == 7ULL);
}

void test_a_file_stays_after_the_run_for_another_reader(void)
{
    (void)platform_folder_made("jpeg_files");
    ramp_put(200u, 120u);
    round_made(200u, 120u, 95u);
    TEST_ASSERT_TRUE(platform_file_written("jpeg_files/ramp_whole.jpg", s_file, s_size));
    round_made(200u, 120u, 80u);
    TEST_ASSERT_TRUE(platform_file_written("jpeg_files/ramp_half.jpg", s_file, s_size));
}
