// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_batch.c: the selected lamp of the light batches over the frame of the game view (gameview_batch.h). The
// tiles are those of the compositor, and one pixel of the frame is one pixel of the window. The frame cuts the last
// tiles across and down
#include "gameview_batch.h"

// the lesser of two places
static int batch_lesser(int one, int other)
{
    return (one < other) ? one : other;
}

// The grid of the tiles of `shown` over the frame at `place`: a line at each side of a tile
static void batch_tiles_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const CompositorRect tiles = shown->batch_tiles;
    // a tile is 64 pixels, and the last side stands inside the frame
    const int side = (int)COMPOSITOR_TILE;
    const Rect frame = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = place, .other = args->rect);
    // a zoom below 1 takes `shrink` pixels of a tile for one pixel of the frame
    const int shrink = (int)shown->shrink;
    const int left = place.x + ((tiles.x * side) / shrink);
    const int top = place.y + ((tiles.y * side) / shrink);
    const int right = batch_lesser(left + ((tiles.width * side) / shrink), place.x + place.width - 1);
    const int bottom = batch_lesser(top + ((tiles.height * side) / shrink), place.y + place.height - 1);
    for (int column = 0; column <= tiles.width; column += 1)
    {
        const Rect line = {batch_lesser(left + ((column * side) / shrink), right), top, 1, bottom - top + 1};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = frame),
                   .color = args->palette->guide);
    }
    for (int row = 0; row <= tiles.height; row += 1)
    {
        const Rect line = {left, batch_lesser(top + ((row * side) / shrink), bottom), right - left + 1, 1};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = frame),
                   .color = args->palette->guide);
    }
}

void gameview_batch_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    if ((shown->batch_tiles.width > 0) && (shown->batch_tiles.height > 0))
    {
        batch_tiles_draw(args, place, shown);
    }
    const Rect frame = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = place, .other = args->rect);
    for (unsigned int index = 0u; index < shown->batch_edges; index += 1u)
    {
        R2dGameEditorBody edge;
        if (EMBED_CALL(r2d_game_editor.edge, R2dGameEditorCfg, .index = index, .body_out = &edge))
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = args->palette->warning,
                       .x0 = place.x + edge.x0, .y0 = place.y + edge.y0, .x1 = place.x + edge.x1,
                       .y1 = place.y + edge.y1, .clip = frame);
        }
    }
}
