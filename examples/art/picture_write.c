// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// picture_write.c: a picture as a PNG with the numbers that it has, as a TIFF of one strip, and as a JPEG
#include "codecs/deflate/deflate.h"
#include "codecs/zip/zip.h"
#include "formats/jpeg/jpeg_write.h"
#include "memoria_operor/memoria_operor.h"

#include "picture_file.h"

#define WRITE_PLACE platform_place_g_program_owner
// a chunk of a PNG has a length, a name and a check beside its data
#define WRITE_CHUNK 12u
#define WRITE_HEAD 13u
#define WRITE_SIGNATURE 8u
// the work of the deflate, as zlib has it at its best level
#define WRITE_LEVEL 9u
#define WRITE_MEMORY 8u
#define WRITE_WINDOW 15u
// a TIFF: the head of the file, its entries, and the bytes of one
#define WRITE_TIFF_HEAD 8u
#define WRITE_TIFF_ENTRIES 9u
#define WRITE_TIFF_ENTRY 12u
#define WRITE_TIFF_DATA (WRITE_TIFF_HEAD + 2u + (WRITE_TIFF_ENTRIES * WRITE_TIFF_ENTRY) + 4u)

// The bytes of a file in one cell, and how many it has so far
typedef struct
{
    unsigned char *bytes;
    unsigned long long count;
} WriteFile;

static unsigned char *write_taken(unsigned long long bytes)
{
    return (unsigned char *)platform_cell_taken(bytes, WRITE_PLACE, PLATFORM_TIER_TEMPORARY);
}

// `bytes` bytes of a number, the highest one first
static void write_large(WriteFile *file, unsigned long long number, unsigned int bytes)
{
    for (unsigned int at = bytes; at > 0u; at -= 1u)
    {
        // Explicit cast of one byte of the number
        file->bytes[file->count] = (unsigned char)((number >> (8u * (at - 1u))) & 0xFFu);
        file->count += 1u;
    }
}

// `bytes` bytes of a number, the lowest one first
static void write_small(WriteFile *file, unsigned long long number, unsigned int bytes)
{
    for (unsigned int at = 0u; at < bytes; at += 1u)
    {
        // Explicit cast of one byte of the number
        file->bytes[file->count] = (unsigned char)((number >> (8u * at)) & 0xFFu);
        file->count += 1u;
    }
}

// The name of a chunk goes in before its data, and its length and its check go in after the data is there
static unsigned long long write_chunk_begun(WriteFile *file, const char *name)
{
    const unsigned long long start = file->count;
    write_large(file, 0ULL, 4u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &file->bytes[file->count], .src = name, .bytes = 4u);
    file->count += 4u;
    return start;
}

static void write_chunk_ended(WriteFile *file, unsigned long long start)
{
    WriteFile length = {.bytes = file->bytes, .count = start};
    write_large(&length, file->count - start - 8ULL, 4u);
    write_large(file, zip_crc32(&file->bytes[start + 4ULL], file->count - start - 4ULL), 4u);
}

static PictureAnswer write_stored(const char *path, const WriteFile *file)
{
    return platform_file_written(path, file->bytes, file->count) ? PICTURE_MADE : PICTURE_ABSENT;
}

