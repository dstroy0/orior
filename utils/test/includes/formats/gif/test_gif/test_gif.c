// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_gif.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/gif/gif.c
// The suite reads each file with a reader of its own. The reader walks the blocks as the format gives them, and it
// builds the strings of LZW from the codes alone
#include "includes/formats/gif/gif.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define SIDE 512u
#define CODES 4096u
#define FILE_BYTES (1u << 21u)

static unsigned char s_file[FILE_BYTES];
static unsigned long long s_size;
static unsigned long long s_at;
static Color s_pixels[SIDE * SIDE];
static Color s_read[SIDE * SIDE];
static unsigned char s_string[CODES];
static unsigned int s_prior[CODES];
static unsigned int s_last[CODES];
static Raster s_raster;
static unsigned int s_delay;
static unsigned int s_disposal;
static unsigned int s_places;

void setUp(void)
{
    cli_unity_begun();
    s_size = 0ULL;
    s_at = 0ULL;
    s_raster = (Raster){.pixels = s_pixels};
}

void tearDown(void)
{
}

// the call of a frame of `width` by `height` with 256 colors, no dither, and empty pixels kept
static GifCfg frame_call(unsigned int width, unsigned int height, unsigned long long *size)
{
    s_raster.width = width;
    s_raster.height = height;
    return (GifCfg){.width = width,
                    .height = height,
                    .raster = &s_raster,
                    .colors = GIF_COLORS_MAX,
                    .delay = 2u,
                    .out = s_file + s_size,
                    .room = FILE_BYTES - s_size,
                    .size_out = size,
                    .owner = g_checks_owner};
}

static unsigned int byte_read(void)
{
    TEST_ASSERT_TRUE(s_at < s_size);
    s_at += 1ULL;
    return s_file[s_at - 1ULL];
}

static unsigned int word_read(void)
{
    const unsigned int low = byte_read();
    return low | (byte_read() << 8u);
}

// The next code of `width` bits of the data, through the blocks. `held` bits of `bits` wait, and the open block has
// `block` more bytes
static unsigned int code_read(unsigned int width, unsigned int *bits, unsigned int *held, unsigned int *block)
{
    while (*held < width)
    {
        if (*block == 0u)
        {
            *block = byte_read();
            TEST_ASSERT_TRUE(*block != 0u);
        }
        *bits |= byte_read() << *held;
        *held += 8u;
        *block -= 1u;
    }
    const unsigned int code = *bits & ((1u << width) - 1u);
    *bits >>= width;
    *held -= width;
    return code;
}

// The `count` pixels of a frame read into `s_read` through the palette at `palette`. An index equal to `empty` gives 0
static void data_read(unsigned long long count, const unsigned char *palette, unsigned int empty)
{
    const unsigned int first_bits = byte_read();
    TEST_ASSERT_TRUE((first_bits >= 2u) && (first_bits <= 8u));
    const unsigned int clear = 1u << first_bits;
    unsigned int width = first_bits + 1u;
    unsigned int next = clear + 2u;
    unsigned int before = CODES;
    unsigned int bits = 0u;
    unsigned int held = 0u;
    unsigned int block = 0u;
    unsigned long long made = 0ULL;
    TEST_ASSERT_EQUAL_UINT(clear, code_read(width, &bits, &held, &block));
    for (;;)
    {
        const unsigned int code = code_read(width, &bits, &held, &block);
        if (code == (clear + 1u))
        {
            break;
        }
        if (code == clear)
        {
            width = first_bits + 1u;
            next = clear + 2u;
            before = CODES;
            continue;
        }
        TEST_ASSERT_TRUE((code < next) || ((code == next) && (before != CODES)));
        // The string of the code from its last byte back. The code `next` has no string yet. It stands for the string
        // before it, with the first byte of that string after it
        unsigned int length = 0u;
        unsigned int walk = (code == next) ? before : code;
        while (walk >= clear)
        {
            s_string[length] = (unsigned char)s_last[walk];
            length += 1u;
            walk = s_prior[walk];
        }
        s_string[length] = (unsigned char)walk;
        length += 1u;
        TEST_ASSERT_TRUE((made + length + ((code == next) ? 1u : 0u)) <= count);
        for (unsigned int at = length; at > 0u; at -= 1u)
        {
            const unsigned int index = s_string[at - 1u];
            TEST_ASSERT_TRUE(index < s_places);
            s_read[made] = (index == empty) ? 0u
                                            : FORMATS_RGB(palette[index * 3u], palette[(index * 3u) + 1u],
                                                          palette[(index * 3u) + 2u]);
            made += 1ULL;
        }
        if (code == next)
        {
            s_read[made] = (walk == empty)
                               ? 0u
                               : FORMATS_RGB(palette[walk * 3u], palette[(walk * 3u) + 1u], palette[(walk * 3u) + 2u]);
            made += 1ULL;
        }
        if ((before != CODES) && (next < CODES))
        {
            s_prior[next] = before;
            s_last[next] = walk;
            next += 1u;
            width += ((next == (1u << width)) && (width < 12u)) ? 1u : 0u;
        }
        before = code;
    }
    TEST_ASSERT_TRUE(made == count);
    TEST_ASSERT_EQUAL_UINT(0u, block);
    TEST_ASSERT_EQUAL_UINT(0u, byte_read());
}

