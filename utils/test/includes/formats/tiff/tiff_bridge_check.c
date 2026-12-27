// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_bridge_check.c: the TIFF bridge writes each file back byte for byte from the array that tiff_read gave and
// the side bytes that it filled. Each case writes a small TIFF with known samples, reads it with side bytes, and
// writes it again with tiff_member_write.
//
// The cases cover strips and tiles, edge tiles whose samples past the image the file keeps, and both byte orders.
// Those samples come as a new value each, as zero throughout, and as the nearest sample of the image.
// They also cover Predictor 2, strips with bytes past their samples, and packed samples of 12 bits with spare row
// bits of 1. Lossless JPEG chunks come in one and two components, and in a DNG 1.0 file with a difference of 32768
// (DNG 1.7.1.0, Compatibility Issue 2).
//
// A DNG layout keeps its raw image in a SubIFD of a preview. An EXIF IFD
// chains after the raw image, and a stack has two pages. A PackBits file, a stack whose second page is PackBits, and a
// file whose strips share bytes read, but keep no side bytes. A changed sample gives another file. Side bytes cut short
// give an error and no file.
//
// Deflate chunks come as zlib 1.3.1 writes them, under its defaults or under settings that change from chunk to
// chunk. They also come under the old code 32946, and in a stack. A file of stored blocks that zlib does not write
// reads, but keeps no side bytes.
//
// Overviews chain after a page as GDAL writes them for a cloud-optimized GeoTIFF. The first is the mean of 2 by 2 of
// the page, each later one the mean of 3 by 3 of the one above. A GDAL_NODATA of "0" leaves zeros out of the means. The
// side bytes derive each overview its rule gives, up to the first one off its rule. A no-data text that is no integer,
// or strips of an odd count of rows, derive none.
//
//     utils/test/includes/formats/tiff/tiff_bridge_check.sh
#include "../../../../../includes/codecs/deflate/deflate.h"
#include "../../../../../includes/codecs/inflate/inflate.h"
#include "../../../../../includes/codecs/zip/zip.h"
#include "../../../../../includes/formats/tiff/tiff.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_FILE_BYTES 65536u
#define CHECK_SAMPLES_MAX 4096u
#define CHECK_CHUNKS_MAX 64u

typedef struct
{
    const char *name;
    unsigned int big_endian;
    unsigned int bits;
    unsigned int compression;
    unsigned int width;
    unsigned int height;
    // a tile's size, or 0 for strips of chunk_height rows
    unsigned int tile;
    unsigned int chunk_height;
    unsigned int predictor;
    // bytes past the samples of each uncompressed strip
    unsigned int tail;
    // a packed row's spare bits set
    unsigned int spare;
    // the components of each lossless JPEG frame: its width is the chunk's over this
    unsigned int components;
    // 1: a preview IFD leads, with the raw image in its SubIFD and a DNGVersion. 2: the same in DNG 1.0.0.0
    unsigned int dng;
    unsigned int exif_after;
    unsigned int pages;
    unsigned int shared;
    unsigned int bridged;
    // the compression of every page past the first, 0 for the first page's
    unsigned int later_compression;
    // The writer of a Deflate chunk's stream. 0: zlib's defaults. 1: zlib settings that change from chunk to chunk.
    // 2: two stored blocks, which zlib 1.3.1 never writes for so few bytes
    unsigned int stream;
    // The samples of a chunk outside the image. 0: a new value each. 1: zero throughout. 2: the nearest sample of the
    // image, as a writer that repeats the edge gives
    unsigned int pad;
    // the overviews after the page, each the mean of 2 by 2 of the page, then of 3 by 3 about (2x, 2y) of the one above
    unsigned int overviews;
    // the overview, from 1, whose first sample is one off its rule, or 0
    unsigned int overview_break;
    // 1: a GDAL_NODATA of "0", and zero samples that the means leave out. 2: a GDAL_NODATA of "nan"
    unsigned int nodata;
    // the overviews the side bytes should derive
    unsigned int derived;
} CheckCase;

static unsigned int check_compression(const CheckCase *one, unsigned int page)
{
    return ((page > 0u) && (one->later_compression != 0u)) ? one->later_compression : one->compression;
}

