// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write.c: the write of a PNG file. Deflate asks for the rows a part at a time, on its threads. The answer is the
// rows of that part as RGBA, each filtered after its filter's byte. The write works in the room that deflate lends it
// and in the file, and takes no cell
#include "png_write.h"
#include "../../codecs/deflate/deflate.h"
#include "../../codecs/zip/zip.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// The signature of the file, and the bytes of the chunks round the rows. They are the IHDR chunk, the frame of the IDAT
// chunk, the zlib header and Adler-32 of the rows, and the IEND chunk
static const unsigned char s_signature[8] = {0x89u, 'P', 'N', 'G', '\r', '\n', 0x1au, '\n'};
#define PNG_WRITE_IHDR 25ULL
#define PNG_WRITE_FRAME 12ULL
#define PNG_WRITE_ZLIB 6ULL
#define PNG_WRITE_IEND 12ULL
#define PNG_WRITE_AROUND (8ULL + PNG_WRITE_IHDR + PNG_WRITE_FRAME + PNG_WRITE_ZLIB + PNG_WRITE_IEND)

// the bytes of a pixel and the filters of the format
#define PNG_WRITE_PIXEL 4u
#define PNG_WRITE_FILTERS 5u

// A row to filter: its bytes and the bytes of the row above, both as the raster gave them, and their count. `out` takes
// the filtered row
typedef struct
{
    const unsigned char *row;
    const unsigned char *prior;
    unsigned char *out;
    unsigned int bytes;
} PngWriteCtx;

// the CRC of the chunk at `chunk`, whose data is `length` bytes, put after its data
static void png_write_crc(unsigned char *chunk, unsigned int length)
{
    // the CRC of a chunk is 32 bits, the low word of the call
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = chunk + 8u + length,
                     .val = (unsigned int)zip_crc32(chunk + 4u, 4ULL + length), .width = MMGR_ENDIAN_32);
}

// The prediction of the filter `filter` from the byte to the left, the byte above, and the byte above the left one.
// Each caller gives a constant filter, and the compiler thus keeps the work of that filter alone
EMBED_INLINE int png_write_predicted(unsigned int filter, int left, int above, int corner)
{
    if (filter < 3u)
    {
        return (filter == 0u) ? 0 : ((filter == 1u) ? left : above);
    }
    if (filter == 3u)
    {
        // both bytes are 0 to 255, and the shift halves their sum
        return (left + above) >> 1;
    }
    const int estimate = (left + above) - corner;
    const int to_left = (estimate > left) ? (estimate - left) : (left - estimate);
    const int to_above = (estimate > above) ? (estimate - above) : (above - estimate);
    const int to_corner = (estimate > corner) ? (estimate - corner) : (corner - estimate);
    const int beside = (to_above <= to_corner) ? above : corner;
    return ((to_left <= to_above) && (to_left <= to_corner)) ? left : beside;
}

// the byte `at` of the row of `args` under the filter `filter`. The first pixel of a row has no byte to its left
EMBED_INLINE unsigned char png_write_filtered(const PngWriteCtx *args, unsigned int filter, unsigned int at,
                                              unsigned int first)
{
    const int left = (first != 0u) ? 0 : args->row[at - PNG_WRITE_PIXEL];
    const int corner = (first != 0u) ? 0 : args->prior[at - PNG_WRITE_PIXEL];
    // the low byte of the difference is the byte of the format
    return (unsigned char)((args->row[at] - png_write_predicted(filter, left, args->prior[at], corner)) & 0xff);
}

// the filtered byte as a signed byte, without its sign
EMBED_INLINE unsigned int png_write_size(unsigned int byte)
{
    return (byte < 128u) ? byte : (256u - byte);
}

// The sum of the bytes of the row as signed bytes under the filter `filter`. The bytes of a row are at most four times
// REDDO2D_PNG_SIDE, and their sum fits 32 bits
EMBED_INLINE unsigned int png_write_cost(const PngWriteCtx *args, unsigned int filter)
{
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < PNG_WRITE_PIXEL; at += 1u)
    {
        sum += png_write_size(png_write_filtered(args, filter, at, 1u));
    }
    for (unsigned int at = PNG_WRITE_PIXEL; at < args->bytes; at += 1u)
    {
        sum += png_write_size(png_write_filtered(args, filter, at, 0u));
    }
    return sum;
}