// the next frame of the file read into `s_read`, with its delay, its disposal and the places of its palette
static void frame_read(unsigned int width, unsigned int height)
{
    TEST_ASSERT_EQUAL_HEX(0x21u, byte_read());
    TEST_ASSERT_EQUAL_HEX(0xf9u, byte_read());
    TEST_ASSERT_EQUAL_UINT(4u, byte_read());
    const unsigned int packed = byte_read();
    s_disposal = packed >> 2u;
    s_delay = word_read();
    const unsigned int index = byte_read();
    const unsigned int empty = ((packed & 1u) != 0u) ? index : CODES;
    TEST_ASSERT_EQUAL_UINT(0u, byte_read());
    TEST_ASSERT_EQUAL_HEX(0x2cu, byte_read());
    TEST_ASSERT_EQUAL_UINT(0u, word_read());
    TEST_ASSERT_EQUAL_UINT(0u, word_read());
    TEST_ASSERT_EQUAL_UINT(width, word_read());
    TEST_ASSERT_EQUAL_UINT(height, word_read());
    const unsigned int table = byte_read();
    TEST_ASSERT_EQUAL_HEX(0x80u, table & 0xf8u);
    s_places = 2u << (table & 7u);
    const unsigned char *const palette = s_file + s_at;
    s_at += 3ULL * s_places;
    data_read((unsigned long long)width * height, palette, empty);
}

// the frame of `call` put into the file, then read back whole
static void frame_round(const GifCfg *call)
{
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.frame(call));
    TEST_ASSERT_TRUE(*call->size_out <= formats_gif.frame_bound(call));
    s_size += *call->size_out;
    frame_read(call->width, call->height);
    TEST_ASSERT_TRUE(s_at == s_size);
}

// `count` pixels of noise, each one of the first `kinds` colors of a spread over the channels
static void noise_put(unsigned int count, unsigned int kinds)
{
    unsigned int step = 12345u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        step = (step * 1664525u) + 1013904223u;
        const unsigned int kind = (step >> 12u) % kinds;
        s_pixels[at] = FORMATS_RGB((kind * 37u) & 0xffu, (kind * 101u) & 0xffu, kind & 0xffu);
    }
}

static void pixels_same(unsigned int count)
{
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_pixels, s_read, count);
}

// the square error of each channel of the first `count` pixels read, against the pixels written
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

