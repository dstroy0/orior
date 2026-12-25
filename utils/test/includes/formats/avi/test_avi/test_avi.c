// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_avi.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/avi/avi.c
// The suite writes whole files and walks their chunks by the sizes that they give. The files stay after the run, for
// another reader
#include "endian/endian.h"
#include "includes/formats/avi/avi.h"
#include "includes/formats/jpeg/jpeg.h"
#include "includes/formats/jpeg/jpeg_write.h"
#include "includes/platform/owners.h"
#include "includes/reddo/reddo2d/png_write.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define WIDTH 62u
#define HEIGHT 34u
#define FRAMES 5u

static unsigned char s_file[1u << 21u];
static unsigned long long s_size;
static unsigned int s_sizes[FRAMES];
static Color s_pixels[WIDTH * HEIGHT];
static Color s_read[WIDTH * HEIGHT];
static Raster s_raster;

void setUp(void)
{
    cli_unity_begun();
    s_raster = (Raster){.width = WIDTH, .height = HEIGHT, .pixels = s_pixels};
}

void tearDown(void)
{
}

// the frame `frame` of the animation: a ramp whose red grows with the frames, opaque
static void frame_put(unsigned int frame)
{
    for (unsigned int at = 0u; at < (WIDTH * HEIGHT); at += 1u)
    {
        s_pixels[at] = FORMATS_RGB(40u * frame, (at % WIDTH) * 4u, (at / WIDTH) * 7u);
    }
}

static unsigned int word_at(unsigned long long at)
{
    // the read of 32 bits fits a word
    return (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_file + at, .width = MMGR_ENDIAN_32);
}

static void name_at(unsigned long long at, const char *name)
{
    TEST_ASSERT_EQUAL_CHAR_ARRAY(name, s_file + at, 4u);
}

// the call of a write at the end of the file
static AviCfg avi_call(unsigned int encoding, unsigned long long *size)
{
    return (AviCfg){.width = WIDTH,
                    .height = HEIGHT,
                    .rate = 25u,
                    .encoding = encoding,
                    .frames = FRAMES,
                    .sizes = s_sizes,
                    .raster = &s_raster,
                    .out = s_file + s_size,
                    .room = sizeof(s_file) - s_size,
                    .size_out = size};
}

// the data of a frame in the encoding `encoding` put where its chunk takes it, and the answer is its bytes
static unsigned int data_put(unsigned int encoding)
{
    unsigned long long bytes = 0ULL;
    unsigned char *const out = s_file + s_size + AVI_CHUNK_BYTES;
    const unsigned long long room = sizeof(s_file) - s_size - AVI_CHUNK_BYTES;
    if (encoding == AVI_RAW)
    {
        const AviCfg call = avi_call(encoding, &bytes);
        TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.raw(&call));
    }
    else if (encoding == AVI_JPEG)
    {
        TEST_ASSERT_EQUAL_UINT(JPEG_WRITTEN,
                               EMBED_CALL(formats_jpeg_write.written, JpegWriteCfg, .width = WIDTH, .height = HEIGHT,
                                          .raster = &s_raster, .quality = 95u, .out = out, .room = room,
                                          .size_out = &bytes));
    }
    else
    {
        TEST_ASSERT_EQUAL_UINT(REDDO2D_READ,
                               EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = WIDTH, .height = HEIGHT,
                                          .raster = &s_raster, .out = out, .room = room, .size_out = &bytes,
                                          .owner = g_checks_owner));
    }
    // a frame of the suite is far below 4 GiB
    return (unsigned int)bytes;
}

// a whole file of the animation in the encoding `encoding`, left at `path`
static void file_made(unsigned int encoding, const char *path)
{
    unsigned long long size = 0ULL;
    s_size = AVI_HEAD_BYTES;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        frame_put(frame);
        s_sizes[frame] = data_put(encoding);
        AviCfg call = avi_call(encoding, &size);
        call.bytes = s_sizes[frame];
        TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.frame(&call));
        TEST_ASSERT_TRUE((size % 2ULL) == 0ULL);
        s_size += size;
    }
    const AviCfg end = avi_call(encoding, &size);
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.end(&end));
    s_size += size;
    AviCfg head = avi_call(encoding, &size);
    head.out = s_file;
    head.room = AVI_HEAD_BYTES;
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.head(&head));
    TEST_ASSERT_EQUAL_UINT(AVI_HEAD_BYTES, size);
    (void)platform_folder_made("avi_files");
    TEST_ASSERT_TRUE(platform_file_written(path, s_file, s_size));
}