static const CheckCase s_cases[] = {
    {"strips16", 0u, 16u, 1u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"strips16_be", 1u, 16u, 1u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"tiles16_edge", 0u, 16u, 1u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"tiles16_edge_be", 1u, 16u, 1u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"predictor2", 0u, 16u, 1u, 9u, 7u, 0u, 4u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"predictor2_be", 1u, 16u, 1u, 9u, 7u, 0u, 4u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"strips8_tail", 0u, 8u, 1u, 9u, 7u, 0u, 3u, 1u, 3u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"packed12", 0u, 12u, 1u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"packed12_spare", 1u, 12u, 1u, 9u, 7u, 0u, 3u, 1u, 2u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"packed12_tiles", 0u, 12u, 1u, 21u, 13u, 8u, 0u, 1u, 0u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"ljpeg_tiles", 0u, 16u, 7u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"ljpeg_two_components",
     0u,
     16u,
     7u,
     21u,
     13u,
     8u,
     0u,
     1u,
     0u,
     0u,
     2u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u},
    {"ljpeg_strips12", 1u, 12u, 7u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"dng_subifd", 0u, 16u, 7u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 2u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"dng_10", 0u, 16u, 7u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 2u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"exif_after", 0u, 16u, 1u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 1u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"stack", 1u, 16u, 7u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"packbits", 0u, 16u, 32773u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"shared", 0u, 16u, 1u, 9u, 8u, 0u, 4u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"stack_mixed", 0u, 16u, 1u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 32773u, 0u, 0u, 0u, 0u, 0u, 0u},
    {"deflate_tiles", 1u, 16u, 8u, 21u, 13u, 8u, 0u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
    {"deflate_strips_32946",
     0u,
     8u,
     32946u,
     9u,
     7u,
     0u,
     3u,
     1u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u},
    {"deflate_stack", 0u, 16u, 8u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
    {"deflate_stored", 0u, 16u, 8u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u},
    {"tiles16_pad_zero", 0u, 16u, 1u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u},
    {"tiles16_pad_edge_be",
     1u,
     16u,
     1u,
     21u,
     13u,
     8u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     2u,
     0u,
     0u,
     0u,
     0u},
    {"packed12_tiles_pad_edge",
     0u,
     12u,
     1u,
     21u,
     13u,
     8u,
     0u,
     1u,
     0u,
     1u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     2u,
     0u,
     0u,
     0u,
     0u},
    {"ljpeg_tiles_pad_zero",
     0u,
     16u,
     7u,
     21u,
     13u,
     8u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u},
    {"deflate_tiles_pad_zero",
     1u,
     16u,
     8u,
     21u,
     13u,
     8u,
     0u,
     2u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u},
    {"cog_deflate_nodata",
     0u,
     16u,
     8u,
     21u,
     13u,
     8u,
     0u,
     2u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     1u,
     3u,
     0u,
     1u,
     3u},
    {"cog_tiles_be", 1u, 16u, 1u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 3u, 0u, 0u, 3u},
    {"cog_tiles8", 0u, 8u, 8u, 21u, 13u, 8u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 2u, 0u, 0u, 2u},
    {"cog_second_off", 0u, 16u, 8u, 21u, 13u, 8u, 0u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 3u, 2u, 1u, 1u},
    {"cog_first_off", 0u, 16u, 8u, 21u, 13u, 8u, 0u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 3u, 1u, 1u, 0u},
    {"cog_nodata_nan", 0u, 16u, 8u, 21u, 13u, 8u, 0u, 2u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 2u, 0u, 2u, 0u},
    {"cog_strips_odd", 0u, 16u, 8u, 9u, 7u, 0u, 3u, 1u, 0u, 0u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u}};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_at;
static unsigned char s_out[2u * CHECK_SAMPLES_MAX * 2u];
static unsigned char s_rebuilt[CHECK_FILE_BYTES];
static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static unsigned int s_big;

static void put_word(unsigned long long at, unsigned long long value, unsigned int bytes)
{
    for (unsigned int place = 0u; place < bytes; place += 1u)
    {
        const unsigned int shift = s_big ? (8u * (bytes - 1u - place)) : (8u * place);
        s_file[at + place] = (unsigned char)((value >> shift) & 0xFFULL);
    }
}

// The sample at (x, y) of page `page`, spread over the bits, with a 32768 step in the first row where it fits. A case
// with a no-data value of 0 holds zeros too
static unsigned int check_sample(const CheckCase *one, unsigned int page, unsigned int x, unsigned int y)
{
    const unsigned int mask = (1u << one->bits) - 1u;
    if ((one->nodata == 1u) && (((x + (2u * y)) % 7u) == 0u))
    {
        return 0u;
    }
    if (one->shared != 0u)
    {
        y %= one->chunk_height;
    }
    if ((one->bits == 16u) && (y == 0u) && (x < 2u))
    {
        return (x == 0u) ? 0x0000u : 0x8000u;
    }
    unsigned long long spread = ((unsigned long long)x * 37ULL) + ((unsigned long long)y * 101ULL) + (page * 7ULL);
    spread = (spread * 2654435761ULL) >> 9u;
    return (unsigned int)(spread & mask);
}

// The overview that put_raw writes in place of the page where s_level_on is 1: its sides and samples in C order
static unsigned int s_level[CHECK_SAMPLES_MAX];
static unsigned int s_level_width;
static unsigned int s_level_height;
static unsigned int s_level_on;

static unsigned int image_width(const CheckCase *one)
{
    return (s_level_on != 0u) ? s_level_width : one->width;
}

static unsigned int image_height(const CheckCase *one)
{
    return (s_level_on != 0u) ? s_level_height : one->height;
}

static unsigned int image_sample(const CheckCase *one, unsigned int page, unsigned int x, unsigned int y)
{
    return (s_level_on != 0u) ? s_level[(y * s_level_width) + x] : check_sample(one, page, x, y);
}

// Overview `level`, from 1, into s_level from the image above it. The first takes the mean of rows 2y..2y+1 and
// columns 2x..2x+1 of the page. Each later one takes rows 2y-1..2y+1 and columns 2x-1..2x+1 of the one above. The
// image cuts each window, which leaves out zeros where the case has a no-data value of 0. Each mean rounds half up
static void make_level(const CheckCase *one, unsigned int level)
{
    static unsigned int above[CHECK_SAMPLES_MAX];
    const unsigned int width = (level == 1u) ? one->width : s_level_width;
    const unsigned int height = (level == 1u) ? one->height : s_level_height;
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        above[at] = (level == 1u) ? check_sample(one, 0u, at % width, at / width) : s_level[at];
    }
    s_level_width = (width + 1u) / 2u;
    s_level_height = (height + 1u) / 2u;
    const unsigned int before = (level == 1u) ? 0u : 1u;
    for (unsigned int y = 0u; y < s_level_height; y += 1u)
    {
        for (unsigned int x = 0u; x < s_level_width; x += 1u)
        {
            unsigned long long sum = 0ULL;
            unsigned long long count = 0ULL;
            for (unsigned int row = ((2u * y) >= before) ? ((2u * y) - before) : 0u;
                 (row <= ((2u * y) + 1u)) && (row < height); row += 1u)
            {
                for (unsigned int column = ((2u * x) >= before) ? ((2u * x) - before) : 0u;
                     (column <= ((2u * x) + 1u)) && (column < width); column += 1u)
                {
                    const unsigned int value = above[(row * width) + column];
                    if ((one->nodata == 1u) && (value == 0u))
                    {
                        continue;
                    }
                    sum += value;
                    count += 1ULL;
                }
            }
            s_level[(y * s_level_width) + x] = (count == 0ULL) ? 0u : (unsigned int)((sum + (count / 2ULL)) / count);
        }
    }
    if (one->overview_break == level)
    {
        s_level[0] ^= 1u;
    }
}

// The sample at (x, y) of a chunk outside the image, which only the file holds. `index` counts such samples in the
// chunk
static unsigned int check_padding(const CheckCase *one, unsigned int page, unsigned int x, unsigned int y,
                                  unsigned int index)
{
    if (one->pad == 1u)
    {
        return 0u;
    }
    if (one->pad == 2u)
    {
        return image_sample(one, page, (x < image_width(one)) ? x : (image_width(one) - 1u),
                            (y < image_height(one)) ? y : (image_height(one) - 1u));
    }
    return (0x1234u + (index * 291u)) & ((1u << one->bits) - 1u);
}

typedef struct
{
    unsigned char *out;
    unsigned long long at;
    unsigned int pending;
    unsigned int pending_bits;
} CheckBits;

static void check_bits(CheckBits *bits, unsigned int value, unsigned int count)
{
    for (unsigned int taken = count; taken > 0u; taken -= 1u)
    {
        bits->pending = (bits->pending << 1u) | ((value >> (taken - 1u)) & 1u);
        bits->pending_bits += 1u;
        if (bits->pending_bits == 8u)
        {
            bits->out[bits->at] = (unsigned char)bits->pending;
            bits->at += 1ULL;
            if (bits->pending == 0xFFu)
            {
                bits->out[bits->at] = 0u;
                bits->at += 1ULL;
            }
            bits->pending = 0u;
            bits->pending_bits = 0u;
        }
    }
}

static void check_bytes(CheckBits *bits, const unsigned char *bytes, unsigned int count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bits->out + bits->at, .src = bytes, .bytes = count);
    bits->at += count;
}

