// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hover.c: the hover panel, its box positioned under its word as the panels over the editor carry it
#include "hover.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/window/frame.h"

// The hover of the program. It keeps the panel that the panels gave last, and the panel shown (EMBED_NULL for none). It
// also keeps the rectangle of the box that the call drew last
typedef struct
{
    HoverPanel held;
    const HoverPanel *panel;
    Rect rect;
} GuiHover;

static GuiHover s_hover;

void gui_hover_init(const GuiHoverCfg *args)
{
    (void)args;
    memor.set(&(MemoriaCfg){.dst = &s_hover, .val = 0, .bytes = EMBED_SIZEOF(s_hover)});
}

int gui_hover_take(const GuiHoverCfg *args)
{
    (void)args;
    s_hover.panel = servers_panels_hover(&(ServersPanelsCfg){.hover_out = &s_hover.held}) ? &s_hover.held : EMBED_NULL;
    return s_hover.panel != EMBED_NULL;
}

void gui_hover_end(const GuiHoverCfg *args)
{
    (void)args;
    s_hover.panel = EMBED_NULL;
}

const HoverPanel *gui_hover_shown(const GuiHoverCfg *args)
{
    (void)args;
    return s_hover.panel;
}

const HoverPanel *gui_hover_held(const GuiHoverCfg *args)
{
    (void)args;
    return &s_hover.held;
}

void gui_hover_box_clear(const GuiHoverCfg *args)
{
    (void)args;
    s_hover.rect = (Rect){0, 0, 0, 0};
}

int gui_hover_holds(const GuiHoverCfg *args)
{
    return (s_hover.panel != EMBED_NULL) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_hover.rect, .x = args->x, .y = args->y);
}

int gui_hover_meets(const GuiHoverCfg *args)
{
    return (s_hover.panel != EMBED_NULL) && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                                                        .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                                                           .one = s_hover.rect, .other = args->rect));
}

void gui_hover_draw(const GuiHoverRasterCfg *args)
{
    int scale = args->scale;
    const HoverPanel *const panel = s_hover.panel;
    if (panel == EMBED_NULL)
    {
        return;
    }
    const int pad_x = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_HOVER_PAD_X, .scale = scale);
    const int pad_y = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_HOVER_PAD_Y, .scale = scale);
    int pixel_width = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_HOVER_WIDTH, .scale = scale);
    pixel_width = (pixel_width > args->bounds.width) ? args->bounds.width : pixel_width;
    const int inner = pixel_width - (2 * pad_x);
    const int measured = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = EMBED_NULL,
                                    .palette = args->palette, .text = panel->text, .length = panel->length, .x = 0,
                                    .y = 0, .pixel_width = inner, .scale = scale, .clip = args->bounds);
    int pixel_height = measured + (2 * pad_y);
    const int max = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_HOVER_HEIGHT, .scale = scale);
    pixel_height = (pixel_height > max) ? max : pixel_height;
    s_hover.rect =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = args->anchor, .pixel_width = pixel_width,
                   .pixel_height = pixel_height, .back = 0, .bounds = args->bounds, .above = 0, .scale = scale);
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = args->raster, .palette = args->palette, .rect = s_hover.rect,
               .scale = scale);
    const Rect clip =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){s_hover.rect.x + pad_x, s_hover.rect.y + pad_y, inner, pixel_height - (2 * pad_y)},
                   .other = args->bounds);
    (void)EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = args->raster, .palette = args->palette,
                     .text = panel->text, .length = panel->length, .x = s_hover.rect.x + pad_x,
                     .y = s_hover.rect.y + pad_y, .pixel_width = inner, .scale = scale, .clip = clip);
}