// The chunks of the file walked by their sizes. The index gives the place and the size of each frame, and the answer is
// the place of the data of the first one
static unsigned long long file_walked(const char *stream_code, const char *image_code, const char *chunk)
{
    name_at(0ULL, "RIFF");
    TEST_ASSERT_TRUE((word_at(4ULL) + 8ULL) == s_size);
    name_at(8ULL, "AVI ");
    name_at(12ULL, "LIST");
    name_at(20ULL, "hdrl");
    name_at(24ULL, "avih");
    TEST_ASSERT_EQUAL_UINT(40000u, word_at(32ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(48ULL));
    TEST_ASSERT_EQUAL_UINT(WIDTH, word_at(64ULL));
    TEST_ASSERT_EQUAL_UINT(HEIGHT, word_at(68ULL));
    // the list of the stream comes after the head of the file, and it ends the list of the heads
    const unsigned long long stream = 32ULL + word_at(28ULL);
    name_at(stream, "LIST");
    name_at(stream + 8ULL, "strl");
    const unsigned long long movi = 20ULL + word_at(16ULL);
    TEST_ASSERT_TRUE((stream + 8ULL + word_at(stream + 4ULL)) == movi);
    name_at(stream + 12ULL, "strh");
    name_at(stream + 20ULL, "vids");
    name_at(stream + 24ULL, stream_code);
    TEST_ASSERT_EQUAL_UINT(25u, word_at(stream + 44ULL) / word_at(stream + 40ULL));
    const unsigned long long image = stream + 20ULL + word_at(stream + 16ULL);
    name_at(image, "strf");
    TEST_ASSERT_EQUAL_UINT(WIDTH, word_at(image + 12ULL));
    TEST_ASSERT_EQUAL_UINT(HEIGHT, word_at(image + 16ULL));
    name_at(image + 24ULL, image_code);
    TEST_ASSERT_TRUE((image + 8ULL + word_at(image + 4ULL)) == movi);
    name_at(movi, "LIST");
    name_at(movi + 8ULL, "movi");
    TEST_ASSERT_TRUE((movi + 12ULL) == AVI_HEAD_BYTES);
    const unsigned long long index = movi + 8ULL + word_at(movi + 4ULL);
    name_at(index, "idx1");
    TEST_ASSERT_EQUAL_UINT(16u * FRAMES, word_at(index + 4ULL));
    TEST_ASSERT_TRUE((index + 8ULL + (16ULL * FRAMES)) == s_size);
    unsigned long long at = movi + 12ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        const unsigned long long entry = index + 8ULL + (16ULL * frame);
        name_at(entry, chunk);
        TEST_ASSERT_EQUAL_HEX(0x10u, word_at(entry + 4ULL));
        TEST_ASSERT_TRUE((movi + 8ULL + word_at(entry + 8ULL)) == at);
        TEST_ASSERT_EQUAL_UINT(word_at(at + 4ULL), word_at(entry + 12ULL));
        name_at(at, chunk);
        TEST_ASSERT_EQUAL_UINT(s_sizes[frame], word_at(at + 4ULL));
        at += 8ULL + s_sizes[frame] + (s_sizes[frame] & 1u);
    }
    TEST_ASSERT_TRUE(at == index);
    return movi + 12ULL + AVI_CHUNK_BYTES;
}

void test_a_raw_file_holds_the_rows_from_the_last_one_up(void)
{
    file_made(AVI_RAW, "avi_files/raw.avi");
    static const char s_none[4] = {0, 0, 0, 0};
    const unsigned long long first = file_walked("DIB ", s_none, "00db");
    frame_put(0u);
    for (unsigned int row = 0u; row < HEIGHT; row += 1u)
    {
        TEST_ASSERT_EQUAL_HEX8_ARRAY(&s_pixels[(HEIGHT - 1u - row) * WIDTH], s_file + first + (4ULL * WIDTH * row),
                                     4u * WIDTH);
    }
}

void test_a_jpeg_file_holds_a_whole_image_in_each_frame(void)
{
    file_made(AVI_JPEG, "avi_files/jpeg.avi");
    unsigned long long at = file_walked("MJPG", "MJPG", "00dc");
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        Raster raster = {.pixels = s_read};
        TEST_ASSERT_EQUAL_UINT(JPEG_READ, EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file + at,
                                                     .size = s_sizes[frame], .raster = &raster,
                                                     .capacity = WIDTH * HEIGHT, .width_max = WIDTH,
                                                     .height_max = HEIGHT, .owner = g_checks_owner));
        TEST_ASSERT_INT_WITHIN(4, (int)(40u * frame), (int)RED_OF(s_read[500]));
        at += AVI_CHUNK_BYTES + s_sizes[frame] + (s_sizes[frame] & 1u);
    }
}

void test_a_png_file_names_its_encoding(void)
{
    file_made(AVI_PNG, "avi_files/png.avi");
    const unsigned long long first = file_walked("MPNG", "MPNG", "00dc");
    TEST_ASSERT_EQUAL_CHAR_ARRAY("PNG", s_file + first + 1ULL, 3u);
}