// the row of `args` under the filter `filter` into its room
EMBED_INLINE void png_write_row_put(const PngWriteCtx *given, unsigned int filter)
{
    // A store of a byte can change any object that a pointer reaches. This copy is out of its reach, and the loop thus
    // reads each pointer once
    const PngWriteCtx kept = *given;
    const PngWriteCtx *const args = &kept;
    for (unsigned int at = 0u; at < PNG_WRITE_PIXEL; at += 1u)
    {
        args->out[at] = png_write_filtered(args, filter, at, 1u);
    }
    for (unsigned int at = PNG_WRITE_PIXEL; at < args->bytes; at += 1u)
    {
        args->out[at] = png_write_filtered(args, filter, at, 0u);
    }
}

// the cost of the filter `filter` of the row of `args`, one loop for each filter
static unsigned int png_write_filter_cost(const PngWriteCtx *args, unsigned int filter)
{
    switch (filter)
    {
    case 0u:
        return png_write_cost(args, 0u);
    case 1u:
        return png_write_cost(args, 1u);
    case 2u:
        return png_write_cost(args, 2u);
    case 3u:
        return png_write_cost(args, 3u);
    default:
        return png_write_cost(args, 4u);
    }
}

// the row of `args` filtered by the filter of the least cost, and the answer is that filter
static unsigned char png_write_row_filtered(const PngWriteCtx *args)
{
    unsigned int best = 0u;
    unsigned int best_cost = png_write_filter_cost(args, 0u);
    // no filter costs less than 0
    for (unsigned int filter = 1u; (filter < PNG_WRITE_FILTERS) && (best_cost != 0u); filter += 1u)
    {
        const unsigned int cost = png_write_filter_cost(args, filter);
        best = (cost < best_cost) ? filter : best;
        best_cost = (cost < best_cost) ? cost : best_cost;
    }
    switch (best)
    {
    case 1u:
        png_write_row_put(args, 1u);
        break;
    case 2u:
        png_write_row_put(args, 2u);
        break;
    case 3u:
        png_write_row_put(args, 3u);
        break;
    case 4u:
        png_write_row_put(args, 4u);
        break;
    default:
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out, .src = args->row, .bytes = args->bytes);
        break;
    }
    // a filter is 0 to 4
    return (unsigned char)best;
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

// the row `y` of the raster as RGBA at `row`
static void png_write_row_read(const Reddo2dPngCfg *args, unsigned int y, unsigned char *row)
{
    const Color *const pixels = &args->raster->pixels[(unsigned long long)y * args->raster->width];
    const unsigned int width = args->width;
    for (unsigned int x = 0u; x < width; x += 1u)
    {
        // red and blue change places, and the word then has the order of the format from its low byte up
        const Color pixel = pixels[x];
        const Color turned = (pixel & 0xff00ff00u) | ((pixel >> 16u) & 0xffu) | ((pixel & 0xffu) << 16u);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = row + ((embed_word)x * PNG_WRITE_PIXEL), .val = turned,
                         .width = MMGR_ENDIAN_32);
    }
}

// what the filler of the rows reads
typedef struct
{
    const Reddo2dPngCfg *args;
} PngWriteRows;

// The rows that the filler has room for: the row above, the row itself, and a filtered row that a part holds in part
#define PNG_WRITE_ROOM_ROWS 3ULL

