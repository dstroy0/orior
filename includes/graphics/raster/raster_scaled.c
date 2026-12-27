// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_scaled.c: a raster put into a larger raster at a whole factor. A game draws at a small size and shows each
// pixel as a square. The call makes each row of the picture once from its row of the source. It then copies
// that row into the other rows of the square
#include "raster.h"

#include "memoria_operor/memoria_operor.h"

// `count` pixels of `row` set to `color`
static void scaled_filled(Color *row, unsigned int count, Color color)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        row[at] = color;
    }
}

// The rectangle `part` of the source, cut to the source, put into the target at `factor` with the picture's top left
// at `left`, `top`. Each row of a square comes once from its row of the source, and the rows under it copy it. The
// target rectangle that it wrote goes into `written`
static void scaled_part(const RasterScaledCfg *args, unsigned int factor, unsigned int left, unsigned int top,
                        Rect *written)
{
    Raster *const target = args->target;
    const Raster *const source = args->source;
    const Rect *const part = args->part;
    // a raster's sides are far inside an int
    const int from_x = (part->x > 0) ? part->x : 0;
    const int from_y = (part->y > 0) ? part->y : 0;
    const int to_x = ((part->x + part->width) < (int)source->width) ? (part->x + part->width) : (int)source->width;
    const int to_y = ((part->y + part->height) < (int)source->height) ? (part->y + part->height) : (int)source->height;
    *written = (Rect){0, 0, 0, 0};
    if ((to_x <= from_x) || (to_y <= from_y))
    {
        return;
    }
    // the cut part lies inside the source, and thus each place is not negative
    const unsigned int columns = (unsigned int)(to_x - from_x) * factor;
    const unsigned long long row_bytes = (unsigned long long)columns * EMBED_SIZEOF(Color);
    for (unsigned int y = (unsigned int)from_y; y < (unsigned int)to_y; y += 1u)
    {
        const Color *const from = source->pixels + ((unsigned long long)y * source->width) + (unsigned int)from_x;
        Color *const first = target->pixels + ((unsigned long long)(top + (y * factor)) * target->width) + left +
                             ((unsigned int)from_x * factor);
        Color *at = first;
        for (unsigned int x = 0u; x < (unsigned int)(to_x - from_x); x += 1u)
        {
            scaled_filled(at, factor, from[x]);
            at += factor;
        }
        for (unsigned int line = 1u; line < factor; line += 1u)
        {
            memor.cpy(&(MemoriaCfg){
                .dst = first + ((unsigned long long)line * target->width), .src = first, .bytes = row_bytes});
        }
    }
    // the written part lies inside the target, whose sides are far inside an int
    *written = (Rect){(int)(left + ((unsigned int)from_x * factor)), (int)(top + ((unsigned int)from_y * factor)),
                      (int)columns, (int)((unsigned int)(to_y - from_y) * factor)};
}

unsigned int raster_scaled(const RasterScaledCfg *args)
{
    Raster *const target = args->target;
    const Raster *const source = args->source;
    if ((target->pixels == EMBED_NULL) || (source->pixels == EMBED_NULL) || (source->width == 0u) ||
        (source->height == 0u) || (source->width > target->width) || (source->height > target->height))
    {
        return 0u;
    }
    const unsigned int across = target->width / source->width;
    const unsigned int down = target->height / source->height;
    const unsigned int factor = (across < down) ? across : down;
    const unsigned int left = (target->width - (source->width * factor)) / 2u;
    const unsigned int top = (target->height - (source->height * factor)) / 2u;
    Rect written = {0, 0, 0, 0};
    if (args->part != EMBED_NULL)
    {
        scaled_part(args, factor, left, top, &written);
        if (args->written_out != EMBED_NULL)
        {
            *args->written_out = written;
        }
        return factor;
    }
    if (args->written_out != EMBED_NULL)
    {
        // a raster's sides are far inside an int
        *args->written_out = (Rect){0, 0, (int)target->width, (int)target->height};
    }
    const unsigned int bottom = top + (source->height * factor);
    const unsigned int right = target->width - left - (source->width * factor);
    for (unsigned int y = 0u; y < target->height; y += 1u)
    {
        Color *const row = target->pixels + ((unsigned long long)y * target->width);
        if ((y < top) || (y >= bottom))
        {
            scaled_filled(row, target->width, args->clear);
            continue;
        }
        if (((y - top) % factor) != 0u)
        {
            // the row repeats the row above it, the first row of its square
            memor.cpy(&(MemoriaCfg){.dst = row,
                                    .src = row - target->width,
                                    .bytes = (unsigned long long)target->width * EMBED_SIZEOF(Color)});
            continue;
        }
        const Color *const from = source->pixels + ((unsigned long long)((y - top) / factor) * source->width);
        scaled_filled(row, left, args->clear);
        Color *at = row + left;
        for (unsigned int x = 0u; x < source->width; x += 1u)
        {
            scaled_filled(at, factor, from[x]);
            at += factor;
        }
        scaled_filled(at, right, args->clear);
    }
    return factor;
}