void test_an_odd_count_of_bytes_takes_a_zero_byte_after_it(void)
{
    unsigned char chunk[12] = {0u};
    chunk[11] = 0xaau;
    unsigned long long size = 0ULL;
    AviCfg call = {.encoding = AVI_JPEG, .bytes = 3u, .out = chunk, .room = 12u, .size_out = &size};
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.frame(&call));
    TEST_ASSERT_EQUAL_UINT(12u, size);
    TEST_ASSERT_EQUAL_UINT(3u, chunk[4]);
    TEST_ASSERT_EQUAL_UINT(0u, chunk[11]);
    call.room = 11u;
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.frame(&call));
}

void test_a_file_with_sound_has_a_second_stream_whose_chunks_follow_the_frames(void)
{
    static unsigned int s_sounds[FRAMES];
    unsigned long long size = 0ULL;
    s_size = 0ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 101u;
        s_sounds[frame] = 7056u;
    }
    AviCfg call = avi_call(AVI_PNG, &size);
    call.sounds = s_sounds;
    call.sound_rate = 44100u;
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.head(&call));
    TEST_ASSERT_EQUAL_UINT(AVI_HEAD_BYTES + AVI_SOUND_HEAD_BYTES, size);
    // two streams, and the second one right after the first one
    TEST_ASSERT_EQUAL_UINT(2u, word_at(56ULL));
    const unsigned long long video = 32ULL + word_at(28ULL);
    const unsigned long long sound = video + 8ULL + word_at(video + 4ULL);
    name_at(sound + 8ULL, "strl");
    name_at(sound + 20ULL, "auds");
    TEST_ASSERT_EQUAL_UINT(44100u, word_at(sound + 44ULL) / word_at(sound + 40ULL));
    TEST_ASSERT_EQUAL_UINT((7056u / 4u) * FRAMES, word_at(sound + 52ULL));
    TEST_ASSERT_EQUAL_UINT(4u, word_at(sound + 64ULL));
    name_at(sound + 76ULL, "strf");
    TEST_ASSERT_EQUAL_HEX(0x00020001u, word_at(sound + 84ULL));
    TEST_ASSERT_EQUAL_UINT(44100u, word_at(sound + 88ULL));
    TEST_ASSERT_EQUAL_UINT(176400u, word_at(sound + 92ULL));
    TEST_ASSERT_EQUAL_HEX(0x00100004u, word_at(sound + 96ULL));
    const unsigned long long movi = sound + 8ULL + word_at(sound + 4ULL);
    name_at(movi + 8ULL, "movi");
    TEST_ASSERT_EQUAL_UINT(4u + ((8u + 102u + 8u + 7056u) * FRAMES), word_at(movi + 4ULL));
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.end(&call));
    TEST_ASSERT_EQUAL_UINT(8u + (32u * FRAMES), size);
    name_at(24ULL, "01wb");
    TEST_ASSERT_EQUAL_UINT(4u + 8u + 102u, word_at(32ULL));
    TEST_ASSERT_EQUAL_UINT(7056u, word_at(36ULL));
    name_at(40ULL, "00dc");
    TEST_ASSERT_EQUAL_UINT(4u + 8u + 102u + 8u + 7056u, word_at(48ULL));
    // a chunk of the sound has the name of its stream
    call.bytes = 8u;
    call.sound = 1;
    TEST_ASSERT_EQUAL_UINT(AVI_WRITTEN, formats_avi.frame(&call));
    name_at(0ULL, "01wb");
    call.sound_rate = AVI_SOUND_RATE_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.head(&call));
}

void test_a_value_outside_its_range_a_small_room_and_a_file_past_4_gib_refuse(void)
{
    unsigned long long size = 7ULL;
    s_size = 0ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 100u;
    }
    const AviCfg call = avi_call(AVI_JPEG, &size);
    AviCfg wrong = call;
    wrong.width = AVI_SIDE_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.head(&wrong));
    wrong = call;
    wrong.rate = 0u;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.head(&wrong));
    wrong = call;
    wrong.encoding = AVI_PNG + 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.head(&wrong));
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.end(&wrong));
    wrong = call;
    wrong.frames = 0u;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.head(&wrong));
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.end(&wrong));
    wrong = call;
    wrong.room = AVI_HEAD_BYTES - 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.head(&wrong));
    wrong.room = AVI_CHUNK_BYTES + (AVI_INDEX_BYTES * FRAMES) - 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.end(&wrong));
    wrong.room = AVI_CHUNK_BYTES + (4u * WIDTH * HEIGHT) - 1u;
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.raw(&wrong));
    // an empty frame is no frame
    wrong = call;
    TEST_ASSERT_EQUAL_UINT(AVI_RANGE, formats_avi.frame(&wrong));
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 0x3fffffffu;
    }
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.head(&call));
    TEST_ASSERT_EQUAL_UINT(AVI_LARGE, formats_avi.end(&call));
    TEST_ASSERT_TRUE(size == 7ULL);
}
