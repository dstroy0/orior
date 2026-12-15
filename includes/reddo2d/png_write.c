// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write.c: the write of a PNG file. The rows go into one cell of the temporary tier as RGBA, each after its
// filter's byte. The filters go on in place from the last row to the first, and each row from its last byte. Thus the
// bytes that a filter reads are still as the raster gave them. Deflate then writes the rows into the file.
//
// The cell is the cell of the read (png.c): one cell of this call, which it gives back before it returns
#include "png_write.h"
#include "../codecs/deflate/deflate.h"
#include "../codecs/zip/zip.h"
#include "../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

// The signature of the file, and the bytes of the chunks round the rows. They are the IHDR chunk, the frame of the IDAT
// chunk, the zlib header and Adler-32 of the rows, and the IEND chunk
static const unsigned char s_signature[8] = {0x89u, 'P', 'N', 'G', '\r', '\n', 0x1au, '\n'};
#define PNG_WRITE_IHDR 25ULL
#define PNG_WRITE_FRAME 12ULL
#define PNG_WRITE_ZLIB 6ULL
#define PNG_WRITE_IEND 12ULL
#define PNG_WRITE_AROUND (8ULL + PNG_WRITE_IHDR + PNG_WRITE_FRAME + PNG_WRITE_ZLIB + PNG_WRITE_IEND)

// the bytes of a pixel, the filters of the format, and the modulus of Adler-32
#define PNG_WRITE_PIXEL 4u
#define PNG_WRITE_FILTERS 5u
#define PNG_WRITE_ADLER 65521u

// the most bytes that Adler-32 adds before its sums pass a 64-bit word
#define PNG_WRITE_ADLER_RUN 1048576ULL

typedef struct
{
    unsigned char *row;
    const unsigned char *prior;
    unsigned int bytes;
    unsigned int filter;
    unsigned int at;
} PngWriteCtx;

// `value` at `out` as a big-endian word
static void png_write_word(unsigned char *out, unsigned int value)
{
    out[0] = (unsigned char)(value >> 24u);
    out[1] = (unsigned char)((value >> 16u) & 0xffu);
    out[2] = (unsigned char)((value >> 8u) & 0xffu);
    out[3] = (unsigned char)(value & 0xffu);
}

// the CRC of the chunk at `chunk`, whose data is `length` bytes, put after its data
static void png_write_crc(unsigned char *chunk, unsigned int length)
{
    // the CRC of a chunk is 32 bits, the low word of the call
    png_write_word(chunk + 8u + length, (unsigned int)zip_crc32(chunk + 4u, 4ULL + length));
}

// the Adler-32 sum of `count` bytes at `bytes`
static unsigned int png_write_adler(const unsigned char *bytes, unsigned long long count)
{
    unsigned long long low = 1ULL;
    unsigned long long high = 0ULL;
    unsigned long long at = 0ULL;
    while (at < count)
    {
        const unsigned long long run_end = ((count - at) > PNG_WRITE_ADLER_RUN) ? (at + PNG_WRITE_ADLER_RUN) : count;
        while (at < run_end)
        {
            low += bytes[at];
            high += low;
            at += 1ULL;
        }
        low %= PNG_WRITE_ADLER;
        high %= PNG_WRITE_ADLER;
    }
    // each sum is below the modulus, which 16 bits hold
    return (unsigned int)((high << 16u) | low);
}

// The prediction of the filter `filter` from the byte to the left, the byte above, and the byte above the left one
static int png_write_predicted(unsigned int filter, int left, int above, int corner)
{
    const int estimate = (left + above) - corner;
    const int to_left = (estimate > left) ? (estimate - left) : (left - estimate);
    const int to_above = (estimate > above) ? (estimate - above) : (above - estimate);
    const int to_corner = (estimate > corner) ? (estimate - corner) : (corner - estimate);
    const int paeth =
        ((to_left <= to_above) && (to_left <= to_corner)) ? left : ((to_above <= to_corner) ? above : corner);
    const int predicted[PNG_WRITE_FILTERS] = {0, left, above, (left + above) / 2, paeth};
    return predicted[filter];
}

// the byte `at` of the row under the filter of `args`, from the row and the row above as the raster gave them
EMBED_INLINE unsigned char png_write_filtered(const PngWriteCtx *args)
{
    const unsigned int at = args->at;
    const int left = (at >= PNG_WRITE_PIXEL) ? args->row[at - PNG_WRITE_PIXEL] : 0;
    const int above = (args->prior != NULL) ? args->prior[at] : 0;
    const int corner = ((args->prior != NULL) && (at >= PNG_WRITE_PIXEL)) ? args->prior[at - PNG_WRITE_PIXEL] : 0;
    // the low byte of the difference is the byte of the format
    return (unsigned char)((args->row[at] - png_write_predicted(args->filter, left, above, corner)) & 0xff);
}

// the sum of the bytes of the row as signed bytes under the filter of `args`
EMBED_INLINE unsigned long long png_write_cost(const PngWriteCtx *args)
{
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < args->bytes; at += 1u)
    {
        const unsigned int byte = EMBED_CALL(png_write_filtered, PngWriteCtx, .row = args->row, .prior = args->prior,
                                             .bytes = args->bytes, .filter = args->filter, .at = at);
        sum += (byte < 128u) ? byte : (256u - byte);
    }
    return sum;
}

