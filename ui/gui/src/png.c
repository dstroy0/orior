// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// png.c: a PNG file read into a raster. A first walk over the chunks checks each CRC and reads the head, the palette
// and the alpha. It also counts the bytes of the image's data. One cell of this call then holds the data, the rows
// that the data inflates to, and the means of a row of boxes. The rows lose their filters in place, and Adam7's passes
// go into rows of the whole image. Last, each row of boxes takes the mean of its pixels into the raster
#include "png.h"

#include "../../../includes/codecs/inflate/inflate.h"
#include "../../cli/src/editor/archive.h"
#include "../../cli/src/messages/messages.h"

// the bytes of the signature, of a chunk's length and type, of its CRC, and of the head's data. Then the most entries
// of a palette, and Adam7's passes
#define PNG_SIGNATURE 8ULL
#define PNG_CHUNK_HEAD 8ULL
#define PNG_CHUNK_CRC 4ULL
#define PNG_HEAD_BYTES 13ULL
#define PNG_PALETTE_MAX 256u
#define PNG_PASSES 7u
// the filters that start a row
#define PNG_FILTER_NONE 0u
#define PNG_FILTER_SUB 1u
#define PNG_FILTER_UP 2u
#define PNG_FILTER_AVERAGE 3u
#define PNG_FILTER_PAETH 4u
// the color types
#define PNG_GRAY 0u
#define PNG_RGB 2u
#define PNG_INDEXED 3u
#define PNG_GRAY_ALPHA 4u
#define PNG_RGBA 6u

// the bytes that start each PNG file
static const unsigned char s_png_signature[PNG_SIGNATURE] = {0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au};

// the first column of each of Adam7's passes
static const unsigned int s_pass_column[PNG_PASSES] = {0u, 4u, 0u, 2u, 0u, 1u, 0u};

// the first row of each pass
static const unsigned int s_pass_row[PNG_PASSES] = {0u, 0u, 4u, 0u, 2u, 0u, 1u};

// the step across of each pass
static const unsigned int s_pass_across[PNG_PASSES] = {8u, 8u, 4u, 4u, 2u, 2u, 1u};

// the step down of each pass
static const unsigned int s_pass_down[PNG_PASSES] = {8u, 8u, 8u, 4u, 4u, 2u, 2u};

// The image as its chunks give it: its size, its bit depth, its color type, and whether Adam7 orders its pixels. Then
// the bits of a pixel, the bytes of a pixel that a filter steps back by, and the bytes of a row. Then the palette's
// colors and their count, and each entry's alpha. Last, the one clear value of gray or of RGB where the image has one,
// and the count of the image's data bytes
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int depth;
    unsigned int type;
    unsigned int adam7;
    unsigned int bits;
    unsigned int step;
    unsigned long long stride;
    GuiColor palette[PNG_PALETTE_MAX];
    unsigned int palette_count;
    unsigned char palette_alpha[PNG_PALETTE_MAX];
    int keyed;
    unsigned int key[3];
    unsigned long long data_bytes;
} PngImage;

// The sums of one box of pixels: each color times its alpha, the alpha, and the pixels
typedef struct
{
    unsigned long long red;
    unsigned long long green;
    unsigned long long blue;
    unsigned long long alpha;
    unsigned long long count;
} PngBox;

typedef struct
{
    const GuiPngCfg *png;
    PngImage *image;
    const PngImage *image_read;
    const unsigned char *bytes;
    unsigned char *out;
    unsigned char *row;
    const unsigned char *prior;
    const unsigned char *row_read;
    unsigned long long stride;
    unsigned int step;
    unsigned int filter;
    unsigned int x;
    unsigned int y;
    unsigned int pass;
    unsigned int width;
    unsigned int height;
    unsigned int *width_out;
    unsigned int *height_out;
    unsigned int left;
    unsigned int above;
    unsigned int corner;
    PngBox *boxes;
    const char *id;
    const char *key;
} PngCtx;