void test_the_head_gives_the_size_and_the_repeats_of_the_file(void)
{
    static const unsigned char s_once[13] = {'G', 'I', 'F', '8', '9', 'a', 0x2cu, 1u, 5u, 0u, 0x70u, 0u, 0u};
    static const unsigned char s_repeat[19] = {0x21u, 0xffu, 11u, 'N', 'E', 'T', 'S', 'C', 'A', 'P',
                                               'E',   '2',   '.', '0', 3u,  1u,  0u,  0u,  0u};
    unsigned long long size = 0ULL;
    GifCfg call = {.width = 300u, .height = 5u, .out = s_file, .room = GIF_HEAD_BYTES, .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.head(&call));
    TEST_ASSERT_EQUAL_UINT(13u, size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_once, s_file, EMBED_SIZEOF(s_once));
    call.forever = 1;
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.head(&call));
    TEST_ASSERT_EQUAL_UINT(GIF_HEAD_BYTES, size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_repeat, s_file + 13u, EMBED_SIZEOF(s_repeat));
}

void test_the_end_is_one_byte(void)
{
    unsigned long long size = 0ULL;
    GifCfg call = {.out = s_file, .room = GIF_END_BYTES, .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.end(&call));
    TEST_ASSERT_EQUAL_UINT(1u, size);
    TEST_ASSERT_EQUAL_HEX(0x3bu, s_file[0]);
    call.room = 0ULL;
    TEST_ASSERT_EQUAL_UINT(GIF_LARGE, formats_gif.end(&call));
}

void test_a_frame_whose_colors_fit_the_palette_keeps_each_color(void)
{
    unsigned long long size = 0ULL;
    // Each count of colors up to the full palette, over the change of the bits of an index. The noise fills the table
    // of codes many times
    static const unsigned int s_kinds[] = {1u, 2u, 3u, 4u, 5u, 16u, 17u, 128u, 129u, 255u, 256u};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_kinds) / EMBED_SIZEOF(s_kinds[0])); at += 1u)
    {
        noise_put(300u * 200u, s_kinds[at]);
        GifCfg call = frame_call(300u, 200u, &size);
        call.ground_kind = GIF_GROUND_FULL;
        frame_round(&call);
        pixels_same(300u * 200u);
        TEST_ASSERT_EQUAL_UINT(2u, s_delay);
        TEST_ASSERT_EQUAL_UINT(1u, s_disposal);
    }
    // a dither has no error to share where the palette is exact
    noise_put(300u * 200u, 200u);
    GifCfg call = frame_call(300u, 200u, &size);
    call.color_dither = GIF_DITHER_FULL;
    frame_round(&call);
    pixels_same(300u * 200u);
}

void test_each_small_size_of_a_frame_reads_back(void)
{
    unsigned long long size = 0ULL;
    noise_put(SIDE, 7u);
    for (unsigned int width = 1u; width <= 40u; width += 1u)
    {
        for (unsigned int height = 1u; height <= 12u; height += 1u)
        {
            s_size = 0ULL;
            s_at = 0ULL;
            const GifCfg call = frame_call(width, height, &size);
            frame_round(&call);
            pixels_same(width * height);
        }
    }
}

void test_a_long_run_of_one_color_reads_back_through_each_width_of_a_code(void)
{
    unsigned long long size = 0ULL;
    // the end of the data falls after each count of codes, and thus on each change of the width
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        s_pixels[at] = 0xff3060c0u;
    }
    for (unsigned int height = 1u; height <= SIDE; height += 1u)
    {
        s_size = 0ULL;
        s_at = 0ULL;
        const GifCfg call = frame_call(SIDE, height, &size);
        frame_round(&call);
        pixels_same(SIDE * height);
    }
    TEST_ASSERT_TRUE(size < 2048ULL);
}

void test_more_colors_than_the_palette_take_close_colors(void)
{
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < (256u * 256u); at += 1u)
    {
        s_pixels[at] = FORMATS_RGB(at & 0xffu, at >> 8u, 0x40u);
    }
    GifCfg call = frame_call(256u, 256u, &size);
    call.ground_kind = GIF_GROUND_FULL;
    frame_round(&call);
    // 256 squares of 16 by 16 have a mean square error of 21.25 in each of the two channels
    const unsigned long long fine = error_of(256u * 256u);
    TEST_ASSERT_TRUE(fine < (48ULL * 256ULL * 256ULL));
    TEST_ASSERT_EQUAL_UINT(256u, s_places);
    call = frame_call(256u, 256u, &size);
    call.ground_kind = GIF_GROUND_FULL;
    call.colors = 16u;
    frame_round(&call);
    TEST_ASSERT_EQUAL_UINT(16u, s_places);
    TEST_ASSERT_TRUE(error_of(256u * 256u) > fine);
}

