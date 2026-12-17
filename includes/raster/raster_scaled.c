// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_scaled.c: a raster put into a larger raster at a whole factor. A game draws at a small size and shows each
// pixel as a square. The call makes each row of the picture once from its row of the source. It then copies
// that row into the other rows of the square
#include "raster.h"

#include "memoria_operor/memoria_operor.h"

// `count` pixels of `row` set to `color`
static void scaled_filled(GuiColor *row, unsigned int count, GuiColor color)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        row[at] = color;
    }
}

unsigned int gui_raster_scaled(const GuiRasterScaledCfg *args)
{
    GuiRaster *const target = args->target;
    const GuiRaster *const source = args->source;
    if ((target->pixels == NULL) || (source->pixels == NULL) || (source->width == 0u) || (source->height == 0u) ||
        (source->width > target->width) || (source->height > target->height))
    {
        return 0u;
    }
    const unsigned int across = target->width / source->width;
    const unsigned int down = target->height / source->height;
    const unsigned int factor = (across < down) ? across : down;
    const unsigned int left = (target->width - (source->width * factor)) / 2u;
    const unsigned int top = (target->height - (source->height * factor)) / 2u;
    const unsigned int bottom = top + (source->height * factor);
    const unsigned int right = target->width - left - (source->width * factor);
    for (unsigned int y = 0u; y < target->height; y += 1u)
    {
        GuiColor *const row = target->pixels + ((unsigned long long)y * target->width);
        if ((y < top) || (y >= bottom))
        {
            scaled_filled(row, target->width, args->clear);
            continue;
        }
        if (((y - top) % factor) != 0u)
        {
            // the row repeats the row above it, the first row of its square
            memor.cpy(&(MemoriaCfg){
                .dst = row, .src = row - target->width, .bytes = (unsigned long long)target->width * sizeof(GuiColor)});
            continue;
        }
        const GuiColor *const from = source->pixels + ((unsigned long long)((y - top) / factor) * source->width);
        scaled_filled(row, left, args->clear);
        GuiColor *at = row + left;
        for (unsigned int x = 0u; x < source->width; x += 1u)
        {
            scaled_filled(at, factor, from[x]);
            at += factor;
        }
        scaled_filled(at, right, args->clear);
    }
    return factor;
}
