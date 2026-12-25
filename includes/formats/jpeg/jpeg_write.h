// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jpeg_write.h: a raster written as a JPEG file, for an exported image or a frame of a video. The file is the baseline
// form in YCbCr, as JFIF gives it, with the Huffman tables of T.81. A quality from JPEG_WRITE_WHOLE on keeps the color
// of each pixel. A lower quality keeps one color for each square of four pixels.
//
// The raster takes premultiplied pixels, whose colors carry their alpha. The file holds no alpha, and each pixel goes
// over the ground. The caller takes the room of the file once at the bound, before the write (jpeg_write.c)
#ifndef JPEG_WRITE_H
#define JPEG_WRITE_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct JpegWriteCfg JpegWriteCfg;

// the most pixels of a side of an image that the write takes
#define JPEG_WRITE_SIDE 16384u
// the best quality, and the lowest one that keeps the color of each pixel. The lowest quality is 1
#define JPEG_WRITE_BEST 100u
#define JPEG_WRITE_WHOLE 90u

// The answers of a write. The first is a write that put the file. Then a value outside its range, and a room below the
// bound
#define JPEG_WRITTEN 0u
#define JPEG_WRITE_RANGE 1u
#define JPEG_WRITE_LARGE 2u

// The bytes that the file of a raster of `width` by `height` takes at most at `quality`. It is 0 where a side is 0 or
// past JPEG_WRITE_SIDE, or where the quality is outside its range
unsigned long long jpeg_write_bound(const JpegWriteCfg *args);
// The raster `raster` written as a JPEG file into `out` of `room` bytes, with the bytes of the file into `size_out`. Its
// size is `width` by `height`. The call takes no cell. The answer is JPEG_WRITTEN, or why not, and a refusal writes no
// size
unsigned int jpeg_written(const JpegWriteCfg *args);

struct JpegWriteCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned int quality;
    Color ground;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*bound)(const JpegWriteCfg *args);
    unsigned int (*written)(const JpegWriteCfg *args);
} JpegWriteNs;
EMBED_TABLE_LAYOUT(JpegWriteNs, bound, written);
EMBED_TABLE_STORAGE JpegWriteNs formats_jpeg_write EMBED_UNUSED = {
    .bound = jpeg_write_bound,
    .written = jpeg_written,
};

#endif
