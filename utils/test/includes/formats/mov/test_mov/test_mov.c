// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_mov.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/formats/mov/mov.c
// The suite writes whole files and finds their atoms by the sizes that they give. The files stay after the run, for
// another reader
#include "endian/endian.h"
#include "includes/formats/jpeg/jpeg.h"
#include "includes/formats/jpeg/jpeg_write.h"
#include "includes/formats/mov/mov.h"
#include "includes/platform/owners.h"
#include "includes/reddo/reddo2d/png_write.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define WIDTH 62u
#define HEIGHT 34u
#define FRAMES 50u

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
        s_pixels[at] = FORMATS_RGB(5u * frame, (at % WIDTH) * 4u, (at / WIDTH) * 7u);
    }
}

static unsigned int word_at(unsigned long long at)
{
    // the read of 32 bits fits a word
    return (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = s_file + at, .width = MMGR_ENDIAN_32);
}

static unsigned int half_at(unsigned long long at)
{
    // the read of 16 bits fits a word
    return (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = s_file + at, .width = MMGR_ENDIAN_16);
}

// The atom `name` between `from` and `end`, found by the sizes of the atoms before it. Each size has room for its head
// and stays inside its parent. The answer is its place, or 0 where it is not there
static unsigned long long atom_found(unsigned long long from, unsigned long long end, const char *name)
{
    unsigned long long found = 0ULL;
    while (from < end)
    {
        const unsigned long long bytes = word_at(from);
        TEST_ASSERT_TRUE((bytes >= 8ULL) && ((from + bytes) <= end));
        if (memor.cmp(&(MemoriaCfg){.src = s_file + from + 4ULL, .other = name, .bytes = 4u}) == 0)
        {
            found = from;
        }
        from += bytes;
    }
    TEST_ASSERT_TRUE(from == end);
    return found;
}

// the atom `name` right inside the atom at `parent`
static unsigned long long atom_in(unsigned long long parent, const char *name)
{
    const unsigned long long found = atom_found(parent + 8ULL, parent + word_at(parent), name);
    TEST_ASSERT_TRUE_MESSAGE(found != 0ULL, name);
    return found;
}

// the call of a write at the end of the file
static MovCfg mov_call(unsigned int encoding, unsigned long long *size)
{
    return (MovCfg){.width = WIDTH,
                    .height = HEIGHT,
                    .rate = 25u,
                    .encoding = encoding,
                    .forever = 1,
                    .frames = FRAMES,
                    .sizes = s_sizes,
                    .raster = &s_raster,
                    .out = s_file + s_size,
                    .room = sizeof(s_file) - s_size,
                    .size_out = size};
}

// the data of a frame in the encoding `encoding` put at the end of the file, and the answer is its bytes
static unsigned int data_put(unsigned int encoding)
{
    unsigned long long bytes = 0ULL;
    unsigned char *const out = s_file + s_size;
    const unsigned long long room = sizeof(s_file) - s_size;
    if (encoding == MOV_RAW)
    {
        const MovCfg call = mov_call(encoding, &bytes);
        TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.raw(&call));
    }
    else if (encoding == MOV_JPEG)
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
    s_size = MOV_HEAD_BYTES;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        frame_put(frame);
        s_sizes[frame] = data_put(encoding);
        s_size += s_sizes[frame];
    }
    const MovCfg end = mov_call(encoding, &size);
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.end(&end));
    // with the loop, the end takes all of its room
    TEST_ASSERT_TRUE(size == (MOV_END_BYTES + (MOV_SIZE_BYTES * FRAMES)));
    s_size += size;
    MovCfg head = mov_call(encoding, &size);
    head.out = s_file;
    head.room = MOV_HEAD_BYTES;
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.head(&head));
    TEST_ASSERT_EQUAL_UINT(MOV_HEAD_BYTES, size);
    (void)platform_folder_made("mov_files");
    TEST_ASSERT_TRUE(platform_file_written(path, s_file, s_size));
}

