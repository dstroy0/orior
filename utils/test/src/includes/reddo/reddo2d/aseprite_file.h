// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite_file.h: a file of Aseprite for the checks of its import. It holds the bytes of a small sprite, and the calls
// that write a file part by part. Each check has the file, its tables and the last page of an import in the statics
// of this header
#ifndef ASEPRITE_FILE_H
#define ASEPRITE_FILE_H
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/aseprite_internal.h"
#include "../../../ui/cli/cli_check.h"
#include "endian/endian.h"

// the bytes of a file that the check writes or reads, at most
#define ASEPRITE_FILE_BYTES 65536u

// a sprite of 2 by 2 with 2 frames, 2 layers, a tag, a raw cel, a zlib cel and a linked cel
#define TINY_BYTES 355u
static const unsigned char s_tiny[TINY_BYTES] = {
    0x63, 0x01, 0x00, 0x00, 0xe0,        0xa5, 0x02,        0x00, 0x02, 0x00,         0x02, 0x00, 0x20, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x64, [34] = 0x01, 0x01, [40] = 0x10, 0x00, 0x10, [128] = 0xbb, 0x00, 0x00, 0x00, 0xfa, 0xf1,
    0x05, 0x00, 0x64, 0x00, 0x00,        0x00, 0x05,        0x00, 0x00, 0x00,         0x19, 0x00, 0x00, 0x00, 0x04,
    0x20, 0x03, 0x00, 0x00, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0xff, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x61,        0x19, 0x00,        0x00, 0x00, 0x04,         0x20, 0x03, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,        0x00, 0x01,        0x00, 0xff, 0x00,         0x00, 0x00, 0x01, 0x00, 0x62,
    0x26, 0x00, 0x00, 0x00, 0x18,        0x20, 0x01,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x00,        0x02, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x03, 0x00,        0x72, 0x75,        0x6e, 0x2a, 0x00,         0x00, 0x00, 0x05, 0x20, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,        0xff, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x02, 0x00, 0xc8,        0x64, 0x32,        0xff, 0xc8, 0x64,         0x32, 0xff, 0xc8, 0x64, 0x32,
    0xff, 0xc8, 0x64, 0x32, 0xff,        0x29, 0x00,        0x00, 0x00, 0x05,         0x20, 0x01, 0x00, 0x01, 0x00,
    0x00, 0x00, 0xff, 0x02, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x78, 0x01, 0x01, 0x04,        0x00, 0xfb,        0xff, 0x64, 0xc8,         0x64, 0x80, 0x05, 0x34, 0x02,
    0x11, 0x28, 0x00, 0x00, 0x00,        0xfa, 0xf1,        0x01, 0x00, 0xc8,         0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x18, 0x00, 0x00,        0x00, 0x05,        0x20, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0xff,
    0x01, 0x00, 0x00, 0x00, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00};

// the bytes of the file that the check writes or reads, and their count
static unsigned char s_file[ASEPRITE_FILE_BYTES];
static unsigned int s_size;
static Aseprite s_ase;

// `width` bytes of `value`, little endian, put after the last byte of the file
EMBED_INLINE void put(unsigned int width, unsigned int value)
{
    if ((s_size + width) <= ASEPRITE_FILE_BYTES)
    {
        // a width of 1, 2 or 4 is a value of the enumeration of widths
        EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value,
                   .width = (mmgr_endian_width)width);
        s_size += width;
    }
}

// `count` bytes of 0 put after the last byte of the file
EMBED_INLINE void zeros_put(unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        put(1u, 0u);
    }
}

// the text `text` put as its count of bytes and its bytes
EMBED_INLINE void text_put(const char *text)
{
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = ASEPRITE_FILE_BYTES);
    put(2u, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_size, .src = text, .bytes = length);
    s_size += length;
}

// a file begun with its header, with the clear index 0
EMBED_INLINE void file_begun(unsigned int frames, unsigned int width, unsigned int height, unsigned int depth,
                             unsigned int flags)
{
    s_size = 0u;
    put(4u, 0u);
    put(2u, 0xa5e0u);
    put(2u, frames);
    put(2u, width);
    put(2u, height);
    put(2u, depth);
    put(4u, flags);
    put(2u, 70u);
    zeros_put(108u);
}

// a frame of `chunks` chunks begun, with its time: its place, which the end of the frame takes
EMBED_INLINE unsigned int frame_begun(unsigned int chunks, unsigned int duration)
{
    const unsigned int start = s_size;
    put(4u, 0u);
    put(2u, 0xf1fau);
    put(2u, chunks);
    put(2u, duration);
    put(2u, 0u);
    put(4u, 0u);
    return start;
}

// a chunk begun: its place, which the end of the chunk takes
EMBED_INLINE unsigned int chunk_begun(unsigned int type)
{
    const unsigned int start = s_size;
    put(4u, 0u);
    put(2u, type);
    return start;
}

