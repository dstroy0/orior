// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jpeg.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/jpeg/jpeg.c
// The suite writes its own files from blocks of coefficients. Each Huffman code is nine bits that hold the symbol, thus
// a code is the symbol itself. One writer gives the baseline form, and one gives the progressive form
#include "includes/formats/jpeg/jpeg.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define BLOCK 64u
#define CODE_BITS 9u

static unsigned char s_file[1u << 18u];
static unsigned long long s_size;
static unsigned int s_bits;
static unsigned int s_bit_count;
static Color s_pixels[1u << 19u];
static Raster s_raster;

void setUp(void)
{
    cli_unity_begun();
    s_size = 0ULL;
    s_bits = 0u;
    s_bit_count = 0u;
    s_raster = (Raster){.pixels = s_pixels};
}

void tearDown(void)
{
}

static void byte_put(unsigned int value)
{
    TEST_ASSERT_TRUE(s_size < sizeof(s_file));
    // the mask keeps a byte
    s_file[s_size] = (unsigned char)(value & 0xffu);
    s_size += 1ULL;
}

static void bytes_put(const unsigned char *bytes, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        byte_put(bytes[at]);
    }
}

// `count` bits of `value` put into the scan, the first the highest. A byte of ones takes a zero byte after it
static void bits_put(unsigned int value, unsigned int count)
{
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        s_bits = (s_bits << 1u) | ((value >> (at - 1u)) & 1u);
        s_bit_count += 1u;
        if (s_bit_count == 8u)
        {
            byte_put(s_bits);
            if ((s_bits & 0xffu) == 0xffu)
            {
                byte_put(0u);
            }
            s_bits = 0u;
            s_bit_count = 0u;
        }
    }
}

// the last byte of a scan filled with ones
static void bits_ended(void)
{
    while (s_bit_count != 0u)
    {
        bits_put(1u, 1u);
    }
}

static unsigned int bits_of(int value)
{
    unsigned int magnitude = (unsigned int)((value < 0) ? -value : value);
    unsigned int bits = 0u;
    while (magnitude != 0u)
    {
        bits += 1u;
        magnitude >>= 1u;
    }
    return bits;
}

static void value_put(int value, unsigned int bits)
{
    // a value below 0 goes as its ones' complement
    bits_put((unsigned int)((value < 0) ? value + ((1 << bits) - 1) : value), bits);
}

// the start of a file, one table of steps that are all `step`, and one table of each class with every symbol
static void file_begun(unsigned int step)
{
    static const unsigned char s_head[] = {0xffu, 0xd8u, 0xffu, 0xe0u, 0u, 16u, 'J', 'F', 'I', 'F',
                                           0u,    1u,    2u,    1u,    0u, 144u, 0u, 72u, 0u,  0u};
    bytes_put(s_head, sizeof(s_head));
    static const unsigned char s_steps[] = {0xffu, 0xdbu, 0u, 67u, 0u};
    bytes_put(s_steps, sizeof(s_steps));
    for (unsigned int at = 0u; at < BLOCK; at += 1u)
    {
        byte_put(step);
    }
    for (unsigned int type = 0u; type < 2u; type += 1u)
    {
        static const unsigned char s_codes[] = {0xffu, 0xc4u, 1u, 18u};
        bytes_put(s_codes, sizeof(s_codes));
        byte_put(type << 4u);
        for (unsigned int bits = 1u; bits <= 16u; bits += 1u)
        {
            byte_put((bits == CODE_BITS) ? 255u : 0u);
        }
        for (unsigned int symbol = 0u; symbol < 255u; symbol += 1u)
        {
            byte_put(symbol);
        }
    }
}

// The frame `marker` of `width` by `height` with `parts` components. The first has `sampling`, and the others 0x11
static void frame_put(unsigned int marker, unsigned int width, unsigned int height, unsigned int parts,
                      unsigned int sampling)
{
    byte_put(0xffu);
    byte_put(marker);
    byte_put(0u);
    byte_put(8u + (3u * parts));
    byte_put(8u);
    byte_put(height >> 8u);
    byte_put(height);
    byte_put(width >> 8u);
    byte_put(width);
    byte_put(parts);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        byte_put(part + 1u);
        byte_put((part == 0u) ? sampling : 0x11u);
        byte_put(0u);
    }
}

// the head of a scan of `parts` components from `first`, with its band and its two shifts
static void scan_put(unsigned int first, unsigned int parts, unsigned int from, unsigned int to, unsigned int shifts)
{
    byte_put(0xffu);
    byte_put(0xdau);
    byte_put(0u);
    byte_put(6u + (2u * parts));
    byte_put(parts);
    for (unsigned int part = 0u; part < parts; part += 1u)
    {
        byte_put(first + part);
        byte_put(0u);
    }
    byte_put(from);
    byte_put(to);
    byte_put(shifts);
}

