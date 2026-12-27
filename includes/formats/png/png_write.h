// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write.h: a raster written as a PNG file. The file is RGBA at 8 bits, with no Adam7, in one IDAT chunk. The pixels
// go as the raster holds them, and the caller knows whether their colors carry their alpha.
//
// Each row takes the filter whose bytes have the least sum as signed bytes, from the five filters of the format. The
// rows go through deflate in a zlib wrapper. The caller takes the file's room once at the bound, before the write
// (png_write.c)
#ifndef PNG_WRITE_H
#define PNG_WRITE_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct PngWriteCfg PngWriteCfg;

// the most pixels of a side of an image that the write takes
#define PNG_WRITE_SIDE 16384u

// The answers of a write. The first is a write that put the file. Then a side outside its range, a room below the
// bound, and no cell for the rows
#define PNG_WRITTEN 0u
#define PNG_WRITE_RANGE 1u
#define PNG_WRITE_LARGE 2u
#define PNG_WRITE_NO_CELL 3u

// The bytes that the file of a raster of `width` by `height` takes at most. It is 0 where a side is 0 or past
// PNG_WRITE_SIDE
unsigned long long png_write_bound(const PngWriteCfg *args);
// The raster `raster` written as a PNG file into `out` of `room` bytes, with the bytes of the file into `size_out`.
// `level` is the level of the deflate, 0 for its default (deflate.h). The answer is PNG_WRITTEN, or why not, and a
// refusal writes no size
unsigned int png_written(const PngWriteCfg *args);

struct PngWriteCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    unsigned int level;
};

typedef struct
{
    unsigned long long (*bound)(const PngWriteCfg *args);
    unsigned int (*written)(const PngWriteCfg *args);
} PngWriteNs;
EMBED_TABLE_LAYOUT(PngWriteNs, bound, written);
EMBED_TABLE_STORAGE PngWriteNs formats_png_write EMBED_UNUSED = {
    .bound = png_write_bound,
    .written = png_written,
};

#endif