// the atoms of the file walked, and each fact of the track checked against the frames
static void file_walked(const char *code, unsigned int bits)
{
    TEST_ASSERT_EQUAL_UINT(20u, word_at(0ULL));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("ftypqt  ", s_file + 4u, 8u);
    TEST_ASSERT_EQUAL_UINT(1u, word_at(20ULL));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("mdat", s_file + 24u, 4u);
    const unsigned long long data_bytes = ((unsigned long long)word_at(28ULL) << 32u) | word_at(32ULL);
    const unsigned long long movie = atom_found(20ULL + data_bytes, s_size, "moov");
    TEST_ASSERT_TRUE(movie == (20ULL + data_bytes));
    const unsigned long long head = atom_in(movie, "mvhd");
    TEST_ASSERT_EQUAL_UINT(108u, word_at(head));
    TEST_ASSERT_EQUAL_UINT(25u, word_at(head + 20ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(head + 24ULL));
    TEST_ASSERT_EQUAL_UINT(2u, word_at(head + 104ULL));
    TEST_ASSERT_EQUAL_UINT(0u, word_at(atom_found(atom_in(movie, "udta") + 8ULL, s_size - 4ULL, "LOOP") + 8ULL));
    const unsigned long long track = atom_in(movie, "trak");
    const unsigned long long track_head = atom_in(track, "tkhd");
    TEST_ASSERT_EQUAL_UINT(92u, word_at(track_head));
    TEST_ASSERT_EQUAL_UINT(1u, word_at(track_head + 20ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(track_head + 28ULL));
    TEST_ASSERT_EQUAL_HEX(0x40000000u, word_at(track_head + 80ULL));
    TEST_ASSERT_EQUAL_UINT(WIDTH, half_at(track_head + 84ULL));
    TEST_ASSERT_EQUAL_UINT(HEIGHT, half_at(track_head + 88ULL));
    const unsigned long long media = atom_in(track, "mdia");
    const unsigned long long times = atom_in(media, "mdhd");
    TEST_ASSERT_EQUAL_UINT(32u, word_at(times));
    TEST_ASSERT_EQUAL_UINT(25u, word_at(times + 20ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(times + 24ULL));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("mhlrvide", s_file + atom_in(media, "hdlr") + 12u, 8u);
    const unsigned long long image = atom_in(media, "minf");
    TEST_ASSERT_EQUAL_UINT(20u, word_at(atom_in(image, "vmhd")));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("dhlrurl ", s_file + atom_in(image, "hdlr") + 12u, 8u);
    TEST_ASSERT_EQUAL_UINT(28u, word_at(atom_in(atom_in(image, "dinf"), "dref")));
    const unsigned long long table = atom_in(image, "stbl");
    const unsigned long long kind = atom_in(table, "stsd") + 16ULL;
    TEST_ASSERT_EQUAL_UINT(86u, word_at(kind));
    TEST_ASSERT_EQUAL_CHAR_ARRAY(code, s_file + kind + 4u, 4u);
    TEST_ASSERT_EQUAL_UINT(1u, half_at(kind + 14ULL));
    TEST_ASSERT_EQUAL_UINT(WIDTH, half_at(kind + 32ULL));
    TEST_ASSERT_EQUAL_UINT(HEIGHT, half_at(kind + 34ULL));
    TEST_ASSERT_EQUAL_UINT(bits, half_at(kind + 82ULL));
    TEST_ASSERT_EQUAL_HEX(0xffffu, half_at(kind + 84ULL));
    const unsigned long long lasts = atom_in(table, "stts");
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(lasts + 16ULL));
    TEST_ASSERT_EQUAL_UINT(1u, word_at(lasts + 20ULL));
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(atom_in(table, "stsc") + 20ULL));
    TEST_ASSERT_EQUAL_UINT(MOV_HEAD_BYTES, word_at(atom_in(table, "stco") + 16ULL));
    const unsigned long long sizes = atom_in(table, "stsz");
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(sizes + 16ULL));
    unsigned long long at = MOV_HEAD_BYTES;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_sizes[frame], word_at(sizes + 20ULL + (4ULL * frame)));
        at += s_sizes[frame];
    }
    TEST_ASSERT_TRUE(at == movie);
}

void test_a_raw_file_holds_each_pixel_from_its_alpha_to_its_blue(void)
{
    // 50 raw frames take 422 KB of the room
    file_made(MOV_RAW, "mov_files/raw.mov");
    file_walked("raw ", 32u);
    frame_put(1u);
    const unsigned char *const pixel = s_file + MOV_HEAD_BYTES + s_sizes[0] + (4u * ((3u * WIDTH) + 10u));
    static const unsigned char s_wanted[4] = {255u, 5u, 40u, 21u};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(s_wanted, pixel, 4u);
}

void test_a_jpeg_file_holds_a_whole_image_in_each_frame(void)
{
    file_made(MOV_JPEG, "mov_files/jpeg.mov");
    file_walked("jpeg", 24u);
    unsigned long long at = MOV_HEAD_BYTES;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        Raster raster = {.pixels = s_read};
        TEST_ASSERT_EQUAL_UINT(JPEG_READ, EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = s_file + at,
                                                     .size = s_sizes[frame], .raster = &raster,
                                                     .capacity = WIDTH * HEIGHT, .width_max = WIDTH,
                                                     .height_max = HEIGHT, .owner = g_checks_owner));
        TEST_ASSERT_INT_WITHIN(4, (int)(5u * frame), (int)RED_OF(s_read[500]));
        at += s_sizes[frame];
    }
}

void test_a_png_file_names_its_encoding(void)
{
    file_made(MOV_PNG, "mov_files/png.mov");
    file_walked("png ", 32u);
    TEST_ASSERT_EQUAL_CHAR_ARRAY("PNG", s_file + MOV_HEAD_BYTES + 1u, 3u);
}