// The samples as one lossless JPEG frame (T.81 Annex H): SOI, DHT, SOF3, SOS with predictor 1, the differences,
// 1-bits to the byte and EOI. A frame row holds `columns` samples, the components side by side. Category 16 takes 16
// extra bits in a DNG 1.0 file. Returns its bytes
static unsigned long long check_frame(const CheckCase *one, const unsigned int *samples, unsigned int columns,
                                      unsigned int rows, unsigned char *out)
{
    const unsigned int components = one->components;
    const unsigned int precision = one->bits;
    CheckBits bits = {out, 0ULL, 0u, 0u};
    static const unsigned char start[2] = {0xFFu, 0xD8u};
    check_bytes(&bits, start, 2u);
    unsigned char table[4u + 1u + 16u + 17u] = {0xFFu, 0xC4u, 0u, 2u + 1u + 16u + 17u, 0u};
    table[4u + 1u + 4u] = 17u;
    for (unsigned int category = 0u; category <= 16u; category += 1u)
    {
        table[4u + 1u + 16u + category] = (unsigned char)category;
    }
    check_bytes(&bits, table, EMBED_SIZEOF(table));
    const unsigned int frame_width = columns / components;
    unsigned char frame[4u + 6u + 6u] = {0xFFu,
                                         0xC3u,
                                         0u,
                                         (unsigned char)(8u + (3u * components)),
                                         (unsigned char)precision,
                                         (unsigned char)(rows >> 8u),
                                         (unsigned char)rows,
                                         (unsigned char)(frame_width >> 8u),
                                         (unsigned char)frame_width,
                                         (unsigned char)components,
                                         1u,
                                         0x11u,
                                         0u,
                                         2u,
                                         0x11u,
                                         0u};
    check_bytes(&bits, frame, 10u + (3u * components));
    unsigned char scan[4u + 1u + 4u + 3u] = {
        0xFFu, 0xDAu, 0u, (unsigned char)(6u + (2u * components)), (unsigned char)components, 1u, 0u, 2u, 0u};
    scan[5u + (2u * components)] = 1u;
    scan[6u + (2u * components)] = 0u;
    scan[7u + (2u * components)] = 0u;
    check_bytes(&bits, scan, 8u + (2u * components));
    for (unsigned int index = 0u; index < (rows * columns); index += 1u)
    {
        const unsigned int column = index % columns;
        const long word = (long)samples[index];
        // each component predicts from its own samples: from the left, or from above at a row's start
        long predicted = 0L;
        if (index < components)
        {
            predicted = 1L << (precision - 1u);
        }
        else if (column < components)
        {
            predicted = (long)samples[index - columns];
        }
        else
        {
            predicted = (long)samples[index - components];
        }
        long difference = (word - predicted) & 0xFFFFL;
        difference = (difference >= 32768L) ? (difference - 65536L) : difference;
        const unsigned long magnitude = (unsigned long)((difference < 0L) ? -difference : difference);
        unsigned int category = 0u;
        while ((magnitude >> category) != 0UL)
        {
            category += 1u;
        }
        check_bits(&bits, category, 5u);
        if ((category != 0u) && ((category != 16u) || (one->dng == 2u)))
        {
            const long written = (difference < 0L) ? (difference + (1L << category) - 1L) : difference;
            check_bits(&bits, (unsigned int)written, category);
        }
    }
    while (bits.pending_bits != 0u)
    {
        check_bits(&bits, 1u, 1u);
    }
    static const unsigned char end[2] = {0xFFu, 0xD9u};
    check_bytes(&bits, end, 2u);
    return bits.at;
}

