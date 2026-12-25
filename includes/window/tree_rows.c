// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_rows.c: the arrow and the lines of the rows of a tree (tree_rows.h)
#include "tree_rows.h"

// the place of a line in its step, in the page's pixels, at the middle of the arrow's box
#define TREE_ROW_LINE 7

void window_tree_rows_arrow(const TreeRowsCfg *args)
{
    Raster *const raster = args->raster;
    const Color color = args->color;
    const int half = args->side / 2;
    const Rect box = {args->x, args->y, args->side, args->side};
    const Rect met = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = box, .other = args->clip);
    if ((met.width != box.width) || (met.height != box.height))
    {
        return;
    }
    if (args->open)
    {
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x, .y0 = args->y + 1,
                   .x1 = args->x + half, .y1 = args->y + half + 1, .color = color);
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + half,
                   .y0 = args->y + half + 1, .x1 = args->x + args->side - 1, .y1 = args->y + 1, .color = color);
        return;
    }
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + 1, .y0 = args->y,
               .x1 = args->x + half + 1, .y1 = args->y + half, .color = color);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + half + 1,
               .y0 = args->y + half, .x1 = args->x + 1, .y1 = args->y + args->side - 1, .color = color);
}

int window_tree_rows_guides(const TreeRowsCfg *args)
{
    const int one = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = args->scale);
    const int step =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TREE_ROW_STEP, .scale = args->scale);
    const int in = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TREE_ROW_LINE, .scale = args->scale);
    int x = args->rect.x +
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TREE_ROW_PAD, .scale = args->scale);
    for (unsigned int level = 0u; level < args->depth; level += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                      .one = (Rect){x + in, args->rect.y, one, args->rect.height}, .other = args->clip),
                   .color = FRAME_FADED(args->palette->line, args->share));
        x += step;
    }
    return x;
}
