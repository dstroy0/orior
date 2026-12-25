// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ninepatch.h: the lines of a ninepatch image. The image has an edge of one pixel that is clear but for black lines.
// The line at the top and the line at the left give the part that stretches. The line at the foot and the line at the
// right give the place of the content (ninepatch.c)
#ifndef REDDO2D_NINEPATCH_H
#define REDDO2D_NINEPATCH_H
#include "../../graphics/raster/raster.h"
#include "atlas_pack.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dNinepatchCfg Reddo2dNinepatchCfg;

// The lines of `raster_read` read into the split and the pad of `image`. Each number counts the pixels inside the edge,
// from the side that it belongs to. An image with no line has no split and no pad. A pad equal to the split is none.
// The answer is REDDO2D_READ, or REDDO2D_UNREAD for an image below 3 by 3 pixels. It is REDDO2D_UNREAD too for a side
// with more than one line, or with a pixel that is not black and not clear
unsigned int reddo2d_ninepatch_read(const Reddo2dNinepatchCfg *args);
// the edge of `raster` taken off, and its other pixels put together at the start of its pixels
void reddo2d_ninepatch_stripped(const Reddo2dNinepatchCfg *args);
// the lines of the split and the pad of `image` drawn on the edge of `raster`, which is clear there
void reddo2d_ninepatch_drawn(const Reddo2dNinepatchCfg *args);

struct Reddo2dNinepatchCfg
{
    const Raster *raster_read;
    Raster *raster;
    Reddo2dAtlasImage *image;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dNinepatchCfg *args);
    void (*stripped)(const Reddo2dNinepatchCfg *args);
    void (*drawn)(const Reddo2dNinepatchCfg *args);
} Reddo2dNinepatchNs;
EMBED_TABLE_LAYOUT(Reddo2dNinepatchNs, read, stripped, drawn);
EMBED_TABLE_STORAGE Reddo2dNinepatchNs reddo2d_ninepatch EMBED_UNUSED = {
    .read = reddo2d_ninepatch_read,
    .stripped = reddo2d_ninepatch_stripped,
    .drawn = reddo2d_ninepatch_drawn,
};

#endif