// the big-endian word at `bytes`
EMBED_INLINE unsigned int png_word(const PngCtx *args)
{
    const unsigned char *const bytes = args->bytes;
    return ((unsigned int)bytes[0] << 24u) | ((unsigned int)bytes[1] << 16u) | ((unsigned int)bytes[2] << 8u) |
           (unsigned int)bytes[3];
}

// why the call refused, the message `id` with the file's name as its value `key`: 0
EMBED_INLINE int png_refused(const PngCtx *args)
{
    cli_message_put(&(CliMessageCfg){.id = args->id,
                                     .out = args->png->err_msg,
                                     .names = (const char *const[]){args->key},
                                     .values = (const char *const[]){args->png->name},
                                     .count = 1u});
    return 0;
}

// the file that does not read as a PNG: 0
EMBED_INLINE int png_unread(const PngCtx *args)
{
    return EMBED_CALL(png_refused, PngCtx, .png = args->png, .id = "command-line-files.cannot-read", .key = "file");
}

// The head's data at `bytes` read into `image`. It checks the size, and the pairs of bit depth and color type that the
// format gives. 1, or 0 with why
EMBED_INLINE int png_head_read(const PngCtx *args)
{
    PngImage *const image = args->image;
    const unsigned char *const bytes = args->bytes;
    image->width = EMBED_CALL(png_word, PngCtx, .bytes = bytes);
    image->height = EMBED_CALL(png_word, PngCtx, .bytes = bytes + 4u);
    image->depth = bytes[8];
    image->type = bytes[9];
    image->adam7 = bytes[12];
    if ((image->width > GUI_PNG_SIDE_MAX) || (image->height > GUI_PNG_SIDE_MAX))
    {
        return EMBED_CALL(png_refused, PngCtx, .png = args->png, .id = "archive.larger-than-impero-supports",
                          .key = "name");
    }
    // the channels of each color type, 0 for a type the format does not give
    static const unsigned int s_channels[7] = {1u, 0u, 3u, 1u, 2u, 0u, 4u};
    const unsigned int depth = image->depth;
    const unsigned int channels = (image->type < 7u) ? s_channels[image->type] : 0u;
    const int small = (depth == 1u) || (depth == 2u) || (depth == 4u);
    const int whole = (depth == 8u) || ((depth == 16u) && (image->type != PNG_INDEXED));
    const int depth_fits = whole || (small && ((image->type == PNG_GRAY) || (image->type == PNG_INDEXED)));
    if ((image->width == 0u) || (image->height == 0u) || (channels == 0u) || !depth_fits || (bytes[10] != 0u) ||
        (bytes[11] != 0u) || (image->adam7 > 1u))
    {
        return EMBED_CALL(png_unread, PngCtx, .png = args->png);
    }
    image->bits = channels * depth;
    image->step = (image->bits + 7u) / 8u;
    image->stride = (((unsigned long long)image->width * image->bits) + 7ULL) / 8ULL;
    return 1;
}

