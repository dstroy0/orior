// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// picture_read.c: a PNG, a JPEG, a PGM or a TIFF as whole numbers, and the size of a picture from its first bytes
#include "cellularum_laboro/cellularum_laboro.h"
#include "codecs/inflate/inflate.h"
#include "compute/instrument/exact_decimal/exact_decimal.h"
#include "formats/jpeg/jpeg.h"
#include "formats/png/png.h"
#include "formats/tiff/tiff.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_pool.h"

#include "picture_file.h"

#define READ_PLACE platform_place_g_program_owner
// the first bytes of a file, which have the size of a PNG and of a PGM in them
#define READ_HEAD 512u
#define READ_SPACE " \t\r\n"
// the parts of the weights of red, green and blue for a gray, which are a whole together
#define READ_RED 19595u
#define READ_GREEN 38470u
#define READ_BLUE 7471u
#define READ_HALF 0x8000u
// an entry of a TIFF, and the most of them that the size of a picture comes from
#define READ_TIFF_ENTRY 12u
#define READ_TIFF_ENTRIES 40u

typedef enum
{
    READ_OTHER,
    READ_PNG,
    READ_JPEG,
    READ_PGM,
    READ_TIFF
} ReadKind;

// The head of a PGM: its size, its highest number, and where its pixels start
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int most;
    unsigned long long pixels;
} ReadGray;

static long long read_range(const EngineFileRange *range)
{
    unsigned long long bytes = 0ULL;
    const int read = platform_file_read_at(range->path, range->offset, range->out, range->bytes, &bytes);
    // Explicit cast of a size of a file, which a long long holds
    return read ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static long long read_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    // Explicit cast of a size of a file, which a long long holds
    return platform_file_size(path, &bytes) ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static const EngineIngestTools s_read_tools = {
    .decode = {[ENGINE_CODEC_DEFLATE] = inflate_raw_decode}, .read = read_range, .size = read_size};

static ReadKind read_kind(const unsigned char *bytes, unsigned long long count)
{
    if (count < 4ULL)
    {
        return READ_OTHER;
    }
    const unsigned int first = ((unsigned int)bytes[0] << 8u) | bytes[1];
    switch (first)
    {
    case 0x8950u:
        return READ_PNG;
    case 0xFFD8u:
        return READ_JPEG;
    case 0x5035u:
        return READ_PGM;
    case 0x4949u:
    case 0x4D4Du:
        return READ_TIFF;
    default:
        return READ_OTHER;
    }
}

// The three numbers after the name of a PGM. A line from # on is a comment
static int read_gray_head(const char *text, unsigned long long size, ReadGray *gray)
{
    unsigned int numbers[3] = {0u, 0u, 0u};
    unsigned long long at = 2ULL;
    unsigned int found = 0u;
    int ok = 1;
    while (ok && (found < 3u))
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(size - at),
                         .other = READ_SPACE, .other_cap = EMBED_SIZEOF(READ_SPACE));
        const int comment = (at < size) && (text[at] == '#');
        // a comment goes to the end of its line, and a number to the next white space
        const char *const stop = comment ? "\n" : READ_SPACE;
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(size - at),
                       .other = stop, .other_cap = comment ? 2u : EMBED_SIZEOF(READ_SPACE));
        ExactDecimal value = {0};
        if (!comment)
        {
            ok = (exact_decimal_read(&text[at], length, &value) == EXACT_DECIMAL_READ) && (value.places == 0u) &&
                 (value.units > 0LL) && (value.units <= 65535LL);
            // Explicit cast of a number from 1 to 65535
            numbers[found] = (unsigned int)value.units;
            found += 1u;
        }
        at += length;
        ok = ok && (at < size);
    }
    *gray = (ReadGray){.width = numbers[0], .height = numbers[1], .most = numbers[2], .pixels = at + 1ULL};
    return ok;
}

// a number of `bytes` bytes, the highest one first where `large` is 1
static unsigned int read_number(const unsigned char *bytes, unsigned int count, int large)
{
    unsigned int number = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        number |= (unsigned int)bytes[at] << (8u * (large ? (count - 1u - at) : at));
    }
    return number;
}

