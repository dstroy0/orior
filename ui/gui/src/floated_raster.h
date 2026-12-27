// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// floated_raster.h: the raster of the floated tool's window. floated_raster.c holds the raster and the pixels that it
// has room for. The raster sits in its part of the window's block
#ifndef GUI_FLOATED_RASTER_H
#define GUI_FLOATED_RASTER_H
#include "../../../includes/graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct FloatedRasterCfg FloatedRasterCfg;

// The raster sized to the floated window's client, `width` by `height`. The first call takes the raster's part of the
// window's block, with room for `width_max` by `height_max`, the largest monitor's size. The pixels stay for as long
// as the window does, because the system shows them again each time that it paints. 1, or 0 with the size as it was
// where the block has no room or the size passes the room
int floated_raster_fit(const FloatedRasterCfg *args);
// The raster of the floated window. The window draws into it. Its pixels are EMBED_NULL until the first fit
Raster *floated_raster_raster(const FloatedRasterCfg *args);
// The raster is empty. The call gives no pages back: the window gives its block back whole
void floated_raster_reset(const FloatedRasterCfg *args);

struct FloatedRasterCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int width_max;
    unsigned int height_max;
};

typedef struct
{
    int (*fit)(const FloatedRasterCfg *args);
    Raster *(*raster)(const FloatedRasterCfg *args);
    void (*reset)(const FloatedRasterCfg *args);
} FloatedRasterNs;
EMBED_TABLE_LAYOUT(FloatedRasterNs, fit, raster, reset);
EMBED_TABLE_STORAGE FloatedRasterNs gui_floated_raster EMBED_UNUSED = {
    .fit = floated_raster_fit,
    .raster = floated_raster_raster,
    .reset = floated_raster_reset,
};

#endif
