// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write.h: a raster written as a PNG file, for the pages of an atlas. The file is RGBA at 8 bits, with no Adam7,
// in one IDAT chunk. The pixels go as the raster holds them. The atlas says whether their colors carry their alpha.
//
// Each row takes the filter whose bytes have the least sum as signed bytes, from the five filters of the format. The
// rows go through deflate in a zlib wrapper. The caller takes the file's room once at the bound, before the write
// (png_write.c)
#ifndef REDDO2D_PNG_WRITE_H
#define REDDO2D_PNG_WRITE_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dPngCfg Reddo2dPngCfg;

// the most pixels of a side of a page that the write takes
#define REDDO2D_PNG_SIDE 16384u

// The bytes that the file of a raster of `width` by `height` takes at most. It is 0 where a side is 0 or past
// REDDO2D_PNG_SIDE
unsigned long long reddo2d_png_bound(const Reddo2dPngCfg *args);
// The raster `raster` written as a PNG file into `out`, which holds `room` bytes, with the bytes of the file into
// `size_out`. `level` is the level of the deflate, 0 for its default (deflate.h). The call takes its cell from `owner`
// and gives it back before it returns. The answer is REDDO2D_READ, or
// one of these refusals:
// - REDDO2D_RANGE for a side that is 0 or past REDDO2D_PNG_SIDE.
// - REDDO2D_TOO_LARGE where the file does not fit in `room`.
// - REDDO2D_NO_CELL where the pool has no cell for the rows.
unsigned int reddo2d_png_written(const Reddo2dPngCfg *args);

struct Reddo2dPngCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const CellOwner *owner;
    unsigned int level;
};

typedef struct
{
    unsigned long long (*bound)(const Reddo2dPngCfg *args);
    unsigned int (*written)(const Reddo2dPngCfg *args);
} Reddo2dPngNs;
EMBED_TABLE_LAYOUT(Reddo2dPngNs, bound, written);
EMBED_TABLE_STORAGE Reddo2dPngNs reddo2d_png EMBED_UNUSED = {
    .bound = reddo2d_png_bound,
    .written = reddo2d_png_written,
};

#endif