PictureAnswer picture_png_written(const char *path, const Picture *picture)
{
    static const unsigned char s_signature[WRITE_SIGNATURE] = {137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u};
    const unsigned int depth = (picture->bits > 8u) ? 2u : 1u;
    const unsigned long long numbers = (unsigned long long)picture->width * picture->channels;
    const unsigned long long raw = picture->height * ((numbers * depth) + 1ULL);
    // a stream that does not compress is longer than its input by less than this
    const unsigned long long room = raw + (raw / 8ULL) + 64ULL;
    WriteFile rows = {.bytes = write_taken(raw)};
    WriteFile file = {.bytes = write_taken(room + WRITE_SIGNATURE + WRITE_HEAD + (3ULL * WRITE_CHUNK))};
    PictureAnswer answer = PICTURE_NO_ROOM;
    if ((rows.bytes != EMBED_NULL) && (file.bytes != EMBED_NULL))
    {
        for (unsigned int row = 0u; row < picture->height; row += 1u)
        {
            // a filter of 0 leaves the numbers of the row as they are
            write_large(&rows, 0ULL, 1u);
            for (unsigned long long at = 0ULL; at < numbers; at += 1ULL)
            {
                // Explicit cast of a number from 0 to the highest of its bits
                write_large(&rows, (unsigned int)picture->values[(row * numbers) + at], depth);
            }
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file.bytes, .src = s_signature, .bytes = WRITE_SIGNATURE);
        file.count = WRITE_SIGNATURE;
        const unsigned long long head = write_chunk_begun(&file, "IHDR");
        write_large(&file, picture->width, 4u);
        write_large(&file, picture->height, 4u);
        write_large(&file, 8u * depth, 1u);
        // the color type is 0 for gray and 2 for RGB, and the compression, the filter and the order are 0
        write_large(&file, (picture->channels == PICTURE_RED_GREEN_BLUE) ? 2u : 0u, 1u);
        write_large(&file, 0ULL, 3u);
        write_chunk_ended(&file, head);
        const unsigned long long data = write_chunk_begun(&file, "IDAT");
        const DeflateZlibRequest request = {.in = rows.bytes,
                                            .in_bytes = raw,
                                            .out = &file.bytes[file.count],
                                            .out_capacity = room,
                                            .recipe = {WRITE_LEVEL, WRITE_MEMORY, WRITE_WINDOW, DEFLATE_ZLIB_DEFAULT}};
        const long long stream = deflate_zlib_encode(&request);
        if (stream > 0LL)
        {
            // Explicit cast of a count above 0
            file.count += (unsigned long long)stream;
            write_chunk_ended(&file, data);
            write_chunk_ended(&file, write_chunk_begun(&file, "IEND"));
            answer = write_stored(path, &file);
        }
    }
    platform_cell_released(file.bytes, WRITE_PLACE);
    platform_cell_released(rows.bytes, WRITE_PLACE);
    return answer;
}

// an entry of a TIFF with one value of 4 bytes
static void write_entry(WriteFile *file, unsigned int tag, unsigned long long value)
{
    write_small(file, tag, 2u);
    write_small(file, 4u, 2u);
    write_small(file, 1u, 4u);
    write_small(file, value, 4u);
}

PictureAnswer picture_tiff_written(const char *path, const Picture *picture)
{
    const unsigned long long pixels = (unsigned long long)picture->width * picture->height;
    WriteFile file = {.bytes = write_taken(WRITE_TIFF_DATA + (2ULL * pixels))};
    if (file.bytes == EMBED_NULL)
    {
        return PICTURE_NO_ROOM;
    }
    write_small(&file, 0x4949u, 2u);
    write_small(&file, 42u, 2u);
    write_small(&file, WRITE_TIFF_HEAD, 4u);
    write_small(&file, WRITE_TIFF_ENTRIES, 2u);
    write_entry(&file, 256u, picture->width);
    write_entry(&file, 257u, picture->height);
    write_entry(&file, 258u, 16u);
    write_entry(&file, 259u, 1u);
    write_entry(&file, 262u, 1u);
    write_entry(&file, 273u, WRITE_TIFF_DATA);
    write_entry(&file, 277u, 1u);
    write_entry(&file, 278u, picture->height);
    write_entry(&file, 279u, 2ULL * pixels);
    write_small(&file, 0ULL, 4u);
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // Explicit cast of a number from 0 to 65535
        write_small(&file, (unsigned int)picture->values[at], 2u);
    }
    const PictureAnswer answer = write_stored(path, &file);
    platform_cell_released(file.bytes, WRITE_PLACE);
    return answer;
}

PictureAnswer picture_jpeg_written(const char *path, const Picture *picture, unsigned int quality)
{
    const unsigned long long pixels = (unsigned long long)picture->width * picture->height;
    Color *const colors = (Color *)write_taken(pixels * EMBED_SIZEOF(Color));
    const Raster raster = {.width = picture->width, .height = picture->height, .pixels = colors};
    WriteFile file = {0};
    JpegWriteCfg write = {.width = picture->width,
                          .height = picture->height,
                          .raster = &raster,
                          .quality = quality,
                          .ground = 0xFFFFFFFFu,
                          .size_out = &file.count};
    PictureAnswer answer = PICTURE_NO_ROOM;
    write.room = formats_jpeg_write.bound(&write);
    file.bytes = write_taken(write.room + 1ULL);
    write.out = file.bytes;
    if ((colors != EMBED_NULL) && (file.bytes != EMBED_NULL))
    {
        for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
        {
            // one gray in each of the three colors, with no part of it clear
            colors[at] = 0xFF000000u | ((unsigned int)picture->values[at] * 0x010101u);
        }
        answer = (formats_jpeg_write.written(&write) == JPEG_WRITTEN) ? write_stored(path, &file) : PICTURE_UNREAD;
    }
    platform_cell_released(file.bytes, WRITE_PLACE);
    platform_cell_released(colors, WRITE_PLACE);
    return answer;
}