// The chunk's `data` bytes as a zlib stream into `out`. The chunk's index picks its zlib settings where they change
// from chunk to chunk. Returns the bytes
static unsigned long long check_deflated(const CheckCase *one, unsigned int index, const unsigned char *raw,
                                         unsigned long long data, unsigned char *out, unsigned long long capacity)
{
    unsigned long long put = 0ULL;
    if (one->stream == 2u)
    {
        // the header of a stream at level 0, then two stored blocks, the second the last
        out[0] = 0x78u;
        out[1] = 0x01u;
        put = 2ULL;
        const unsigned long long half = data / 2ULL;
        for (unsigned int block = 0u; block < 2u; block += 1u)
        {
            const unsigned long long from = (block == 0u) ? 0ULL : half;
            const unsigned long long length = (block == 0u) ? half : (data - half);
            out[put] = (unsigned char)block;
            out[put + 1ULL] = (unsigned char)(length & 0xFFULL);
            out[put + 2ULL] = (unsigned char)((length >> 8u) & 0xFFULL);
            out[put + 3ULL] = (unsigned char)(~length & 0xFFULL);
            out[put + 4ULL] = (unsigned char)((~length >> 8u) & 0xFFULL);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[put + 5ULL], .src = &raw[from], .bytes = length);
            put += 5ULL + length;
        }
        const unsigned long long adler = zip_adler32(raw, data);
        for (unsigned int place = 0u; place < 4u; place += 1u)
        {
            out[put + place] = (unsigned char)((adler >> (24u - (8u * place))) & 0xFFULL);
        }
        put += 4ULL;
    }
    else
    {
        DeflateZlibRecipe recipe = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT};
        if (one->stream == 1u)
        {
            recipe = (DeflateZlibRecipe){1u + (index % 9u), 1u + ((index * 4u) % 9u), 9u + (index % 7u), index % 5u};
        }
        const DeflateZlibRequest request = {raw, data, out, capacity, EMBED_NULL, 0ULL, recipe};
        const long long written = deflate_zlib_encode(&request);
        put = (written > 0LL) ? (unsigned long long)written : 0ULL;
    }
    return put;
}