static void end_put(void)
{
    byte_put(0xffu);
    byte_put(0xd9u);
}

// the DC value `value` put as its difference from `*before`
static void dc_put(int value, int *before)
{
    const int difference = value - *before;
    const unsigned int bits = bits_of(difference);
    bits_put(bits, CODE_BITS);
    value_put(difference, bits);
    *before = value;
}

// the coefficients of `block` from `from` to `to`, each over 1 << `low`, put as runs and values, then the end of band
static void ac_put(const int *block, unsigned int from, unsigned int to, unsigned int low)
{
    unsigned int run = 0u;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = block[place] / (1 << low);
        if (value == 0)
        {
            run += 1u;
            continue;
        }
        for (; run > 15u; run -= 16u)
        {
            bits_put(0xf0u, CODE_BITS);
        }
        const unsigned int bits = bits_of(value);
        bits_put((run << 4u) | bits, CODE_BITS);
        value_put(value, bits);
        run = 0u;
    }
    if (run != 0u)
    {
        bits_put(0u, CODE_BITS);
    }
}

// The bit `low` of the coefficients of `block` from `from` to `to`, as a scan that refines gives it. A coefficient with
// a bit above it takes its bit alone. A new one takes a code, after the bits of those that its run passes
static void ac_refined_put(const int *block, unsigned int from, unsigned int to, unsigned int low)
{
    unsigned int last = from;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = (block[place] < 0) ? -block[place] : block[place];
        last = ((value >> low) == 1) ? place + 1u : last;
    }
    unsigned int held[BLOCK];
    unsigned int held_count = 0u;
    unsigned int run = 0u;
    for (unsigned int place = from; place <= to; place += 1u)
    {
        const int value = ((block[place] < 0) ? -block[place] : block[place]) >> low;
        if ((run == 16u) && (place < last))
        {
            bits_put(0xf0u, CODE_BITS);
            for (unsigned int one = 0u; one < held_count; one += 1u)
            {
                bits_put(held[one], 1u);
            }
            held_count = 0u;
            run = 0u;
        }
        if (value == 0)
        {
            run += 1u;
        }
        else if (value > 1)
        {
            held[held_count] = (unsigned int)value & 1u;
            held_count += 1u;
        }
        else
        {
            bits_put((run << 4u) | 1u, CODE_BITS);
            bits_put((block[place] < 0) ? 0u : 1u, 1u);
            for (unsigned int one = 0u; one < held_count; one += 1u)
            {
                bits_put(held[one], 1u);
            }
            held_count = 0u;
            run = 0u;
        }
    }
    if ((run != 0u) || (held_count != 0u))
    {
        bits_put(0u, CODE_BITS);
        for (unsigned int one = 0u; one < held_count; one += 1u)
        {
            bits_put(held[one], 1u);
        }
    }
}

// the file read into the raster within `side` pixels each way
static unsigned int file_read(unsigned int side)
{
    return EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                      .capacity = sizeof(s_pixels) / sizeof(s_pixels[0]), .width_max = side, .height_max = side,
                      .owner = g_checks_owner);
}

static Color pixel_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * s_raster.width) + x];
}