// The chunk of `type`, its data at `bytes`, `stride` bytes of it, read into `image`. A palette gives its colors, and
// alpha gives each palette entry's alpha or the clear value. The image's data adds to its count. 1, or 0 with why
EMBED_INLINE int png_chunk_read(const PngCtx *args)
{
    PngImage *const image = args->image;
    const unsigned char *const bytes = args->bytes;
    const unsigned long long length = args->stride;
    if (memor.cmp(&(MemoriaCfg){.src = args->key, .other = "PLTE", .bytes = 4u}) == 0)
    {
        if (((length % 3ULL) != 0ULL) || (length > (3ULL * PNG_PALETTE_MAX)))
        {
            return EMBED_CALL(png_unread, PngCtx, .png = args->png);
        }
        // the entries are at most PNG_PALETTE_MAX
        image->palette_count = (unsigned int)(length / 3ULL);
        for (unsigned int entry = 0u; entry < image->palette_count; entry += 1u)
        {
            image->palette[entry] = GUI_RGB(bytes[entry * 3u], bytes[(entry * 3u) + 1u], bytes[(entry * 3u) + 2u]);
        }
        return 1;
    }
    if (memor.cmp(&(MemoriaCfg){.src = args->key, .other = "tRNS", .bytes = 4u}) == 0)
    {
        if ((image->type == PNG_INDEXED) && (length <= PNG_PALETTE_MAX))
        {
            memor.cpy(&(MemoriaCfg){.dst = image->palette_alpha, .src = bytes, .bytes = length});
            return 1;
        }
        // the clear value of gray, or of RGB, two bytes a sample
        const unsigned long long samples = (image->type == PNG_GRAY) ? 1ULL : ((image->type == PNG_RGB) ? 3ULL : 0ULL);
        if ((samples == 0ULL) || (length != (2ULL * samples)))
        {
            return EMBED_CALL(png_unread, PngCtx, .png = args->png);
        }
        for (unsigned long long sample = 0ULL; sample < samples; sample += 1ULL)
        {
            image->key[sample] = ((unsigned int)bytes[2ULL * sample] << 8u) | (unsigned int)bytes[(2ULL * sample) + 1u];
        }
        image->keyed = 1;
        return 1;
    }
    if (memor.cmp(&(MemoriaCfg){.src = args->key, .other = "IDAT", .bytes = 4u}) == 0)
    {
        image->data_bytes += length;
        return 1;
    }
    // A chunk that the call does not know: the format lets a reader pass an ancillary chunk, whose first letter is
    // lower case. A critical chunk stops the read
    return ((args->key[0] & 0x20) != 0) ? 1 : EMBED_CALL(png_unread, PngCtx, .png = args->png);
}

// The chunks walked from the signature to IEND. Each chunk's CRC checks, and the head comes first. Where `out` is NULL
// the walk reads `image`, else it puts the image's data into `out`. 1, or 0 with why
EMBED_INLINE int png_chunks_walk(const PngCtx *args)
{
    const GuiPngCfg *const png = args->png;
    if ((png->size < PNG_SIGNATURE) ||
        (memor.cmp(&(MemoriaCfg){.src = png->bytes, .other = s_png_signature, .bytes = PNG_SIGNATURE}) != 0))
    {
        return EMBED_CALL(png_unread, PngCtx, .png = png);
    }
    unsigned long long at = PNG_SIGNATURE;
    unsigned long long put = 0ULL;
    int headed = 0;
    while ((png->size - at) >= (PNG_CHUNK_HEAD + PNG_CHUNK_CRC))
    {
        const unsigned long long length = EMBED_CALL(png_word, PngCtx, .bytes = png->bytes + at);
        const unsigned char *const type = png->bytes + at + 4u;
        const unsigned char *const data = type + 4u;
        if (length > (png->size - at - PNG_CHUNK_HEAD - PNG_CHUNK_CRC))
        {
            return EMBED_CALL(png_unread, PngCtx, .png = png);
        }
        const unsigned int crc = EMBED_CALL(cli_archive_bytes_size.crc32, CliArchiveBytesSizeCfg, .bytes = type,
                                            .size = length + 4ULL);
        if (crc != EMBED_CALL(png_word, PngCtx, .bytes = data + length))
        {
            return EMBED_CALL(png_unread, PngCtx, .png = png);
        }
        // the type is four letters of ASCII
        const char *const key = (const char *)(const void *)type;
        const int head = memor.cmp(&(MemoriaCfg){.src = key, .other = "IHDR", .bytes = 4u}) == 0;
        if (memor.cmp(&(MemoriaCfg){.src = key, .other = "IEND", .bytes = 4u}) == 0)
        {
            return headed && (args->image_read->data_bytes != 0ULL) ? 1 : EMBED_CALL(png_unread, PngCtx, .png = png);
        }
        if ((head == headed) || (head && (length != PNG_HEAD_BYTES)))
        {
            return EMBED_CALL(png_unread, PngCtx, .png = png);
        }
        if (args->out != NULL)
        {
            if (memor.cmp(&(MemoriaCfg){.src = key, .other = "IDAT", .bytes = 4u}) == 0)
            {
                memor.cpy(&(MemoriaCfg){.dst = args->out + put, .src = data, .bytes = length});
                put += length;
            }
        }
        else if (head ? !EMBED_CALL(png_head_read, PngCtx, .png = png, .image = args->image, .bytes = data)
                      : !EMBED_CALL(png_chunk_read, PngCtx, .png = png, .image = args->image, .bytes = data,
                                    .stride = length, .key = key))
        {
            return 0;
        }
        headed = 1;
        at += PNG_CHUNK_HEAD + length + PNG_CHUNK_CRC;
    }
    return EMBED_CALL(png_unread, PngCtx, .png = png);
}