// The chunk at (across, down) of page `page` into the file at s_at, under the case's compression. Returns its bytes
static unsigned long long put_chunk(const CheckCase *one, unsigned int page, unsigned int across, unsigned int down)
{
    const unsigned int chunk_width = (one->tile != 0u) ? one->tile : image_width(one);
    const unsigned int chunk_height = (one->tile != 0u) ? one->tile : one->chunk_height;
    const unsigned int top = down * chunk_height;
    const unsigned int left = across * chunk_width;
    // a strip ends at the image's last row; a tile keeps its whole size
    const unsigned int rows =
        ((one->tile == 0u) && ((top + chunk_height) > image_height(one))) ? (image_height(one) - top) : chunk_height;
    unsigned int samples[CHECK_SAMPLES_MAX];
    unsigned int padding = 0u;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        for (unsigned int column = 0u; column < chunk_width; column += 1u)
        {
            const unsigned int x = left + column;
            const unsigned int y = top + row;
            const unsigned int inside = (x < image_width(one)) && (y < image_height(one));
            samples[(row * chunk_width) + column] =
                inside ? image_sample(one, page, x, y) : check_padding(one, page, x, y, padding);
            padding += inside ? 0u : 1u;
        }
    }
    const unsigned long long at = s_at;
    if (check_compression(one, page) == 7u)
    {
        return check_frame(one, samples, chunk_width, rows, &s_file[at]);
    }
    if ((one->bits == 12u))
    {
        const unsigned int row_bytes = ((chunk_width * 12u) + 7u) / 8u;
        for (unsigned int row = 0u; row < rows; row += 1u)
        {
            CheckBits bits = {&s_file[at + (row * row_bytes)], 0ULL, 0u, 0u};
            for (unsigned int column = 0u; column < chunk_width; column += 1u)
            {
                const unsigned int value = samples[(row * chunk_width) + column];
                for (unsigned int bit = 12u; bit > 0u; bit -= 1u)
                {
                    bits.pending = (bits.pending << 1u) | ((value >> (bit - 1u)) & 1u);
                    bits.pending_bits += 1u;
                    if (bits.pending_bits == 8u)
                    {
                        bits.out[bits.at] = (unsigned char)bits.pending;
                        bits.at += 1ULL;
                        bits.pending = 0u;
                        bits.pending_bits = 0u;
                    }
                }
            }
            if (bits.pending_bits != 0u)
            {
                const unsigned int spare = 8u - bits.pending_bits;
                const unsigned int fill = (one->spare != 0u) ? (((row * 5u) + 1u) & ((1u << spare) - 1u)) : 0u;
                bits.out[bits.at] = (unsigned char)((bits.pending << spare) | fill);
            }
        }
        const unsigned long long written = (unsigned long long)rows * row_bytes;
        for (unsigned int extra = 0u; extra < one->tail; extra += 1u)
        {
            s_file[at + written + extra] = (unsigned char)(0xE0u + extra);
        }
        return written + one->tail;
    }
    const unsigned int element_bytes = one->bits / 8u;
    unsigned char raw[2u * CHECK_SAMPLES_MAX];
    for (unsigned int index = 0u; index < (rows * chunk_width); index += 1u)
    {
        unsigned int value = samples[index];
        if ((one->predictor == 2u) && ((index % chunk_width) != 0u))
        {
            value = (value - samples[index - 1u]) & ((1u << one->bits) - 1u);
        }
        for (unsigned int place = 0u; place < element_bytes; place += 1u)
        {
            const unsigned int shift = one->big_endian ? (8u * (element_bytes - 1u - place)) : (8u * place);
            raw[(index * element_bytes) + place] = (unsigned char)((value >> shift) & 0xFFu);
        }
    }
    const unsigned long long data = (unsigned long long)rows * chunk_width * element_bytes;
    if ((check_compression(one, page) == 8u) || (check_compression(one, page) == 32946u))
    {
        return check_deflated(one, (page * 7u) + (down * 3u) + across, raw, data, &s_file[at], CHECK_FILE_BYTES - at);
    }
    if (check_compression(one, page) == 32773u)
    {
        // literal runs of at most 128 bytes, each after its count less 1
        unsigned long long put = 0ULL;
        for (unsigned long long from = 0ULL; from < data; from += 128ULL)
        {
            const unsigned long long run = ((data - from) < 128ULL) ? (data - from) : 128ULL;
            s_file[at + put] = (unsigned char)(run - 1ULL);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_file[at + put + 1ULL], .src = &raw[from], .bytes = run);
            put += run + 1ULL;
        }
        return put;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_file[at], .src = raw, .bytes = data);
    for (unsigned int extra = 0u; extra < one->tail; extra += 1u)
    {
        s_file[at + data + extra] = (unsigned char)(0xE0u + extra);
    }
    return data + one->tail;
}

typedef struct
{
    unsigned int tag;
    unsigned int type;
    unsigned int count;
    unsigned long long value;
} CheckEntry;

static unsigned int check_type_bytes(unsigned int type)
{
    return (type == 3u) ? 2u : (((type == 1u) || (type == 2u)) ? 1u : 4u);
}

// An IFD of the entries, sorted by tag, at s_at. A value too wide for the entry sits at `values`, the place
// `value` names. Returns where the IFD's next offset sits
static unsigned long long put_ifd(const CheckEntry *entries, unsigned int count, unsigned long long *ifd_at)
{
    *ifd_at = s_at;
    put_word(s_at, count, 2u);
    unsigned long long entry = s_at + 2ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        put_word(entry, entries[at].tag, 2u);
        put_word(entry + 2ULL, entries[at].type, 2u);
        put_word(entry + 4ULL, entries[at].count, 4u);
        if ((entries[at].count * check_type_bytes(entries[at].type)) > 4u)
        {
            put_word(entry + 8ULL, entries[at].value, 4u);
        }
        else if ((entries[at].type == 1u) || (entries[at].type == 2u))
        {
            // bytes and text inline, in order whatever the byte order
            for (unsigned int place = 0u; place < 4u; place += 1u)
            {
                s_file[entry + 8ULL + place] = (unsigned char)((entries[at].value >> (8u * place)) & 0xFFULL);
            }
        }
        else
        {
            put_word(entry + 8ULL, 0ULL, 4u);
            put_word(entry + 8ULL, entries[at].value, check_type_bytes(entries[at].type));
        }
        entry += 12ULL;
    }
    put_word(entry, 0ULL, 4u);
    s_at = entry + 4ULL;
    return entry;
}

