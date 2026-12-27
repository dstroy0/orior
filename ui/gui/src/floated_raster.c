// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// floated_raster.c: the raster of the floated tool's window and the pixels that it has room for. Each call of this
// file reads and writes them
#include "floated_raster.h"
#include "../../../includes/window/block.h"

typedef struct
{
    Raster raster;
    unsigned long long capacity;
} FloatedRaster;

// The raster of the floated window. Each call of this file reads and writes it
static FloatedRaster s_floated_raster;

int floated_raster_fit(const FloatedRasterCfg *args)
{
    if (s_floated_raster.raster.pixels == EMBED_NULL)
    {
        const unsigned int width_max = (args->width > args->width_max) ? args->width : args->width_max;
        const unsigned int height_max = (args->height > args->height_max) ? args->height : args->height_max;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_floated_raster.raster, .width = width_max,
                        .height = height_max, .part = BLOCK_FLOATED))
        {
            return 0;
        }
        s_floated_raster.capacity = (unsigned long long)width_max * height_max;
    }
    if (((unsigned long long)args->width * args->height) > s_floated_raster.capacity)
    {
        return 0;
    }
    s_floated_raster.raster.width = args->width;
    s_floated_raster.raster.height = args->height;
    return 1;
}

Raster *floated_raster_raster(const FloatedRasterCfg *args)
{
    (void)args;
    return &s_floated_raster.raster;
}

void floated_raster_reset(const FloatedRasterCfg *args)
{
    (void)args;
    s_floated_raster = (FloatedRaster){0};
}