// the columns of Adam7's pass `pass` into `width_out` and its rows into `height_out`. An image with no passes gives
// its whole size
EMBED_INLINE void png_pass_size(const PngCtx *args)
{
    const PngImage *const image = args->image_read;
    if (!image->adam7)
    {
        *args->width_out = image->width;
        *args->height_out = image->height;
        return;
    }
    const unsigned int pass = args->pass;
    *args->width_out = (image->width > s_pass_column[pass])
                           ? (((image->width - s_pass_column[pass]) + s_pass_across[pass]) - 1u) / s_pass_across[pass]
                           : 0u;
    *args->height_out = (image->height > s_pass_row[pass])
                            ? (((image->height - s_pass_row[pass]) + s_pass_down[pass]) - 1u) / s_pass_down[pass]
                            : 0u;
}

// the bytes of a row of `width` pixels of the image
EMBED_INLINE unsigned long long png_stride(const PngCtx *args)
{
    return (((unsigned long long)args->width * args->image_read->bits) + 7ULL) / 8ULL;
}

// the bytes that the image's data inflates to: each pass's rows, each with its filter's byte
EMBED_INLINE unsigned long long png_raw_bytes(const PngCtx *args)
{
    const unsigned int passes = args->image_read->adam7 ? PNG_PASSES : 1u;
    unsigned long long bytes = 0ULL;
    for (unsigned int pass = 0u; pass < passes; pass += 1u)
    {
        unsigned int width = 0u;
        unsigned int height = 0u;
        EMBED_CALL(png_pass_size, PngCtx, .image_read = args->image_read, .pass = pass, .width_out = &width,
                   .height_out = &height);
        if ((width != 0u) && (height != 0u))
        {
            bytes += (unsigned long long)height *
                     (EMBED_CALL(png_stride, PngCtx, .image_read = args->image_read, .width = width) + 1ULL);
        }
    }
    return bytes;
}

// the value that Paeth's filter predicts from the byte `left`, the byte `above` and the byte `corner` above the left
EMBED_INLINE unsigned int png_paeth(const PngCtx *args)
{
    // the bytes are far inside what an int represents
    const int left = (int)args->left;
    const int above = (int)args->above;
    const int corner = (int)args->corner;
    const int estimate = (left + above) - corner;
    const int to_left = (estimate > left) ? (estimate - left) : (left - estimate);
    const int to_above = (estimate > above) ? (estimate - above) : (above - estimate);
    const int to_corner = (estimate > corner) ? (estimate - corner) : (corner - estimate);
    if ((to_left <= to_above) && (to_left <= to_corner))
    {
        return args->left;
    }
    return (to_above <= to_corner) ? args->above : args->corner;
}

// The `row` of `stride` bytes with its filter `filter` taken off in place. Each byte adds the byte that the filter
// predicts from the bytes to its left and the bytes of the row `prior` above it. `prior` is NULL for a pass's first
// row. Each byte is a step of the filter. 1, or 0 where the filter is none of the five
EMBED_INLINE int png_row_unfiltered(const PngCtx *args)
{
    unsigned char *const row = args->row;
    const unsigned char *const prior = args->prior;
    const unsigned long long stride = args->stride;
    const unsigned long long step = args->step;
    if (args->filter > PNG_FILTER_PAETH)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; (args->filter != PNG_FILTER_NONE) && (at < stride); at += 1ULL)
    {
        const unsigned int left = (at >= step) ? row[at - step] : 0u;
        const unsigned int above = (prior != NULL) ? prior[at] : 0u;
        const unsigned int corner = ((prior != NULL) && (at >= step)) ? prior[at - step] : 0u;
        unsigned int predicted = left;
        if (args->filter == PNG_FILTER_UP)
        {
            predicted = above;
        }
        else if (args->filter == PNG_FILTER_AVERAGE)
        {
            predicted = (left + above) / 2u;
        }
        else if (args->filter == PNG_FILTER_PAETH)
        {
            predicted = EMBED_CALL(png_paeth, PngCtx, .left = left, .above = above, .corner = corner);
        }
        // the sum keeps its low byte, as the filter gives it
        row[at] = (unsigned char)((row[at] + predicted) & 0xffu);
    }
    return 1;
}

