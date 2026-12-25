// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jpeg.h: a JPEG file read into a raster. The call reads the baseline and the progressive forms with Huffman codes, at
// 8 bits a sample. The colors are gray, RGB, YCbCr, CMYK or YCCK. The raster takes the image at its own size, or at the
// largest size inside a bound with the same shape. A smaller raster takes the mean of each box of pixels. Each pixel is
// opaque (jpeg.c)
#ifndef JPEG_H
#define JPEG_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct JpegCfg JpegCfg;

// the max pixels of an image's side that the format writes
#define JPEG_SIDE_MAX 65535u

// The answers of a read. The first is a read that put the image into the raster. Then a file that is no JPEG that the
// call reads, and an image past the raster. Last, a read with no cell for its work
#define JPEG_READ 0u
#define JPEG_UNREAD 1u
#define JPEG_LARGE 2u
#define JPEG_NO_CELL 3u

// The units of a density: none, dots to the inch, and dots to the centimeter
#define JPEG_DENSITY_NONE 0u
#define JPEG_DENSITY_INCH 1u
#define JPEG_DENSITY_CENTIMETER 2u

// What the markers before the image give: its size, the count of its components, and its density with its unit. Where
// `inverted` is 1, a sample of CMYK is the light that its ink leaves, as the Adobe marker says
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int components;
    unsigned int density_across;
    unsigned int density_down;
    unsigned int density_unit;
    int inverted;
} JpegHead;

// The head of the `size` bytes of a JPEG file read into `head`. The answer is JPEG_READ or JPEG_UNREAD
unsigned int jpeg_head(const JpegCfg *args);
// The `size` bytes of a JPEG file read into `raster`, whose pixels hold `capacity` pixels. The raster's size fits
// inside `width_max` by `height_max`. The call takes its cell from `owner` and gives it back before it returns. A file
// that ends early gives the part of the image that it holds. The answer is JPEG_READ, or why not. A refusal leaves the
// size of the raster as before
unsigned int jpeg_read(const JpegCfg *args);

struct JpegCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    JpegHead *head;
    Raster *raster;
    unsigned long long capacity;
    unsigned int width_max;
    unsigned int height_max;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*head)(const JpegCfg *args);
    unsigned int (*read)(const JpegCfg *args);
} JpegNs;
EMBED_TABLE_LAYOUT(JpegNs, head, read);
EMBED_TABLE_STORAGE JpegNs formats_jpeg EMBED_UNUSED = {
    .head = jpeg_head,
    .read = jpeg_read,
};

#endif