void test_a_gray_file_gives_the_level_of_each_block_with_its_restarts(void)
{
    // a DC value times its step is eight times the level less 128
    static const int s_levels[4] = {-1024 / 8, 0, 512 / 8, 1016 / 8};
    file_begun(8u);
    static const unsigned char s_restart[] = {0xffu, 0xddu, 0u, 4u, 0u, 1u};
    bytes_put(s_restart, sizeof(s_restart));
    frame_put(0xc0u, 32u, 5u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    for (unsigned int block = 0u; block < 4u; block += 1u)
    {
        int before = 0;
        dc_put(s_levels[block], &before);
        bits_put(0u, CODE_BITS);
        bits_ended();
        if (block < 3u)
        {
            byte_put(0xffu);
            byte_put(0xd0u + block);
        }
    }
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(100u));
    TEST_ASSERT_EQUAL_UINT(32u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(5u, s_raster.height);
    TEST_ASSERT_EQUAL_HEX32(0xff000000u, pixel_at(0u, 0u));
    TEST_ASSERT_EQUAL_HEX32(0xff808080u, pixel_at(12u, 4u));
    TEST_ASSERT_EQUAL_HEX32(0xffc0c0c0u, pixel_at(16u, 2u));
    TEST_ASSERT_EQUAL_HEX32(0xffffffffu, pixel_at(31u, 4u));
    // a raster of two pixels takes the mean of two blocks in each
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(2u));
    TEST_ASSERT_EQUAL_UINT(2u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(1u, s_raster.height);
    TEST_ASSERT_EQUAL_HEX32(0xff404040u, pixel_at(0u, 0u));
}

void test_a_coefficient_gives_the_cosine_that_the_format_gives_it(void)
{
    // the first coefficient across, 100, is 100 cos((2x + 1) pi / 16) / (4 sqrt 2) in each row
    static const unsigned int s_wave[8] = {128u + 17u, 128u + 15u, 128u + 10u, 128u + 3u,
                                           128u - 3u,  128u - 10u, 128u - 15u, 128u - 17u};
    int block[BLOCK] = {0};
    block[1] = 100;
    int before = 0;
    file_begun(1u);
    frame_put(0xc0u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    dc_put(0, &before);
    ac_put(block, 1u, 63u, 0u);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(8u));
    for (unsigned int x = 0u; x < 8u; x += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_wave[x], RED_OF(pixel_at(x, 0u)));
        TEST_ASSERT_EQUAL_UINT(s_wave[x], BLUE_OF(pixel_at(x, 7u)));
    }
}

void test_a_color_file_with_half_the_chroma_gives_its_colors(void)
{
    // pure red in YCbCr is 76, 85 and 255
    file_begun(1u);
    frame_put(0xc0u, 16u, 16u, 3u, 0x22u);
    scan_put(1u, 3u, 0u, 63u, 0u);
    int before[3] = {0};
    for (unsigned int block = 0u; block < 4u; block += 1u)
    {
        dc_put(8 * (76 - 128), &before[0]);
        bits_put(0u, CODE_BITS);
    }
    dc_put(8 * (85 - 128), &before[1]);
    bits_put(0u, CODE_BITS);
    dc_put(8 * (255 - 128), &before[2]);
    bits_put(0u, CODE_BITS);
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(16u));
    const Color color = pixel_at(9u, 9u);
    TEST_ASSERT_INT_WITHIN(1, 254, (int)RED_OF(color));
    TEST_ASSERT_INT_WITHIN(1, 0, (int)GREEN_OF(color));
    TEST_ASSERT_INT_WITHIN(1, 0, (int)BLUE_OF(color));
}

// the two blocks that the baseline and the progressive files both hold, in the order of the scans
static void blocks_made(int block[3][BLOCK])
{
    memor.set(&(MemoriaCfg){.dst = block, .val = 0, .bytes = 3u * BLOCK * sizeof(int)});
    block[0][0] = -37;
    block[0][1] = 45;
    block[0][2] = -6;
    block[0][5] = 1;
    block[0][7] = -1;
    block[0][30] = 3;
    block[0][33] = -2;
    block[0][60] = 1;
    block[1][0] = 90;
    block[1][3] = -13;
    block[1][25] = 1;
    block[1][63] = -5;
    block[2][0] = 12;
}

void test_the_progressive_form_gives_the_pixels_of_the_baseline_form(void)
{
    static Color s_baseline[24u * 8u];
    int block[3][BLOCK];
    blocks_made(block);
    file_begun(5u);
    frame_put(0xc0u, 24u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    int before = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        dc_put(block[at][0], &before);
        ac_put(block[at], 1u, 63u, 0u);
    }
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
    memor.cpy(&(MemoriaCfg){.dst = s_baseline, .src = s_pixels, .bytes = sizeof(s_baseline)});

    s_size = 0ULL;
    file_begun(5u);
    frame_put(0xc2u, 24u, 8u, 1u, 0x11u);
    // the DC values less their last bit, which drops toward the lower number
    scan_put(1u, 1u, 0u, 0u, 0x01u);
    before = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const int value = block[at][0];
        dc_put((value - (value & 1)) / 2, &before);
    }
    bits_ended();
    // the band of the low coefficients at two shifts, then its two bits
    scan_put(1u, 1u, 1u, 20u, 0x02u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        ac_put(block[at], 1u, 20u, 2u);
    }
    bits_ended();
    for (unsigned int low = 1u; low < 2u; low -= 1u)
    {
        scan_put(1u, 1u, 1u, 20u, ((low + 1u) << 4u) | low);
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            ac_refined_put(block[at], 1u, 20u, low);
        }
        bits_ended();
    }
    // the band above at three shifts is 0 in each block, and one end of band runs over all three
    scan_put(1u, 1u, 21u, 63u, 0x03u);
    bits_put(0x10u, CODE_BITS);
    bits_put(1u, 1u);
    bits_ended();
    for (unsigned int low = 2u; low < 3u; low -= 1u)
    {
        scan_put(1u, 1u, 21u, 63u, ((low + 1u) << 4u) | low);
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            ac_refined_put(block[at], 21u, 63u, low);
        }
        bits_ended();
    }
    scan_put(1u, 1u, 0u, 0u, 0x10u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        bits_put((unsigned int)(block[at][0] & 1), 1u);
    }
    bits_ended();
    end_put();
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(24u));
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_baseline, s_pixels, 24u * 8u);
}