// The filters taken off each pass's rows in `out`, the bytes that the data inflated to. Where Adam7 orders the
// pixels, each pass's pixels go to their places in `row`, the rows of the whole image, `stride` bytes each. 1, or 0
// where a row's filter is none of the five
EMBED_INLINE int png_rows_unfiltered(const PngCtx *args)
{
    const PngImage *const image = args->image_read;
    const unsigned int passes = image->adam7 ? PNG_PASSES : 1u;
    unsigned char *pass_row = args->out;
    for (unsigned int pass = 0u; pass < passes; pass += 1u)
    {
        unsigned int width = 0u;
        unsigned int height = 0u;
        EMBED_CALL(png_pass_size, PngCtx, .image_read = image, .pass = pass, .width_out = &width,
                   .height_out = &height);
        const unsigned long long stride = EMBED_CALL(png_stride, PngCtx, .image_read = image, .width = width);
        const unsigned char *prior = NULL;
        for (unsigned int y = 0u; (width != 0u) && (y < height); y += 1u)
        {
            if (!EMBED_CALL(png_row_unfiltered, PngCtx, .row = pass_row + 1u, .prior = prior, .stride = stride,
                            .step = image->step, .filter = pass_row[0]))
            {
                return 0;
            }
            for (unsigned int x = 0u; image->adam7 && (x < width); x += 1u)
            {
                // the pixel's place in the whole image, and its bits in the pass's row and in the image's row
                const unsigned long long column = s_pass_column[pass] + ((unsigned long long)x * s_pass_across[pass]);
                const unsigned long long line = s_pass_row[pass] + ((unsigned long long)y * s_pass_down[pass]);
                unsigned char *const target = args->row + (line * image->stride);
                if (image->depth >= 8u)
                {
                    memor.cpy(&(MemoriaCfg){.dst = target + (column * image->step),
                                            .src = pass_row + 1u + ((unsigned long long)x * image->step),
                                            .bytes = image->step});
                    continue;
                }
                const unsigned long long from = (unsigned long long)x * image->depth;
                const unsigned long long to = column * image->depth;
                const unsigned int mask = (1u << image->depth) - 1u;
                // the shifts are inside a byte
                const unsigned int value =
                    ((unsigned int)pass_row[1u + (from >> 3u)] >> (8u - image->depth - (unsigned int)(from & 7ULL))) &
                    mask;
                target[to >> 3u] |= (unsigned char)(value << (8u - image->depth - (unsigned int)(to & 7ULL)));
            }
            prior = pass_row + 1u;
            pass_row += stride + 1ULL;
        }
    }
    return 1;
}

