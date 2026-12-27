// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image_file.c: the read of an image file. A PNG gives its size in its first 24 bytes, and the read of the size takes
// no more of it. A JPEG has its size after markers of any length, and thus its file reads whole
#include "image_file.h"
#include "../../formats/jpeg/jpeg.h"
#include "../../formats/png/png.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "svg_paint_internal.h"

// The bytes of a PNG up to the end of its height. The name of its first chunk is at 12, its width at 16 and its height
// at 20
#define IMAGE_HEAD 24u
#define IMAGE_CHUNK 12u
#define IMAGE_WIDTH 16u
#define IMAGE_HEIGHT 20u
// the bytes of an image file at most
#define IMAGE_FILE_BYTES (1ULL << 30u)

// an end of a name, and whether the file is a JPEG
typedef struct
{
    const char *end;
    unsigned int length;
    int jpeg;
} ImageEnd;

static const ImageEnd s_ends[] = {{".png", 4u, 0}, {".jpg", 4u, 1}, {".jpeg", 5u, 1}};
#define IMAGE_ENDS (EMBED_SIZEOF(s_ends) / EMBED_SIZEOF(s_ends[0]))

// the end of the name `path` in the table, in any case, EMBED_NULL for a name of no image file
static const ImageEnd *image_end(const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    for (unsigned int at = 0u; at < IMAGE_ENDS; at += 1u)
    {
        const ImageEnd *const end = &s_ends[at];
        if ((length > end->length) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path + length - end->length,
                                                 .cap = end->length, .other = end->end, .ci = 1))
        {
            return end;
        }
    }
    return EMBED_NULL;
}

unsigned int reddo2d_image_file_end(const Reddo2dImageFileCfg *args)
{
    const ImageEnd *const end = image_end(args->path);
    return (end != EMBED_NULL) ? end->length : 0u;
}

// the file at `path` read into a cell from `owner`, with its bytes in `size`: the cell, EMBED_NULL with the refusal in
// `answer`
static unsigned char *image_bytes(const char *path, const CellOwner *owner, unsigned long long *size,
                                  unsigned int *answer)
{
    unsigned long long whole = 0ULL;
    *answer = REDDO2D_NAME_UNKNOWN;
    if (!platform_file_size(path, &whole) || (whole > IMAGE_FILE_BYTES))
    {
        return EMBED_NULL;
    }
    // the file is under IMAGE_FILE_BYTES, which a size holds
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)whole + 1u, owner);
    if (cell == EMBED_NULL)
    {
        *answer = REDDO2D_NO_CELL;
        return EMBED_NULL;
    }
    if (!platform_file_read(path, cell, whole, size))
    {
        g_platform_guard->buf_release(cell, owner);
        return EMBED_NULL;
    }
    *answer = REDDO2D_READ;
    return cell;
}

// the 4 bytes at `bytes` as a number, the most significant byte first
static unsigned int image_number(const unsigned char *bytes)
{
    // each byte widens before its shift
    return ((unsigned int)bytes[0] << 24u) | ((unsigned int)bytes[1] << 16u) | ((unsigned int)bytes[2] << 8u) |
           (unsigned int)bytes[3];
}

unsigned int reddo2d_image_file_sized(const Reddo2dImageFileCfg *args)
{
    const ImageEnd *const end = image_end(args->path);
    unsigned int answer = REDDO2D_READ;
    *args->width_out = 0u;
    *args->height_out = 0u;
    if (end == EMBED_NULL)
    {
        return REDDO2D_UNREAD;
    }
    if (end->jpeg)
    {
        unsigned long long size = 0ULL;
        JpegHead head = {0};
        unsigned char *const cell = image_bytes(args->path, args->owner, &size, &answer);
        if (cell == EMBED_NULL)
        {
            return answer;
        }
        const int read =
            EMBED_CALL(formats_jpeg.head, JpegCfg, .bytes = cell, .size = size, .head = &head) == JPEG_READ;
        g_platform_guard->buf_release(cell, args->owner);
        if (!read)
        {
            return REDDO2D_UNREAD;
        }
        *args->width_out = head.width;
        *args->height_out = head.height;
    }
    else
    {
        static const char s_chunk[] = "IHDR";
        unsigned char head[IMAGE_HEAD] = {0};
        unsigned long long got = 0ULL;
        if (!platform_file_read_at(args->path, 0ULL, head, IMAGE_HEAD, &got))
        {
            return REDDO2D_NAME_UNKNOWN;
        }
        if ((got != IMAGE_HEAD) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head + IMAGE_CHUNK, .other = s_chunk, .bytes = 4u) != 0))
        {
            return REDDO2D_UNREAD;
        }
        *args->width_out = image_number(head + IMAGE_WIDTH);
        *args->height_out = image_number(head + IMAGE_HEIGHT);
    }
    const int sides = (*args->width_out != 0u) && (*args->height_out != 0u) && (*args->width_out <= REDDO2D_PNG_SIDE) &&
                      (*args->height_out <= REDDO2D_PNG_SIDE);
    return sides ? REDDO2D_READ : REDDO2D_RANGE;
}

unsigned int reddo2d_image_file_read(const Reddo2dImageFileCfg *args)
{
    const ImageEnd *const end = image_end(args->path);
    unsigned int answer = REDDO2D_READ;
    unsigned long long size = 0ULL;
    if (end == EMBED_NULL)
    {
        return REDDO2D_UNREAD;
    }
    unsigned char *const cell = image_bytes(args->path, args->owner, &size, &answer);
    if (cell == EMBED_NULL)
    {
        return answer;
    }
    Raster *const raster = args->raster;
    Raster whole = *raster;
    // a side is REDDO2D_PNG_SIDE at most, and the product is far inside 64 bits
    const unsigned long long room = (unsigned long long)raster->width * raster->height;
    const unsigned int read =
        end->jpeg
            ? EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = cell, .size = size, .raster = &whole, .capacity = room,
                         .width_max = raster->width, .height_max = raster->height, .owner = args->owner)
            : EMBED_CALL(formats_png.read, PngCfg, .bytes = cell, .size = size, .raster = &whole, .capacity = room,
                         .width_max = raster->width, .height_max = raster->height, .owner = args->owner);
    g_platform_guard->buf_release(cell, args->owner);
    _Static_assert((JPEG_READ == PNG_READ) && (JPEG_NO_CELL == PNG_NO_CELL) && (JPEG_LARGE == PNG_LARGE),
                   "image_file.c: the readers of PNG and JPEG must give the same answers");
    if (read != PNG_READ)
    {
        return (read == PNG_NO_CELL) ? REDDO2D_NO_CELL : ((read == PNG_LARGE) ? REDDO2D_RANGE : REDDO2D_UNREAD);
    }
    if ((whole.width != raster->width) || (whole.height != raster->height))
    {
        return REDDO2D_RANGE;
    }
    for (unsigned long long at = 0ULL; (args->premultiplied != 0u) && (at < room); at += 1ULL)
    {
        raster->pixels[at] = svg_premultiplied(raster->pixels[at]);
    }
    return REDDO2D_READ;
}
