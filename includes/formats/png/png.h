// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png.h: a PNG file read into a raster. The call reads each color type at each bit depth, with Adam7 or without
// it. A palette's alpha and the one clear color of gray or of RGB give alpha. The raster takes the image at its own
// size, or at the largest size inside a bound with the same shape. A smaller raster takes the mean of each box of
// pixels by their alpha. A box with no alpha is 0 (png.c)
#ifndef PNG_H
#define PNG_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct PngCfg PngCfg;

// the max pixels of an image's side that the call reads
#define PNG_SIDE_MAX 65536u

// The answers of a read. The first is a read that put the image into the raster. Then a file that is no PNG that the
// call reads, and an image past the max side or past the raster. Last, a read with no cell for its work
#define PNG_READ 0u
#define PNG_UNREAD 1u
#define PNG_LARGE 2u
#define PNG_NO_CELL 3u

// The `size` bytes of a PNG file read into `raster`, whose pixels hold `capacity` pixels. The raster's size fits
// inside `width_max` by `height_max`. The call takes its cells from `owner` and gives them back before it returns. The
// answer is PNG_READ, or why not, and a refusal leaves the raster as before
unsigned int png_read(const PngCfg *args);

struct PngCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    Raster *raster;
    unsigned long long capacity;
    unsigned int width_max;
    unsigned int height_max;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const PngCfg *args);
} PngNs;
EMBED_TABLE_LAYOUT(PngNs, read);
EMBED_TABLE_STORAGE PngNs formats_png EMBED_UNUSED = {
    .read = png_read,
};

#endif