// the width and the height out of the first folder of a TIFF
static int read_tiff_size(const char *path, const unsigned char *head, unsigned int *width, unsigned int *height)
{
    unsigned char entries[2u + (READ_TIFF_ENTRY * READ_TIFF_ENTRIES)];
    unsigned long long got = 0ULL;
    const int large = head[0] == 'M';
    if (!platform_file_read_at(path, read_number(&head[4], 4u, large), entries, EMBED_SIZEOF(entries), &got) ||
        (got < 2ULL))
    {
        return 0;
    }
    const unsigned int count = read_number(entries, 2u, large);
    for (unsigned int at = 0u; (at < count) && (at < READ_TIFF_ENTRIES); at += 1u)
    {
        const unsigned char *const entry = &entries[2u + (at * READ_TIFF_ENTRY)];
        const unsigned int tag = read_number(entry, 2u, large);
        // a value of type 3 has 2 bytes, and one of type 4 has 4
        const unsigned int value = read_number(&entry[8], (read_number(&entry[2], 2u, large) == 3u) ? 2u : 4u, large);
        const int in = (2ULL + ((at + 1ULL) * READ_TIFF_ENTRY)) <= got;
        *width = (in && (tag == 256u)) ? value : *width;
        *height = (in && (tag == 257u)) ? value : *height;
    }
    return (*width != 0u) && (*height != 0u);
}

PictureAnswer picture_sized(const char *path, unsigned int *width, unsigned int *height)
{
    unsigned char head[READ_HEAD];
    unsigned long long got = 0ULL;
    ReadGray gray;
    *width = 0u;
    *height = 0u;
    if (!platform_file_read_at(path, 0ULL, head, READ_HEAD, &got))
    {
        return PICTURE_ABSENT;
    }
    switch (read_kind(head, got))
    {
    case READ_PNG:
        *width = (got >= 24ULL) ? read_number(&head[16], 4u, 1) : 0u;
        *height = (got >= 24ULL) ? read_number(&head[20], 4u, 1) : 0u;
        break;
    case READ_PGM:
        if (read_gray_head((const char *)head, got, &gray))
        {
            *width = gray.width;
            *height = gray.height;
        }
        break;
    case READ_TIFF:
        (void)((got >= 8ULL) && read_tiff_size(path, head, width, height));
        break;
    default:
        break;
    }
    return ((*width != 0u) && (*height != 0u)) ? PICTURE_MADE : PICTURE_UNREAD;
}

// the pixels of a raster as the gray or the three colors that the caller wants
static PictureAnswer read_colors(const Raster *raster, Picture *picture, unsigned long long capacity)
{
    const unsigned long long pixels = (unsigned long long)raster->width * raster->height;
    picture->width = raster->width;
    picture->height = raster->height;
    if ((pixels * picture->channels) > capacity)
    {
        return PICTURE_NO_ROOM;
    }
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        const unsigned int red = (raster->pixels[at] >> 16u) & 0xFFu;
        const unsigned int green = (raster->pixels[at] >> 8u) & 0xFFu;
        const unsigned int blue = raster->pixels[at] & 0xFFu;
        int *const out = &picture->values[at * picture->channels];
        if (picture->channels == PICTURE_RED_GREEN_BLUE)
        {
            // Explicit casts of bytes
            out[0] = (int)red;
            out[1] = (int)green;
            out[2] = (int)blue;
        }
        else
        {
            // Explicit cast of a byte
            out[0] = (int)(((red * READ_RED) + (green * READ_GREEN) + (blue * READ_BLUE) + READ_HALF) >> 16u);
        }
    }
    return PICTURE_MADE;
}

// a PNG or a JPEG through a raster of its own size
static PictureAnswer read_raster(ReadKind kind, const unsigned char *bytes, unsigned long long size, Picture *picture,
                                 unsigned long long capacity)
{
    Color *const colors =
        (Color *)platform_cell_taken((capacity + 1ULL) * EMBED_SIZEOF(Color), READ_PLACE, PLATFORM_TIER_TEMPORARY);
    Raster raster = {.pixels = colors};
    PictureAnswer answer = PICTURE_NO_ROOM;
    if (colors != EMBED_NULL)
    {
        const PngCfg png = {.bytes = bytes,
                            .size = size,
                            .raster = &raster,
                            .capacity = capacity,
                            .width_max = PNG_SIDE_MAX,
                            .height_max = PNG_SIDE_MAX,
                            .owner = g_program_owner};
        const JpegCfg jpeg = {.bytes = bytes,
                              .size = size,
                              .raster = &raster,
                              .capacity = capacity,
                              .width_max = JPEG_SIDE_MAX,
                              .height_max = JPEG_SIDE_MAX,
                              .owner = g_program_owner};
        const int read =
            (kind == READ_PNG) ? (formats_png.read(&png) == PNG_READ) : (formats_jpeg.read(&jpeg) == JPEG_READ);
        answer = read ? read_colors(&raster, picture, capacity) : PICTURE_UNREAD;
    }
    platform_cell_released(colors, READ_PLACE);
    return answer;
}