// The raw image of page `page`: its chunks, the offsets and byte counts, then its IFD. Returns where the IFD's next
// offset sits, and the IFD's place in `ifd_at`
static unsigned long long put_raw(const CheckCase *one, unsigned int page, unsigned long long *ifd_at)
{
    const unsigned int chunk_width = (one->tile != 0u) ? one->tile : image_width(one);
    const unsigned int chunk_height = (one->tile != 0u) ? one->tile : one->chunk_height;
    const unsigned int across = (image_width(one) + chunk_width - 1u) / chunk_width;
    const unsigned int down = (image_height(one) + chunk_height - 1u) / chunk_height;
    unsigned long long offsets[CHECK_CHUNKS_MAX];
    unsigned long long counts[CHECK_CHUNKS_MAX];
    for (unsigned int chunk = 0u; chunk < (across * down); chunk += 1u)
    {
        if ((one->shared != 0u) && (chunk > 0u))
        {
            offsets[chunk] = offsets[0];
            counts[chunk] = counts[0];
            continue;
        }
        offsets[chunk] = s_at;
        counts[chunk] = put_chunk(one, page, chunk % across, chunk / across);
        s_at += counts[chunk];
        s_at += s_at & 1ULL;
    }
    const unsigned long long offsets_at = s_at;
    for (unsigned int chunk = 0u; chunk < (across * down); chunk += 1u)
    {
        put_word(offsets_at + (4ULL * chunk), offsets[chunk], 4u);
        put_word(offsets_at + (4ULL * ((across * down) + chunk)), counts[chunk], 4u);
    }
    s_at = offsets_at + (8ULL * across * down);
    const unsigned int chunks = across * down;
    const unsigned long long offsets_value = (chunks == 1u) ? offsets[0] : offsets_at;
    const unsigned long long counts_value = (chunks == 1u) ? counts[0] : (offsets_at + (4ULL * chunks));
    CheckEntry entries[17];
    unsigned int count = 0u;
    // an overview is a reduced-resolution image, NewSubfileType bit 0
    if ((one->dng != 0u) || (s_level_on != 0u))
    {
        entries[count++] = (CheckEntry){254u, 4u, 1u, s_level_on};
    }
    entries[count++] = (CheckEntry){256u, 3u, 1u, image_width(one)};
    entries[count++] = (CheckEntry){257u, 3u, 1u, image_height(one)};
    entries[count++] = (CheckEntry){258u, 3u, 1u, one->bits};
    entries[count++] = (CheckEntry){259u, 3u, 1u, check_compression(one, page)};
    entries[count++] = (CheckEntry){262u, 3u, 1u, 1u};
    if (one->tile == 0u)
    {
        entries[count++] = (CheckEntry){273u, 4u, chunks, offsets_value};
    }
    entries[count++] = (CheckEntry){277u, 3u, 1u, 1u};
    if (one->tile == 0u)
    {
        entries[count++] = (CheckEntry){278u, 3u, 1u, one->chunk_height};
        entries[count++] = (CheckEntry){279u, 4u, chunks, counts_value};
    }
    if (one->predictor != 1u)
    {
        entries[count++] = (CheckEntry){317u, 3u, 1u, one->predictor};
    }
    if (one->tile != 0u)
    {
        entries[count++] = (CheckEntry){322u, 3u, 1u, one->tile};
        entries[count++] = (CheckEntry){323u, 3u, 1u, one->tile};
        entries[count++] = (CheckEntry){324u, 4u, chunks, offsets_value};
        entries[count++] = (CheckEntry){325u, 4u, chunks, counts_value};
    }
    // GDAL keeps the no-data value as text: "0" and its terminator, or "nan" and its terminator
    if ((s_level_on == 0u) && (one->nodata == 1u))
    {
        entries[count++] = (CheckEntry){42113u, 2u, 2u, 0x30u};
    }
    if ((s_level_on == 0u) && (one->nodata == 2u))
    {
        entries[count++] = (CheckEntry){42113u, 2u, 4u, 0x6E616EULL};
    }
    return put_ifd(entries, count, ifd_at);
}

static long long check_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    return platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got) ? (long long)got : -1LL;
}

static long long check_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
}

static void check_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
}

// a LEB128 number at `*at` in `bytes`, and `*at` past it
static unsigned long long side_number(const unsigned char *bytes, unsigned long long *at)
{
    unsigned long long value = 0ULL;
    for (unsigned int shift = 0u; shift < 64u; shift += 7u)
    {
        const unsigned long long byte = bytes[*at];
        *at += 1ULL;
        value |= (byte & 0x7FULL) << shift;
        if ((byte & 0x80ULL) == 0ULL)
        {
            break;
        }
    }
    return value;
}

// The count of derived pages that a whole leaf's side bytes hold. The table of holes comes first, then the file less
// them, then the head of the derived pages (tiff_derived.c), where the stored word names one
static unsigned int side_derived(const EngineSideBytes *side)
{
    if ((side->pixel_stored[0] & TIFF_STORED_DERIVED) == 0ULL)
    {
        return 0u;
    }
    const unsigned char *const bytes = side->bytes + side->byte_start[0];
    unsigned long long at = 0ULL;
    const unsigned long long holes = side_number(bytes, &at);
    unsigned long long held = 0ULL;
    for (unsigned long long hole = 0ULL; hole < holes; hole += 1ULL)
    {
        (void)side_number(bytes, &at);
        held += side_number(bytes, &at);
    }
    at += side->member_bytes[0] - held;
    return (unsigned int)side_number(bytes, &at);
}