void test_the_color_dither_keeps_the_mean_of_an_area(void)
{
    unsigned long long size = 0ULL;
    // Two colors draw a ramp of gray. With no dither each half is flat. With the dither the mean of each column of
    // squares follows the ramp
    for (unsigned int at = 0u; at < (256u * 64u); at += 1u)
    {
        const unsigned int gray = at & 0xffu;
        s_pixels[at] = FORMATS_RGB(gray, gray, gray);
    }
    GifCfg call = frame_call(256u, 64u, &size);
    call.ground_kind = GIF_GROUND_FULL;
    call.colors = 2u;
    frame_round(&call);
    TEST_ASSERT_EQUAL_HEX32(s_read[80], s_read[120]);
    call = frame_call(256u, 64u, &size);
    call.ground_kind = GIF_GROUND_FULL;
    call.colors = 2u;
    call.color_dither = GIF_DITHER_FULL;
    frame_round(&call);
    for (unsigned int square = 5u; square < 11u; square += 1u)
    {
        unsigned long long sum = 0ULL;
        for (unsigned int y = 0u; y < 64u; y += 1u)
        {
            for (unsigned int x = 0u; x < 16u; x += 1u)
            {
                sum += RED_OF(s_read[(y * 256u) + (square * 16u) + x]);
            }
        }
        TEST_ASSERT_INT_WITHIN(6, (int)((square * 16u) + 8u), (int)(sum / 1024ULL));
    }
}

void test_each_ground_makes_a_translucent_pixel_as_it_says(void)
{
    unsigned long long size = 0ULL;
    // empty, light red at a quarter, green at three quarters, opaque blue, and light with no alpha
    static const Color s_row[5] = {0u, 0x40400000u, 0xc000c000u, 0xff0000ffu, 0x00c8c8c8u};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_pixels[at] = s_row[at];
    }
    GifCfg call = frame_call(5u, 1u, &size);
    frame_round(&call);
    // the color of a pixel that stays loses its alpha
    static const Color s_empty[5] = {0u, 0u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu};
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_empty, s_read, 5u);
    TEST_ASSERT_EQUAL_UINT(2u, s_disposal);
    call = frame_call(5u, 1u, &size);
    call.ground_kind = GIF_GROUND_MATTE;
    call.ground = 0xffffffffu;
    frame_round(&call);
    static const Color s_matte[5] = {0u, 0xffffbfbfu, 0xff3fff3fu, 0xff0000ffu, 0xffffffffu};
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_matte, s_read, 5u);
    TEST_ASSERT_EQUAL_UINT(2u, s_disposal);
    call = frame_call(5u, 1u, &size);
    call.ground_kind = GIF_GROUND_FULL;
    call.ground = 0xff000000u;
    call.alpha_threshold = 0x41u;
    frame_round(&call);
    // the pixels below the threshold leave the ground alone
    static const Color s_full[5] = {0xff000000u, 0xff000000u, 0xff00c000u, 0xff0000ffu, 0xff000000u};
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_full, s_read, 5u);
}

void test_the_alpha_dither_keeps_the_share_of_a_translucent_area(void)
{
    unsigned long long size = 0ULL;
    // white at a quarter, premultiplied, inside a border of empty pixels
    for (unsigned int at = 0u; at < (128u * 128u); at += 1u)
    {
        const unsigned int x = at % 128u;
        const unsigned int y = at / 128u;
        s_pixels[at] = ((x < 8u) || (y < 8u) || (x >= 120u) || (y >= 120u)) ? 0u : 0x40404040u;
    }
    GifCfg call = frame_call(128u, 128u, &size);
    call.alpha_dither = GIF_DITHER_FULL;
    frame_round(&call);
    unsigned int opaque = 0u;
    for (unsigned int at = 0u; at < (128u * 128u); at += 1u)
    {
        TEST_ASSERT_TRUE((s_read[at] == 0u) || ((s_read[at] == 0xffffffffu) && (s_pixels[at] != 0u)));
        opaque += (s_read[at] != 0u) ? 1u : 0u;
    }
    // a quarter of the 112 by 112 pixels
    TEST_ASSERT_INT_WITHIN(160, 3148, (int)opaque);
    call = frame_call(128u, 128u, &size);
    frame_round(&call);
    for (unsigned int at = 0u; at < (128u * 128u); at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_read[at]);
    }
}

