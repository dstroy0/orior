// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image.c: an image drawn into its place on a raster (image.h)
#include "image.h"

#include "../graphics/compositor/compositor.h"
#include "../graphics/raster/raster_smooth.h"
#include "../platform/platform_pool.h"

void window_image_draw(const WindowImageCfg *args)
{
    Raster *const raster = args->raster;
    const WindowImage source = args->source;
    Rect shown = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip);
    shown = EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = raster->clip)
                ? shown
                : EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = shown, .other = raster->clip);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = shown) || (source.width == 0u) ||
        (source.height == 0u))
    {
        return;
    }
    // the place has sides above 0, as a part of it shows
    const unsigned int wide = (unsigned int)args->place.width;
    const unsigned int high = (unsigned int)args->place.height;
    const int means = args->means && ((wide < source.width) || (high < source.height));
    const int sized = (wide != source.width) || (high != source.height);
    if ((args->smoothing != 0u) && (means || (sized && (args->smoothing != RASTER_SMOOTH_NEAREST))))
    {
        window_image_smoothed(args, shown);
        return;
    }
    // the shown rectangle is inside the raster, and its sides are not negative
    const unsigned int across = (unsigned int)shown.width;
    Color *const row = g_platform_guard->temporary_buf_alloc(((embed_word)source.width + across) * EMBED_SIZEOF(Color),
                                                             g_raster_owner);
    if (row == EMBED_NULL)
    {
        return;
    }
    Color *const sample = row + source.width;
    const long long place_width = args->place.width;
    const long long place_height = args->place.height;
    unsigned int read = 0xffffffffu;
    for (int line = shown.y; line < shown.y + shown.height; line += 1)
    {
        // a place inside the image maps to a row of its source, far inside an unsigned int
        const unsigned int from =
            (unsigned int)(((long long)(line - args->place.y) * (long long)source.height) / place_height);
        if (from != read)
        {
            read = from;
            if (!args->row(&(WindowImageRowCfg){
                    .page = source.page, .x = source.x, .y = source.y + from, .width = source.width, .out = row}))
            {
                break;
            }
            for (unsigned int column = 0u; column < across; column += 1u)
            {
                const long long inside = (long long)(shown.x - args->place.x) + (long long)column;
                // a place inside the image maps to a pixel of its source row, below its width
                sample[column] = row[(unsigned int)((inside * (long long)source.width) / place_width)];
            }
        }
        // the row is inside the raster, as the shown rectangle is
        EMBED_CALL(compositor_blend.over, CompositorOverCfg,
                   .target = &raster->pixels[((unsigned int)line * raster->width) + (unsigned int)shown.x],
                   .source = sample, .count = across);
    }
    g_platform_guard->buf_release(row, g_raster_owner);
}