// the whole file: its header, a DNG preview where the case has one, the raw pages and an EXIF IFD where it has one
static void put_file(const CheckCase *one)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_file, .bytes = EMBED_SIZEOF(s_file), .val = 0);
    s_big = one->big_endian;
    s_file[0] = one->big_endian ? 'M' : 'I';
    s_file[1] = s_file[0];
    put_word(2ULL, 42ULL, 2u);
    s_at = 8ULL;
    unsigned long long link = 4ULL;
    if (one->dng != 0u)
    {
        unsigned long long raw_ifd = 0ULL;
        (void)put_raw(one, 0u, &raw_ifd);
        const unsigned long long preview_data = s_at;
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            s_file[s_at + at] = (unsigned char)(0x40u + at);
        }
        s_at += 4ULL;
        const unsigned long long version = (one->dng == 2u) ? 0x00000001ULL : 0x00000401ULL;
        const CheckEntry entries[] = {{254u, 4u, 1u, 1u},           {256u, 3u, 1u, 2u},      {257u, 3u, 1u, 2u},
                                      {258u, 3u, 1u, 8u},           {259u, 3u, 1u, 1u},      {262u, 3u, 1u, 1u},
                                      {273u, 4u, 1u, preview_data}, {277u, 3u, 1u, 1u},      {278u, 3u, 1u, 2u},
                                      {279u, 4u, 1u, 4u},           {330u, 4u, 1u, raw_ifd}, {50706u, 1u, 4u, version}};
        unsigned long long preview_ifd = 0ULL;
        (void)put_ifd(entries, EMBED_SIZEOF(entries) / EMBED_SIZEOF(entries[0]), &preview_ifd);
        put_word(link, preview_ifd, 4u);
        return;
    }
    for (unsigned int page = 0u; page < one->pages; page += 1u)
    {
        unsigned long long ifd = 0ULL;
        const unsigned long long next_at = put_raw(one, page, &ifd);
        put_word(link, ifd, 4u);
        link = next_at;
    }
    // the overviews chain after the page, each made from the one above
    for (unsigned int level = 1u; level <= one->overviews; level += 1u)
    {
        make_level(one, level);
        s_level_on = 1u;
        unsigned long long ifd = 0ULL;
        const unsigned long long next_at = put_raw(one, 0u, &ifd);
        s_level_on = 0u;
        put_word(link, ifd, 4u);
        link = next_at;
    }
    if (one->exif_after != 0u)
    {
        const CheckEntry entries[] = {{34855u, 3u, 1u, 200u}, {36864u, 7u, 4u, 0x31323230ULL}};
        unsigned long long ifd = 0ULL;
        (void)put_ifd(entries, 2u, &ifd);
        put_word(link, ifd, 4u);
    }
}

static void check_case(const CheckCase *one, const char *folder)
{
    put_file(one);
    char path[512];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, one->name);
    mmgr_line_put(&line, ".tif");
    (void)mmgr_line_finish(&line);
    if (!platform_file_written(path, s_file, s_at))
    {
        check_line(one->name, "the file was not written", 0);
        return;
    }
    EngineIngestTools tools;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tools, .bytes = EMBED_SIZEOF(tools), .val = 0);
    tools.read = check_read;
    tools.size = check_size;
    tools.decode[ENGINE_CODEC_ZLIB] = inflate_zlib_decode;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, EMBED_NULL, &tools, &extent, &error};
    const long described = tiff_describe(&describe);
    const unsigned int rank = (one->pages > 1u) ? 3u : 2u;
    check_line(one->name, "the describe gives the raw image's size",
               (described == 0L) && (extent.rank == rank) && (extent.sizes[rank - 2u] == one->height) &&
                   (extent.sizes[rank - 1u] == one->width));
    if (described != 0L)
    {
        return;
    }
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    const EngineArrayRead read = {path,  EMBED_NULL,          &tools, &extent, 0ULL, extent.sizes[0],
                                  s_out, EMBED_SIZEOF(s_out), &side,  &error};
    const long long got = tiff_read(&read);
    const unsigned int element_bytes = (one->bits > 8u) ? 2u : 1u;
    const unsigned int per_page = one->width * one->height;
    unsigned int same = (got == (long long)(element_bytes * per_page * one->pages)) ? 1u : 0u;
    for (unsigned int at = 0u; (same != 0u) && (at < (per_page * one->pages)); at += 1u)
    {
        const unsigned int page = at / per_page;
        const unsigned int x = (at % per_page) % one->width;
        const unsigned int y = (at % per_page) / one->width;
        const unsigned int word = (element_bytes == 1u)
                                      ? s_out[at]
                                      : ((unsigned int)s_out[2u * at] | ((unsigned int)s_out[(2u * at) + 1u] << 8u));
        same = (word == check_sample(one, page, x, y)) ? 1u : 0u;
    }
    check_line(one->name, "the read gives every sample", same != 0u);
    check_line(one->name,
               (one->bridged != 0u) ? "the read fills side bytes of one leaf" : "the read keeps no side bytes",
               side.leaves == one->bridged);
    if ((one->bridged == 0u) || (side.leaves != 1ULL) || (got < 0LL))
    {
        check_side_release(&side);
        return;
    }
    check_line(one->name, "the side bytes hold the file's bytes and CRC-32",
               (side.member_bytes[0] == s_at) && (side.member_crc[0] == zip_crc32(s_file, s_at)));
    if (one->overviews != 0u)
    {
        check_line(one->name,
                   (one->derived != 0u) ? "the side bytes derive the overviews that their rules give"
                                        : "the side bytes derive no overview",
                   side_derived(&side) == one->derived);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rebuilt, .bytes = EMBED_SIZEOF(s_rebuilt), .val = 0xCC);
    const long long written =
        tiff_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    check_line(one->name, "the bridge writes the file back byte for byte",
               (written == (long long)s_at) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_file, .bytes = s_at) == 0));
    // the array feeds the file: a sample one higher gives another file, or a stream that does not replay
    s_out[element_bytes * (one->width + 1u)] ^= 1u;
    const long long changed =
        tiff_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    check_line(one->name, "a changed sample gives another file",
               (changed < 0LL) ||
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rebuilt, .other = s_file, .bytes = s_at) != 0));
    s_out[element_bytes * (one->width + 1u)] ^= 1u;
    side.byte_start[1] -= 1ULL;
    const long long cut =
        tiff_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    side.byte_start[1] += 1ULL;
    check_line(one->name, "side bytes cut short give an error", cut < 0LL);
    // the stored word names the head of the derived pages: one that names it wrongly reads the parts out of place
    side.pixel_stored[0] ^= TIFF_STORED_DERIVED;
    const long long misnamed =
        tiff_member_write(&side, 0ULL, s_out, (unsigned long long)got, s_rebuilt, EMBED_SIZEOF(s_rebuilt), &error);
    side.pixel_stored[0] ^= TIFF_STORED_DERIVED;
    check_line(one->name, "a stored word that names derived pages wrongly gives an error", misnamed < 0LL);
    check_side_release(&side);
}