// The filtered rows of the page from the byte `from` on, `bytes` of them, into `to`. A row whose bytes all lie in the
// span goes there with no copy
static void png_write_filled(void *context, void *room, unsigned long long from, unsigned long long bytes,
                             unsigned char *to)
{
    // Explicit cast reads the context as what the write gave
    const Reddo2dPngCfg *const args = ((const PngWriteRows *)context)->args;
    const embed_word row_bytes = (embed_word)PNG_WRITE_PIXEL * args->width;
    const unsigned long long stride = row_bytes + 1ULL;
    // Explicit cast takes the room as bytes
    unsigned char *above = (unsigned char *)room;
    unsigned char *row = above + row_bytes;
    unsigned char *const part = row + row_bytes;
    // a row is one of the page, whose height an unsigned int holds
    unsigned int y = (unsigned int)(from / stride);
    if (y == 0u)
    {
        // the row above the first row of a page is clear
        EMBED_CALL(memor.set, MemoriaCfg, .dst = above, .val = 0, .bytes = row_bytes);
    }
    else
    {
        png_write_row_read(args, y - 1u, above);
    }
    unsigned long long at = 0ULL;
    while (at < bytes)
    {
        const unsigned long long skip = (from + at) - (y * stride);
        const unsigned long long rest = bytes - at;
        const unsigned long long count = ((stride - skip) < rest) ? (stride - skip) : rest;
        unsigned char *const out = (count == stride) ? (to + at) : part;
        png_write_row_read(args, y, row);
        // a side is at most REDDO2D_PNG_SIDE, and a row's bytes fit 32 bits
        out[0] = EMBED_CALL(png_write_row_filtered, PngWriteCtx, .row = row, .prior = above, .out = out + 1u,
                            .bytes = (unsigned int)row_bytes);
        if (count != stride)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + at, .src = part + skip, .bytes = count);
        }
        unsigned char *const read = row;
        row = above;
        above = read;
        at += count;
        y += 1u;
    }
}

// the signature and the IHDR chunk of the file at `out`
static void png_write_head(const Reddo2dPngCfg *args, unsigned char *out)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_signature, .bytes = EMBED_SIZEOF(s_signature));
    unsigned char *const header = out + EMBED_SIZEOF(s_signature);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = header, .val = 13u, .width = MMGR_ENDIAN_32);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header + 4u, .src = "IHDR", .bytes = 4u);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = header + 8u, .val = args->width, .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = header + 12u, .val = args->height, .width = MMGR_ENDIAN_32);
    // the bit depth, then RGBA, then the compress, the filters and the order of the format's one way, with no Adam7
    const unsigned char rest[5] = {8u, 6u, 0u, 0u, 0u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header + 16u, .src = rest, .bytes = EMBED_SIZEOF(rest));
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
    unsigned char *const out = args->out;
    png_write_head(args, out);
    unsigned char *const data = out + EMBED_SIZEOF(s_signature) + PNG_WRITE_IHDR;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = data + 4u, .src = "IDAT", .bytes = 4u);
    data[8] = 0x78u;
    data[9] = 0x01u;
    const unsigned long long deflate_room = bound - PNG_WRITE_AROUND;
    unsigned int adler = 0u;
    // the filler reads the call through its context
    PngWriteRows rows = {.args = args};
    const long long packed = deflate_raw_encode(&(DeflateRequest){.filled = png_write_filled,
                                                                  .context = &rows,
                                                                  .room_bytes = PNG_WRITE_ROOM_ROWS * stride,
                                                                  .in_bytes = rows_bytes,
                                                                  .out = data + 10u,
                                                                  .out_capacity = deflate_room,
                                                                  .adler_out = &adler,
                                                                  .level = args->level});
    // the room of the file and the bytes of the rows are inside the bounds of deflate, and a cell alone can fail
    if (packed == ENGINE_BYTES_ERROR)
    {
        return REDDO2D_NO_CELL;
    }
    // the deflated rows fit the bound, below 2^31 bytes for a side of REDDO2D_PNG_SIDE
    const unsigned int length = (unsigned int)packed + 6u;
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = data, .val = length, .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = data + 8u + length - 4u, .val = adler,
                     .width = MMGR_ENDIAN_32);
    png_write_crc(data, length);
    unsigned char *const end = data + PNG_WRITE_FRAME + length;
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = end, .val = 0u, .width = MMGR_ENDIAN_32);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = end + 4u, .src = "IEND", .bytes = 4u);
    png_write_crc(end, 0u);
    *args->size_out = (unsigned long long)(end - out) + PNG_WRITE_IEND;
    return REDDO2D_READ;
}