// the opaque pixels of a frame of white at `alpha`, by the way, the range and the strength of the alpha dither
static unsigned int opaque_of(unsigned int alpha, unsigned int type, unsigned int option, unsigned int strength)
{
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < (128u * 128u); at += 1u)
    {
        s_pixels[at] = alpha * 0x01010101u;
    }
    s_size = 0ULL;
    s_at = 0ULL;
    GifCfg call = frame_call(128u, 128u, &size);
    call.alpha_dither = strength;
    call.alpha_type = type;
    call.alpha_option = option;
    frame_round(&call);
    unsigned int opaque = 0u;
    for (unsigned int at = 0u; at < (128u * 128u); at += 1u)
    {
        opaque += (s_read[at] != 0u) ? 1u : 0u;
    }
    return opaque;
}

void test_each_way_and_range_of_the_alpha_dither(void)
{
    // 16384 pixels at a quarter: 4096 are opaque
    TEST_ASSERT_EQUAL_UINT(4096u, opaque_of(64u, GIF_ALPHA_PATTERN, GIF_ALPHA_NORMAL, GIF_DITHER_FULL));
    TEST_ASSERT_INT_WITHIN(400, 4096, (int)opaque_of(64u, GIF_ALPHA_NOISE, GIF_ALPHA_NORMAL, GIF_DITHER_FULL));
    TEST_ASSERT_INT_WITHIN(200, 4096, (int)opaque_of(64u, GIF_ALPHA_DIFFUSION, GIF_ALPHA_NORMAL, GIF_DITHER_FULL));
    // at half of the strength, a quarter is outside the range of the dither, and a compressed range takes it in
    TEST_ASSERT_EQUAL_UINT(0u, opaque_of(64u, GIF_ALPHA_PATTERN, GIF_ALPHA_NORMAL, GIF_DITHER_FULL / 2u));
    TEST_ASSERT_TRUE(opaque_of(64u, GIF_ALPHA_PATTERN, GIF_ALPHA_COMPRESS, GIF_DITHER_FULL / 2u) > 2048u);
    // an expanded range puts a quarter at 0, and an alpha of 0 or of 255 has no dither in any range
    TEST_ASSERT_EQUAL_UINT(0u, opaque_of(64u, GIF_ALPHA_PATTERN, GIF_ALPHA_EXPAND, GIF_DITHER_FULL));
    TEST_ASSERT_EQUAL_UINT(0u, opaque_of(0u, GIF_ALPHA_NOISE, GIF_ALPHA_COMPRESS, GIF_DITHER_FULL));
    TEST_ASSERT_EQUAL_UINT(16384u, opaque_of(255u, GIF_ALPHA_NOISE, GIF_ALPHA_COMPRESS, GIF_DITHER_FULL));
}

void test_a_higher_quality_gives_nearer_colors(void)
{
    unsigned long long size = 0ULL;
    // three waves of colors with no two equal steps
    for (unsigned int at = 0u; at < (256u * 256u); at += 1u)
    {
        const unsigned int x = at % 256u;
        const unsigned int y = at / 256u;
        s_pixels[at] = FORMATS_RGB((x * x) >> 8u, (y * x) >> 8u, ((255u - y) * (255u - y)) >> 8u);
    }
    unsigned long long errors[GIF_QUALITY_MOST + 1u] = {0ULL};
    for (unsigned int quality = 0u; quality <= GIF_QUALITY_MOST; quality += 1u)
    {
        s_size = 0ULL;
        s_at = 0ULL;
        GifCfg call = frame_call(256u, 256u, &size);
        call.ground_kind = GIF_GROUND_FULL;
        call.colors = 32u;
        call.quality = quality;
        frame_round(&call);
        errors[quality] = error_of(256u * 256u);
    }
    TEST_ASSERT_TRUE(errors[0] == errors[GIF_QUALITY_DEFAULT]);
    TEST_ASSERT_TRUE(errors[1] > errors[8]);
    TEST_ASSERT_TRUE(errors[9] < errors[8]);
    TEST_ASSERT_TRUE(errors[10] <= errors[9]);
}

