// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// png.h: a PNG file read into a raster. The call reads each color type at each bit depth, with Adam7 or without
// it. A palette's alpha and the one clear color of gray or of RGB give alpha. The raster takes the image at its own
// size, or at the largest size inside a bound with the same shape. A smaller raster takes the mean of each box of
// pixels by their alpha. A box with no alpha is 0 (png.c)
#ifndef GUI_PNG_H
#define GUI_PNG_H
#include "../../../includes/raster/raster.h"
#include "../../cli/src/command_line/pool.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPngCfg GuiPngCfg;

// the max pixels of an image's side that the call reads
#define GUI_PNG_SIDE_MAX 65536u

// The `size` bytes of the PNG file `name` read into `raster`, whose pixels hold `capacity` pixels. The raster's size
// fits inside `width_max` by `height_max`. The call takes its cells from `owner` and gives them back before it
// returns. 1, or 0 with the raster as it was and why in `err_msg`
int gui_png_read(const GuiPngCfg *args);

struct GuiPngCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    const char *name;
    GuiRaster *raster;
    unsigned long long capacity;
    unsigned int width_max;
    unsigned int height_max;
    const CellOwner *owner;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*read)(const GuiPngCfg *args);
} GuiPngNs;
EMBED_TABLE_LAYOUT(GuiPngNs, read);
EMBED_TABLE_STORAGE GuiPngNs gui_png EMBED_UNUSED = {
    .read = gui_png_read,
};

#endif