// the color of the pixel at column `x` of the row `row_read` of the image, with its alpha
EMBED_INLINE GuiColor png_pixel(const PngCtx *args)
{
    const PngImage *const image = args->image_read;
    const unsigned char *const row = args->row_read;
    if (image->depth < 8u)
    {
        const unsigned long long bit = (unsigned long long)args->x * image->depth;
        const unsigned int mask = (1u << image->depth) - 1u;
        // the shift is inside a byte
        const unsigned int value = ((unsigned int)row[bit >> 3u] >> (8u - image->depth - (unsigned int)(bit & 7ULL))) & mask;
        if (image->type == PNG_INDEXED)
        {
            return (value < image->palette_count)
                       ? ((image->palette[value] & 0x00ffffffu) | ((GuiColor)image->palette_alpha[value] << 24u))
                       : 0u;
        }
        const unsigned int gray = (value * 255u) / mask;
        return GUI_RGBA(gray, gray, gray, (image->keyed && (value == image->key[0])) ? 0u : 0xffu);
    }
    const unsigned char *const pixel = row + ((unsigned long long)args->x * image->step);
    const unsigned int wide = image->depth / 8u;
    // each sample's high byte, and the whole samples of gray or of RGB for the clear value
    unsigned int high[4] = {0u, 0u, 0u, 0xffu};
    unsigned int sample[4] = {0u, 0u, 0u, 0u};
    for (unsigned int channel = 0u; channel < (image->bits / image->depth); channel += 1u)
    {
        high[channel] = pixel[channel * wide];
        sample[channel] =
            (wide == 2u) ? (((unsigned int)pixel[channel * 2u] << 8u) | (unsigned int)pixel[(channel * 2u) + 1u])
                         : (unsigned int)pixel[channel];
    }
    if (image->type == PNG_INDEXED)
    {
        return (high[0] < image->palette_count)
                   ? ((image->palette[high[0]] & 0x00ffffffu) | ((GuiColor)image->palette_alpha[high[0]] << 24u))
                   : 0u;
    }
    if ((image->type == PNG_GRAY) || (image->type == PNG_GRAY_ALPHA))
    {
        const unsigned int alpha = (image->type == PNG_GRAY_ALPHA)
                                       ? high[1]
                                       : ((image->keyed && (sample[0] == image->key[0])) ? 0u : 0xffu);
        return GUI_RGBA(high[0], high[0], high[0], alpha);
    }
    const int clear = image->keyed && (sample[0] == image->key[0]) && (sample[1] == image->key[1]) &&
                      (sample[2] == image->key[2]);
    return GUI_RGBA(high[0], high[1], high[2], (image->type == PNG_RGBA) ? high[3] : (clear ? 0u : 0xffu));
}

// The row of boxes `boxes`, `width` of them, put as the raster's row `y`, then made empty. A pixel takes the mean of
// its box's colors by their alpha. It also takes the mean alpha
EMBED_INLINE void png_boxes_put(const PngCtx *args)
{
    GuiRaster *const raster = args->png->raster;
    for (unsigned int x = 0u; x < args->width; x += 1u)
    {
        PngBox *const box = &args->boxes[x];
        GuiColor color = 0u;
        if ((box->count != 0ULL) && (box->alpha != 0ULL))
        {
            // each mean is at most 255
            color = GUI_RGBA((unsigned int)(box->red / box->alpha), (unsigned int)(box->green / box->alpha),
                             (unsigned int)(box->blue / box->alpha), (unsigned int)(box->alpha / box->count));
        }
        raster->pixels[((unsigned long long)args->y * args->width) + x] = color;
        memor.set(&(MemoriaCfg){.dst = box, .val = 0, .bytes = sizeof(*box)});
    }
}

// The image's rows, `row_read` the first, each `stride` bytes, put into the raster `width` by `height`. Each of its
// pixels adds to the box of its place in the raster. A row of boxes goes into the raster as the rows pass it
EMBED_INLINE void png_boxes_read(const PngCtx *args)
{
    const PngImage *const image = args->image_read;
    unsigned int box_row = 0u;
    for (unsigned int y = 0u; y < image->height; y += 1u)
    {
        // the box's row and column are less than the raster's sides
        const unsigned int at_row = (unsigned int)(((unsigned long long)y * args->height) / image->height);
        if (at_row != box_row)
        {
            EMBED_CALL(png_boxes_put, PngCtx, .png = args->png, .boxes = args->boxes, .width = args->width,
                       .y = box_row);
            box_row = at_row;
        }
        const unsigned char *const row = args->row_read + ((unsigned long long)y * args->stride);
        for (unsigned int x = 0u; x < image->width; x += 1u)
        {
            const GuiColor color = EMBED_CALL(png_pixel, PngCtx, .image_read = image, .row_read = row, .x = x);
            const unsigned long long alpha = GUI_ALPHA_OF(color);
            PngBox *const box = &args->boxes[((unsigned long long)x * args->width) / image->width];
            box->red += GUI_RED_OF(color) * alpha;
            box->green += GUI_GREEN_OF(color) * alpha;
            box->blue += GUI_BLUE_OF(color) * alpha;
            box->alpha += alpha;
            box->count += 1ULL;
        }
    }
    EMBED_CALL(png_boxes_put, PngCtx, .png = args->png, .boxes = args->boxes, .width = args->width, .y = box_row);
}