void test_the_head_gives_the_size_and_the_density_of_the_file(void)
{
    file_begun(1u);
    frame_put(0xc0u, 300u, 7u, 3u, 0x22u);
    scan_put(1u, 3u, 0u, 63u, 0u);
    JpegHead head = {0};
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, EMBED_CALL(formats_jpeg.head, JpegCfg, .bytes = s_file, .size = s_size,
                                                 .head = &head));
    TEST_ASSERT_EQUAL_UINT(300u, head.width);
    TEST_ASSERT_EQUAL_UINT(7u, head.height);
    TEST_ASSERT_EQUAL_UINT(3u, head.components);
    TEST_ASSERT_EQUAL_UINT(JPEG_DENSITY_INCH, head.density_unit);
    TEST_ASSERT_EQUAL_UINT(144u, head.density_across);
    TEST_ASSERT_EQUAL_UINT(72u, head.density_down);
}

void test_a_file_that_is_no_jpeg_and_a_form_that_the_call_does_not_read_refuse(void)
{
    s_raster.width = 3u;
    bytes_put((const unsigned char *)"no picture", 10u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    // the arithmetic form
    s_size = 0ULL;
    file_begun(1u);
    frame_put(0xc9u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    TEST_ASSERT_EQUAL_UINT(JPEG_UNREAD, file_read(8u));
    // a raster with no room for the image
    s_size = 0ULL;
    file_begun(1u);
    frame_put(0xc0u, 8u, 8u, 1u, 0x11u);
    scan_put(1u, 1u, 0u, 63u, 0u);
    TEST_ASSERT_EQUAL_UINT(JPEG_LARGE, EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file, .size = s_size,
                                                  .raster = &s_raster, .capacity = 63ULL, .width_max = 8u,
                                                  .height_max = 8u, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(3u, s_raster.width);
}

void test_a_photograph_gives_the_pixels_that_another_reader_gives(void)
{
    // the suite runs in build/cli_unit, two folders under the tree's top
    static const char s_path[] = "../../theory/figures/theory/boundary/state-deformation/round-01.jpg";
    static const unsigned int s_known[9][3] = {{5u, 5u, 0x11151eu},     {174u, 6u, 0xff9955u},   {100u, 60u, 0x22344cu},
                                               {219u, 158u, 0x4e95b3u}, {300u, 200u, 0x3e5370u}, {60u, 250u, 0x302b31u},
                                               {430u, 310u, 0x181c25u}, {180u, 90u, 0x2a577eu},  {250u, 120u, 0x626d8bu}};
    TEST_ASSERT_TRUE(platform_file_read(s_path, s_file, sizeof(s_file), &s_size));
    TEST_ASSERT_EQUAL_UINT(JPEG_READ, file_read(1000u));
    TEST_ASSERT_EQUAL_UINT(438u, s_raster.width);
    TEST_ASSERT_EQUAL_UINT(316u, s_raster.height);
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        const Color color = pixel_at(s_known[at][0], s_known[at][1]);
        char place[64];
        VerbaLinea line = {place, sizeof(place), 0ULL};
        mmgr_line_put(&line, "pixel ");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)RED_OF(s_known[at][2]), (int)RED_OF(color), place);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)GREEN_OF(s_known[at][2]), (int)GREEN_OF(color), place);
        TEST_ASSERT_INT_WITHIN_MESSAGE(6, (int)BLUE_OF(s_known[at][2]), (int)BLUE_OF(color), place);
    }
    // the mean of each channel over the image is that of the other reader, within half a level
    unsigned long long sum[3] = {0ULL};
    for (unsigned int at = 0u; at < 438u * 316u; at += 1u)
    {
        sum[0] += RED_OF(s_pixels[at]);
        sum[1] += GREEN_OF(s_pixels[at]);
        sum[2] += BLUE_OF(s_pixels[at]);
    }
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 5702450ULL, sum[0]);
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 7716897ULL, sum[1]);
    TEST_ASSERT_UINT64_WITHIN(69204ULL, 10222208ULL, sum[2]);
}