static PictureAnswer read_gray(const unsigned char *bytes, unsigned long long size, Picture *picture,
                               unsigned long long capacity)
{
    ReadGray gray;
    if (!read_gray_head((const char *)bytes, size, &gray))
    {
        return PICTURE_UNREAD;
    }
    const unsigned long long pixels = (unsigned long long)gray.width * gray.height;
    const unsigned int depth = (gray.most > 255u) ? 2u : 1u;
    if ((picture->channels != 1u) || ((gray.pixels + (pixels * depth)) > size))
    {
        return PICTURE_UNREAD;
    }
    if (pixels > capacity)
    {
        return PICTURE_NO_ROOM;
    }
    picture->width = gray.width;
    picture->height = gray.height;
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        const unsigned int value = read_number(&bytes[gray.pixels + (at * depth)], depth, 1);
        // Explicit cast of a byte: the numbers go from 0 to the highest one of the file, and here to 255
        picture->values[at] = (int)((gray.most == 255u) ? value : ((value * 255u) / gray.most));
    }
    return PICTURE_MADE;
}

// The first page of a TIFF, or its middle one where it has a stack
static PictureAnswer read_tiff(const char *path, Picture *picture, unsigned long long capacity)
{
    EngineError error = {0};
    EngineArrayExtent extent = {0};
    const EngineDescribeRequest describe = {.path = path, .tools = &s_read_tools, .extent = &extent, .error = &error};
    if ((tiff_describe(&describe) != 0L) || (extent.rank < 2u) || (extent.element_type != ENGINE_ELEMENT_UNSIGNED) ||
        (extent.element_bytes > 2u) || (picture->channels != 1u))
    {
        return PICTURE_UNREAD;
    }
    const unsigned long long pixels = extent.sizes[extent.rank - 2u] * extent.sizes[extent.rank - 1u];
    unsigned long long pages = 1ULL;
    for (unsigned int axis = 0u; (axis + 2u) < extent.rank; axis += 1u)
    {
        pages *= extent.sizes[axis];
    }
    const unsigned long long page_bytes = pixels * extent.element_bytes;
    if (pixels > capacity)
    {
        return PICTURE_NO_ROOM;
    }
    unsigned char *const bytes =
        (unsigned char *)platform_cell_taken(pages * page_bytes, READ_PLACE, PLATFORM_TIER_TEMPORARY);
    const EngineArrayRead read = {.path = path,
                                  .tools = &s_read_tools,
                                  .extent = &extent,
                                  .first = 0ULL,
                                  .end = extent.sizes[0],
                                  .out = bytes,
                                  .out_capacity = pages * page_bytes,
                                  .error = &error};
    PictureAnswer answer = (bytes == EMBED_NULL) ? PICTURE_NO_ROOM : PICTURE_UNREAD;
    if ((bytes != EMBED_NULL) && (tiff_read(&read) >= 0LL))
    {
        const unsigned char *const page = &bytes[(pages / 2ULL) * page_bytes];
        // Explicit casts of the sides of one page
        picture->width = (unsigned int)extent.sizes[extent.rank - 1u];
        picture->height = (unsigned int)extent.sizes[extent.rank - 2u];
        const unsigned int cut = ((extent.element_bytes == 2u) && (picture->bits <= 8u)) ? 8u : 0u;
        for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
        {
            // Explicit cast of a number of at most 16 bits
            picture->values[at] = (int)(read_number(&page[at * extent.element_bytes], extent.element_bytes, 0) >> cut);
        }
        answer = PICTURE_MADE;
    }
    platform_cell_released(bytes, READ_PLACE);
    return answer;
}

PictureAnswer picture_read(const char *path, Picture *picture, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return PICTURE_ABSENT;
    }
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(size + 1ULL, READ_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long got = 0ULL;
    PictureAnswer answer = (bytes == EMBED_NULL) ? PICTURE_NO_ROOM : PICTURE_UNREAD;
    if ((bytes != EMBED_NULL) && platform_file_read(path, bytes, size, &got) && (got == size))
    {
        const ReadKind kind = read_kind(bytes, size);
        if ((kind == READ_PNG) || (kind == READ_JPEG))
        {
            answer = read_raster(kind, bytes, size, picture, capacity);
        }
        else if (kind == READ_PGM)
        {
            answer = read_gray(bytes, size, picture, capacity);
        }
        else if (kind == READ_TIFF)
        {
            answer = read_tiff(path, picture, capacity);
        }
    }
    platform_cell_released(bytes, READ_PLACE);
    return answer;
}