// the frame or the chunk at `start` ended: its size goes into its first bytes
EMBED_INLINE void part_ended(unsigned int start)
{
    const unsigned int end = s_size;
    s_size = start;
    put(4u, end - start);
    s_size = end;
}

EMBED_INLINE void layer_put(unsigned int flags, unsigned int type, unsigned int level, unsigned int blend,
                            unsigned int opacity, const char *name)
{
    const unsigned int start = chunk_begun(ASE_CHUNK_LAYER);
    put(2u, flags);
    put(2u, type);
    put(2u, level);
    put(4u, 0u);
    put(2u, blend);
    put(1u, opacity);
    zeros_put(3u);
    text_put(name);
    part_ended(start);
}

// the fields of a cel up to those of its type
EMBED_INLINE unsigned int cel_begun(unsigned int layer, embed_i32 x, embed_i32 y, unsigned int opacity,
                                    unsigned int type, embed_i32 z)
{
    const unsigned int start = chunk_begun(ASE_CHUNK_CEL);
    put(2u, layer);
    // the low 16 bits of a number with a sign are its bytes in the file
    put(2u, (unsigned int)x & 0xffffu);
    put(2u, (unsigned int)y & 0xffffu);
    put(1u, opacity);
    put(2u, type);
    put(2u, (unsigned int)z & 0xffffu);
    zeros_put(5u);
    return start;
}

// a raw cel of one pixel of `width` bytes
EMBED_INLINE void pixel_put(unsigned int layer, embed_i32 x, embed_i32 z, unsigned int width, unsigned int pixel)
{
    const unsigned int start = cel_begun(layer, x, 0, 255u, ASE_CEL_RAW, z);
    put(2u, 1u);
    put(2u, 1u);
    put(width, pixel);
    part_ended(start);
}

EMBED_INLINE void linked_put(unsigned int layer, unsigned int frame)
{
    const unsigned int start = cel_begun(layer, 0, 0, 255u, ASE_CEL_LINKED, 0);
    put(2u, frame);
    part_ended(start);
}

// the count of the cels that an import noted, and the last reason and the last place of them
static unsigned int s_noted;
static unsigned int s_reason;
static unsigned int s_noted_at;

static void cel_noted(void *context, unsigned int reason, unsigned int at)
{
    (void)context;
    s_noted += 1u;
    s_reason = reason;
    s_noted_at = at;
}

// the `size` bytes at `bytes` read into s_ase, whose tables stay up to file_ended: the answer
EMBED_INLINE unsigned int file_read(const unsigned char *bytes, unsigned int size)
{
    s_noted = 0u;
    return aseprite_read(
        &s_ase, &(Reddo2dAsepriteCfg){.bytes = bytes, .length = size, .owner = g_view_owner, .noted = cel_noted});
}

EMBED_INLINE void file_ended(void)
{
    aseprite_ended(&s_ase, g_view_owner);
}

// the last page of an import, with its size and its pixels up to ASEPRITE_FILE_PIXELS, and the count of the pages
#define ASEPRITE_FILE_PIXELS 4096u
typedef struct
{
    unsigned int pages;
    unsigned int width;
    unsigned int height;
    Color pixels[ASEPRITE_FILE_PIXELS];
} CheckPage;
static CheckPage s_page;

// the page `page` of an import kept in s_page
static unsigned int page_kept(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    s_page.pages = page + 1u;
    s_page.width = raster->width;
    s_page.height = raster->height;
    const embed_word count = (embed_word)raster->width * raster->height;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_page.pixels, .src = raster->pixels,
               .bytes = ((count < ASEPRITE_FILE_PIXELS) ? count : ASEPRITE_FILE_PIXELS) * EMBED_SIZEOF(Color));
    return REDDO2D_READ;
}

// the file of the check with the import: the answer, with the place of its byte into `at`
EMBED_INLINE unsigned int imported(unsigned int size, unsigned int *at)
{
    s_noted = 0u;
    return EMBED_CALL(reddo2d_aseprite.imported, Reddo2dAsepriteCfg, .bytes = s_file, .length = size,
                      .page_put = page_kept, .noted = cel_noted, .owner = g_view_owner, .at_out = at);
}

// the fixture put into the file of the check with the byte `at` set to `value`, and its import
EMBED_INLINE unsigned int tiny_damaged(unsigned int at, unsigned int value, unsigned int *refused_at)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_tiny, .bytes = TINY_BYTES);
    // the check gives a value of a byte
    s_file[at] = (unsigned char)value;
    return imported(TINY_BYTES, refused_at);
}

// the sample `file` read into the file of the check: 1, or 0 where it is not there
EMBED_INLINE int sample_read(const char *file)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, "../aseprite_samples/");
    mmgr_line_put(&line, file);
    (void)mmgr_line_finish(&line);
    unsigned long long size = 0ULL;
    const int read = platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size);
    // a sample is a few hundred bytes
    s_size = (unsigned int)size;
    return read;
}

#endif
