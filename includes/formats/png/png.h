// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png.h: a PNG file read into a raster. The call reads each color type at each bit depth, with Adam7 or without
// it. A palette's alpha and the one clear color of gray or of RGB give alpha. The raster takes the image at its own
// size, or at the largest size inside a bound with the same shape. A smaller raster takes the mean of each box of
// pixels by their alpha. A box with no alpha is 0 (png.c)
#ifndef GUI_PNG_H
#define GUI_PNG_H
#include "../../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct GuiPngCfg GuiPngCfg;

// the max pixels of an image's side that the call reads
#define GUI_PNG_SIDE_MAX 65536u

// The answers of a read. The first is a read that put the image into the raster. Then a file that is no PNG that the
// call reads, and an image past the max side or past the raster. Last, a read with no cell for its work
#define GUI_PNG_READ 0u
#define GUI_PNG_UNREAD 1u
#define GUI_PNG_LARGE 2u
#define GUI_PNG_NO_CELL 3u

// The `size` bytes of a PNG file read into `raster`, whose pixels hold `capacity` pixels. The raster's size fits
// inside `width_max` by `height_max`. The call takes its cells from `owner` and gives them back before it returns. The
// answer is GUI_PNG_READ, or why not, and a refusal leaves the raster as before
unsigned int gui_png_read(const GuiPngCfg *args);

struct GuiPngCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    GuiRaster *raster;
    unsigned long long capacity;
    unsigned int width_max;
    unsigned int height_max;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const GuiPngCfg *args);
} GuiPngNs;
EMBED_TABLE_LAYOUT(GuiPngNs, read);
EMBED_TABLE_STORAGE GuiPngNs gui_png EMBED_UNUSED = {
    .read = gui_png_read,
};

#endif