// the pixels of the frame `frame` of a file of 64 by 48: a square of 128 colors that moves over empty pixels
static void square_put(unsigned int frame)
{
    for (unsigned int at = 0u; at < (64u * 48u); at += 1u)
    {
        const unsigned int x = at % 64u;
        const unsigned int y = at / 64u;
        const int inside = (x >= (16u * frame)) && (x < (16u * (frame + 1u))) && (y >= 8u) && (y < 24u);
        s_pixels[at] = inside ? FORMATS_RGB((x % 16u) * 16u, (y % 8u) * 32u, 100u * frame) : 0u;
    }
}

void test_a_head_three_frames_and_an_end_are_a_whole_file(void)
{
    unsigned long long size = 0ULL;
    GifCfg call = frame_call(64u, 48u, &size);
    call.forever = 1;
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.head(&call));
    s_size = size;
    s_at = size;
    for (unsigned int frame = 0u; frame < 3u; frame += 1u)
    {
        square_put(frame);
        call = frame_call(64u, 48u, &size);
        call.delay = 10u + frame;
        frame_round(&call);
        pixels_same(64u * 48u);
        TEST_ASSERT_EQUAL_UINT(10u + frame, s_delay);
    }
    call = frame_call(64u, 48u, &size);
    TEST_ASSERT_EQUAL_UINT(GIF_WRITTEN, formats_gif.end(&call));
    s_size += size;
    TEST_ASSERT_EQUAL_HEX(0x3bu, byte_read());
    TEST_ASSERT_TRUE(s_at == s_size);
    // the file stays after the run, for another reader
    (void)platform_folder_made("gif_files");
    TEST_ASSERT_TRUE(platform_file_written("gif_files/square.gif", s_file, s_size));
}

void test_a_value_outside_its_range_a_small_room_and_a_full_pool_refuse(void)
{
    unsigned long long size = 7ULL;
    noise_put(16u, 3u);
    const GifCfg call = frame_call(4u, 4u, &size);
    GifCfg wrong = call;
    wrong.colors = 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.colors = 257u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.color_dither = GIF_DITHER_FULL + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.alpha_dither = GIF_DITHER_FULL + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.alpha_type = GIF_ALPHA_NOISE + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.alpha_option = GIF_ALPHA_EXPAND + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.quality = GIF_QUALITY_MOST + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.alpha_threshold = 256u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.ground_kind = GIF_GROUND_FULL + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.delay = GIF_DELAY_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong = call;
    wrong.width = 5u;
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.frame(&wrong));
    wrong.width = GIF_SIDE_MAX + 1u;
    TEST_ASSERT_TRUE(formats_gif.frame_bound(&wrong) == 0ULL);
    TEST_ASSERT_EQUAL_UINT(GIF_RANGE, formats_gif.head(&wrong));
    wrong = call;
    wrong.room = formats_gif.frame_bound(&call) - 1ULL;
    TEST_ASSERT_EQUAL_UINT(GIF_LARGE, formats_gif.frame(&wrong));
    wrong.room = GIF_HEAD_BYTES - 1u;
    TEST_ASSERT_EQUAL_UINT(GIF_LARGE, formats_gif.head(&wrong));
    cli_unity_pool_filled(g_checks_owner);
    TEST_ASSERT_EQUAL_UINT(GIF_NO_CELL, formats_gif.frame(&call));
    cli_unity_pool_emptied();
    TEST_ASSERT_TRUE(size == 7ULL);
}