// A table of two holes in a file of 200 bytes. Its first gap is 150 bytes and its second hole 150, and so the set keeps
// 50 bytes. The gap fits the file and passes the kept bytes. The writer once read on past the set
static void check_long_gap(void)
{
    // the count, then each hole's gap and bytes, 7 bits a byte with the low bits first
    static unsigned char bytes[400] = {2u, 0x96u, 1u, 0u, 0u, 0x96u, 1u};
    for (unsigned int at = 7u; at < EMBED_SIZEOF(bytes); at += 1u)
    {
        bytes[at] = 0x77u;
    }
    char names[1] = {'f'};
    unsigned long long pixel_at[1] = {0ULL};
    unsigned long long pixel_stored[1] = {0ULL};
    unsigned long long byte_start[2] = {0ULL, 57ULL};
    unsigned long long name_start[2] = {0ULL, 1ULL};
    unsigned long long member_crc[1] = {0ULL};
    unsigned long long member_bytes[1] = {200ULL};
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    side.leaves = 1ULL;
    side.pixel_at = pixel_at;
    side.pixel_stored = pixel_stored;
    side.byte_start = byte_start;
    side.bytes = bytes;
    side.name_start = name_start;
    side.names = names;
    side.member_crc = member_crc;
    side.member_bytes = member_bytes;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rebuilt, .bytes = EMBED_SIZEOF(s_rebuilt), .val = 0xCC);
    const long long written = tiff_member_write(&side, 0ULL, s_out, 1ULL, s_rebuilt, 200ULL, &error);
    unsigned int kept = 1u;
    for (unsigned int at = 50u; at < EMBED_SIZEOF(s_rebuilt); at += 1u)
    {
        kept &= (s_rebuilt[at] == 0xCCu) ? 1u : 0u;
    }
    check_line("gap", "a gap past the kept bytes gives an error, and no byte from past the set",
               (written < 0LL) && (kept != 0u));

    // the row `layout_row` of the model (Bridge.lean): 10 bytes with holes at 2 and 7. The bytes are no TIFF, and so
    // the writer refuses them, after its layout
    static const unsigned char row[11] = {2u, 2u, 3u, 2u, 1u, 0u, 1u, 5u, 6u, 8u, 9u};
    static const unsigned char laid[10] = {0u, 1u, 0u, 0u, 0u, 5u, 6u, 0u, 8u, 9u};
    for (unsigned int at = 0u; at < EMBED_SIZEOF(row); at += 1u)
    {
        bytes[at] = row[at];
    }
    byte_start[1] = EMBED_SIZEOF(row);
    member_bytes[0] = EMBED_SIZEOF(laid);
    const long long refused = tiff_member_write(&side, 0ULL, s_out, 1ULL, s_rebuilt, EMBED_SIZEOF(laid), &error);
    unsigned int same = 1u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(laid); at += 1u)
    {
        same &= (s_rebuilt[at] == laid[at]) ? 1u : 0u;
    }
    check_line("gap", "the kept bytes lie around zeros in the holes, as in the model", (refused < 0LL) && (same != 0u));
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: tiff_bridge_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_cases) / EMBED_SIZEOF(s_cases[0])); at += 1u)
    {
        check_case(&s_cases[at], words[1]);
    }
    check_long_gap();
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  tiff_bridge_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