// the row of `args` filtered in place by the filter of the least cost, its byte before the row
EMBED_INLINE void png_write_row_filtered(const PngWriteCtx *args)
{
    unsigned int best = 0u;
    unsigned long long best_cost = ~0ULL;
    for (unsigned int filter = 0u; filter < PNG_WRITE_FILTERS; filter += 1u)
    {
        const unsigned long long cost = EMBED_CALL(png_write_cost, PngWriteCtx, .row = args->row, .prior = args->prior,
                                                   .bytes = args->bytes, .filter = filter);
        best = (cost < best_cost) ? filter : best;
        best_cost = (cost < best_cost) ? cost : best_cost;
    }
    for (unsigned int at = args->bytes; at > 0u; at -= 1u)
    {
        args->row[at - 1u] = EMBED_CALL(png_write_filtered, PngWriteCtx, .row = args->row, .prior = args->prior,
                                        .bytes = args->bytes, .filter = best, .at = at - 1u);
    }
    // the filter's byte lies just before the row, in the same cell
    *(args->row - 1) = (unsigned char)best;
}

unsigned long long reddo2d_png_bound(const Reddo2dPngCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > REDDO2D_PNG_SIDE) ||
        (args->height > REDDO2D_PNG_SIDE))
    {
        return 0ULL;
    }
    const unsigned long long rows = (unsigned long long)args->height * (1ULL + (PNG_WRITE_PIXEL * args->width));
    return PNG_WRITE_AROUND + deflate_raw_bound(rows);
}

// the rows of the raster as RGBA at `rows`, each after a byte for its filter
static void png_write_rows_put(const Reddo2dPngCfg *args, unsigned char *rows)
{
    const unsigned long long stride = 1ULL + (PNG_WRITE_PIXEL * args->width);
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const GuiColor *const pixels = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        unsigned char *const row = rows + (y * stride) + 1ULL;
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            const GuiColor pixel = pixels[x];
            row[(x * PNG_WRITE_PIXEL) + 0u] = (unsigned char)((pixel >> 16u) & 0xffu);
            row[(x * PNG_WRITE_PIXEL) + 1u] = (unsigned char)((pixel >> 8u) & 0xffu);
            row[(x * PNG_WRITE_PIXEL) + 2u] = (unsigned char)(pixel & 0xffu);
            row[(x * PNG_WRITE_PIXEL) + 3u] = (unsigned char)(pixel >> 24u);
        }
    }
}

// the signature and the IHDR chunk of the file at `out`
static void png_write_head(const Reddo2dPngCfg *args, unsigned char *out)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_signature, .bytes = sizeof(s_signature));
    unsigned char *const header = out + sizeof(s_signature);
    png_write_word(header, 13u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header + 4u, .src = "IHDR", .bytes = 4u);
    png_write_word(header + 8u, args->width);
    png_write_word(header + 12u, args->height);
    // the bit depth, then RGBA, then the compress, the filters and the order of the format's one way, with no Adam7
    const unsigned char rest[5] = {8u, 6u, 0u, 0u, 0u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header + 16u, .src = rest, .bytes = sizeof(rest));
    png_write_crc(header, 13u);
}

unsigned int reddo2d_png_written(const Reddo2dPngCfg *args)
{
    const unsigned long long bound = reddo2d_png_bound(args);
    if (bound == 0ULL)
    {
        return REDDO2D_RANGE;
    }
    if (args->room < bound)
    {
        return REDDO2D_TOO_LARGE;
    }
    const unsigned long long stride = 1ULL + (PNG_WRITE_PIXEL * args->width);
    const unsigned long long rows_bytes = (unsigned long long)args->height * stride;
    unsigned char *const rows = g_platform_guard->temporary_buf_alloc(rows_bytes, args->owner);
    if (rows == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    png_write_rows_put(args, rows);
    for (unsigned int y = args->height; y > 0u; y -= 1u)
    {
        // a side is at most REDDO2D_PNG_SIDE, and a row's bytes fit 32 bits
        EMBED_CALL(png_write_row_filtered, PngWriteCtx, .row = rows + ((y - 1u) * stride) + 1ULL,
                   .prior = (y > 1u) ? (rows + ((y - 2u) * stride) + 1ULL) : NULL,
                   .bytes = (unsigned int)(stride - 1ULL));
    }
    unsigned char *const out = args->out;
    png_write_head(args, out);
    unsigned char *const data = out + sizeof(s_signature) + PNG_WRITE_IHDR;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = data + 4u, .src = "IDAT", .bytes = 4u);
    data[8] = 0x78u;
    data[9] = 0x01u;
    const unsigned long long deflate_room = bound - PNG_WRITE_AROUND;
    const long long packed = deflate_raw_encode(
        &(EngineBytesRequest){.in = rows, .in_bytes = rows_bytes, .out = data + 10u, .out_capacity = deflate_room});
    const unsigned int adler = png_write_adler(rows, rows_bytes);
    g_platform_guard->buf_release(rows, args->owner);
    if (packed == ENGINE_BYTES_ERROR)
    {
        return REDDO2D_TOO_LARGE;
    }
    // the deflated rows fit the bound, below 2^31 bytes for a side of REDDO2D_PNG_SIDE
    const unsigned int length = (unsigned int)packed + 6u;
    png_write_word(data, length);
    png_write_word(data + 8u + length - 4u, adler);
    png_write_crc(data, length);
    unsigned char *const end = data + PNG_WRITE_FRAME + length;
    png_write_word(end, 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = end + 4u, .src = "IEND", .bytes = 4u);
    png_write_crc(end, 0u);
    *args->size_out = (unsigned long long)(end - out) + PNG_WRITE_IEND;
    return REDDO2D_READ;
}