void test_a_file_that_plays_once_has_no_loop(void)
{
    unsigned long long size = 0ULL;
    s_size = 0ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 9u;
    }
    MovCfg call = mov_call(MOV_PNG, &size);
    call.forever = 0;
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.end(&call));
    TEST_ASSERT_TRUE(size == word_at(0ULL));
    TEST_ASSERT_TRUE(atom_found(8ULL, size, "udta") == 0ULL);
    // the data of a file can pass 4 GiB
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 0x10000000u;
    }
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.head(&call));
    TEST_ASSERT_EQUAL_UINT(3u, word_at(28ULL));
    TEST_ASSERT_EQUAL_HEX(0x20000010u, word_at(32ULL));
}

void test_a_file_with_sound_has_a_second_track_and_the_place_of_each_run(void)
{
    static unsigned int s_sounds[FRAMES];
    unsigned long long size = 0ULL;
    s_size = 0ULL;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        s_sizes[frame] = 90u + frame;
        s_sounds[frame] = 7056u;
    }
    MovCfg call = mov_call(MOV_PNG, &size);
    call.sounds = s_sounds;
    call.sound_rate = 44100u;
    call.room = MOV_SOUND_END_BYTES + (MOV_SOUND_SIZE_BYTES * FRAMES);
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.end(&call));
    TEST_ASSERT_TRUE((size == word_at(0ULL)) && (size <= call.room));
    TEST_ASSERT_EQUAL_UINT(3u, word_at(atom_in(0ULL, "mvhd") + 104ULL));
    // the track of the sound comes last
    const unsigned long long track = atom_in(0ULL, "trak");
    const unsigned long long head = atom_in(track, "tkhd");
    TEST_ASSERT_EQUAL_UINT(2u, word_at(head + 20ULL));
    TEST_ASSERT_EQUAL_HEX(0x0100u, half_at(head + 44ULL));
    const unsigned long long media = atom_in(track, "mdia");
    TEST_ASSERT_EQUAL_UINT(44100u, word_at(atom_in(media, "mdhd") + 20ULL));
    TEST_ASSERT_EQUAL_UINT((7056u / 4u) * FRAMES, word_at(atom_in(media, "mdhd") + 24ULL));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("mhlrsoun", s_file + atom_in(media, "hdlr") + 12u, 8u);
    const unsigned long long sound = atom_in(media, "minf");
    TEST_ASSERT_EQUAL_UINT(16u, word_at(atom_in(sound, "smhd")));
    const unsigned long long table = atom_in(sound, "stbl");
    const unsigned long long form = atom_in(table, "stsd") + 16ULL;
    TEST_ASSERT_EQUAL_UINT(36u, word_at(form));
    TEST_ASSERT_EQUAL_CHAR_ARRAY("sowt", s_file + form + 4u, 4u);
    TEST_ASSERT_EQUAL_UINT(2u, half_at(form + 24ULL));
    TEST_ASSERT_EQUAL_UINT(16u, half_at(form + 26ULL));
    TEST_ASSERT_EQUAL_UINT(44100u, half_at(form + 32ULL));
    TEST_ASSERT_EQUAL_UINT(4u, word_at(atom_in(table, "stsz") + 12ULL));
    const unsigned long long runs = atom_in(table, "stsc");
    const unsigned long long places = atom_in(table, "co64");
    TEST_ASSERT_EQUAL_UINT(FRAMES, word_at(places + 12ULL));
    unsigned int at = MOV_HEAD_BYTES;
    for (unsigned int frame = 0u; frame < FRAMES; frame += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(at + s_sizes[frame], word_at(places + 20ULL + (8ULL * frame)));
        TEST_ASSERT_EQUAL_UINT(7056u / 4u, word_at(runs + 20ULL + (12ULL * frame)));
        at += s_sizes[frame] + s_sounds[frame];
    }
    TEST_ASSERT_EQUAL_UINT(MOV_WRITTEN, formats_mov.head(&call));
    TEST_ASSERT_EQUAL_UINT(at - 20u, word_at(32ULL));
    call.sound_rate = 0u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&call));
}

void test_a_value_outside_its_range_and_a_small_room_refuse(void)
{
    unsigned long long size = 7ULL;
    s_size = 0ULL;
    const MovCfg call = mov_call(MOV_JPEG, &size);
    MovCfg wrong = call;
    wrong.height = 0u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&wrong));
    wrong = call;
    wrong.width = MOV_SIDE_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&wrong));
    wrong = call;
    wrong.rate = MOV_RATE_MAX + 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&wrong));
    wrong = call;
    wrong.encoding = MOV_PNG + 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&wrong));
    wrong = call;
    wrong.frames = 0u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.end(&wrong));
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.head(&wrong));
    wrong = call;
    wrong.room = MOV_HEAD_BYTES - 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_LARGE, formats_mov.head(&wrong));
    wrong.room = MOV_END_BYTES + (MOV_SIZE_BYTES * FRAMES) - 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_LARGE, formats_mov.end(&wrong));
    wrong.room = (4u * WIDTH * HEIGHT) - 1u;
    TEST_ASSERT_EQUAL_UINT(MOV_LARGE, formats_mov.raw(&wrong));
    s_raster.width = 0u;
    TEST_ASSERT_EQUAL_UINT(MOV_RANGE, formats_mov.raw(&call));
    TEST_ASSERT_TRUE(size == 7ULL);
}