int gui_png_read(const GuiPngCfg *args)
{
    PngImage image;
    memor.set(&(MemoriaCfg){.dst = &image, .val = 0, .bytes = sizeof(image)});
    memor.set(&(MemoriaCfg){.dst = image.palette_alpha, .val = 0xff, .bytes = sizeof(image.palette_alpha)});
    if (!EMBED_CALL(png_chunks_walk, PngCtx, .png = args, .image = &image, .image_read = &image))
    {
        return 0;
    }
    // the raster's size: the image's own, or the largest inside the bound with its shape
    unsigned int width = image.width;
    unsigned int height = image.height;
    if ((width > args->width_max) || (height > args->height_max))
    {
        const int across = ((unsigned long long)image.width * args->height_max) >=
                           ((unsigned long long)image.height * args->width_max);
        // each side is at most its bound
        width = across ? args->width_max
                       : (unsigned int)(((unsigned long long)image.width * args->height_max) / image.height);
        height = across ? (unsigned int)(((unsigned long long)image.height * args->width_max) / image.width)
                        : args->height_max;
        width = (width == 0u) ? 1u : width;
        height = (height == 0u) ? 1u : height;
    }
    if (((unsigned long long)width * height) > args->capacity)
    {
        return EMBED_CALL(png_refused, PngCtx, .png = args, .id = "archive.larger-than-impero-supports",
                          .key = "name");
    }
    // One cell of this call: the boxes of a row of the raster, then the data, then the bytes it inflates to. Where
    // Adam7 orders the pixels, the rows of the whole image come last
    const unsigned long long boxes_bytes = (unsigned long long)width * sizeof(PngBox);
    const unsigned long long raw_bytes = EMBED_CALL(png_raw_bytes, PngCtx, .image_read = &image);
    const unsigned long long rows_bytes = image.adam7 ? ((unsigned long long)image.height * image.stride) : 0ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        boxes_bytes + image.data_bytes + raw_bytes + rows_bytes, args->owner);
    if (cell == NULL)
    {
        return EMBED_CALL(png_refused, PngCtx, .png = args, .id = "archive-path.not-enough-memory", .key = "what");
    }
    PngBox *const boxes = (PngBox *)(void *)cell;
    unsigned char *const data = cell + boxes_bytes;
    unsigned char *const raw = data + image.data_bytes;
    unsigned char *const rows = raw + raw_bytes;
    memor.set(&(MemoriaCfg){.dst = boxes, .val = 0, .bytes = boxes_bytes});
    memor.set(&(MemoriaCfg){.dst = rows, .val = 0, .bytes = rows_bytes});
    int read = EMBED_CALL(png_chunks_walk, PngCtx, .png = args, .image = &image, .image_read = &image, .out = data);
    if (read)
    {
        const long long inflated = inflate_zlib_decode(&(EngineBytesRequest){
            .in = data, .in_bytes = image.data_bytes, .out = raw, .out_capacity = raw_bytes});
        // a count that is not an error is not negative
        read = (inflated != ENGINE_BYTES_ERROR) && ((unsigned long long)inflated == raw_bytes) &&
               EMBED_CALL(png_rows_unfiltered, PngCtx, .image_read = &image, .out = raw, .row = rows);
        if (!read)
        {
            (void)EMBED_CALL(png_unread, PngCtx, .png = args);
        }
    }
    if (read)
    {
        // The rows without their filters: the rows of the whole image where Adam7 ordered the pixels. Else each row of
        // the data past its filter's byte
        EMBED_CALL(png_boxes_read, PngCtx, .png = args, .image_read = &image, .boxes = boxes, .width = width,
                   .height = height, .row_read = image.adam7 ? rows : (raw + 1u),
                   .stride = image.adam7 ? image.stride : (image.stride + 1ULL));
        args->raster->width = width;
        args->raster->height = height;
    }
    g_platform_guard->buf_release(cell, args->owner);
    return read;
}
