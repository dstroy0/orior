// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// controls.c: the three window controls at the right end of the top menu. Each is its glyph in a box of
// CONTROL_GLYPH pixels, centered in its button under its bead. Minimize is a line across the middle, maximize a
// square, and close two diagonals, as the icons of the page draw them
#include "controls.h"
#include "lights.h"

#include "block.h"

typedef struct
{
    const WindowFrame *frame;
    const Rect *controls;
    unsigned int which;
} ControlsCtx;

// the rectangle of the control `which` among the frame's controls. A hidden control's has no width, and no point is on
// it
EMBED_INLINE Rect controls_button(const ControlsCtx *args)
{
    const int pixel_width =
        args->frame->controls_hidden ? 0
                                     : EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                  .pixels = CONTROL_WIDTH, .scale = args->frame->scale);
    const int gap =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = CONTROL_GAP, .scale = args->frame->scale);
    // the row that holds the control: the one passed in, else the row of the frame. The index of a control is one of
    // three
    const Rect controls = (args->controls != NULL) ? *args->controls : args->frame->controls;
    const int at = controls.x + ((int)args->which * (pixel_width + gap));
    const Rect button = {at, controls.y, pixel_width, controls.height};
    return button;
}

// The beads of the controls arranged, one for each control at its rest place on the top menu row, where the row has
// no claim. Each sits on the side of the top menu tools, centered on the control, and the lights of the window light
// it. The frames of a control bake the first time that the call draws it
EMBED_INLINE void controls_beads_positioned(const ControlsRasterCfg *args)
{
    const WindowFrame *const frame = args->frame;
    const int scale = frame->scale;
    const int side = frame->top_menu_tools.height;
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = scale);
    const int reach = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_REACH, .scale = scale);
    const int rest_y = ((frame->top_menu.height - side) / 2) - pad;
    Rect cells[WINDOW_CONTROLS];
    for (unsigned int which = CONTROL_MINIMIZE; which <= CONTROL_CLOSE; which += 1u)
    {
        const Rect button =
            EMBED_CALL(controls_button, ControlsCtx, .frame = frame, .controls = &frame->controls_rest, .which = which);
        cells[which] = (Rect){button.x + ((button.width - side) / 2) - pad, rest_y, 0, 0};
    }
    Light lights[LIGHTS_MAX];
    const unsigned int light_count =
        EMBED_CALL(lights_table.lights, LightsCfg, .lights = lights, .frame = frame);
    // the sides are a few pixels, which an unsigned int holds; the atlas's pixels over the third segment of the
    // block's bead part
    const ButtonsBakeCfg sizes = {.width = (unsigned int)side,
                                     .height = (unsigned int)side,
                                     .pad = (unsigned int)pad,
                                     .reach = (reach < 3) ? 3u : (unsigned int)reach,
                                     .tools = WINDOW_CONTROLS};
    unsigned char *const span = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_BEAD, .segment = 2u,
                                           .bytes = buttons_bake_table.bytes(&sizes));
    (void)EMBED_CALL(buttons_bake_table.bake, ButtonsBakeCfg, .buttons = args->buttons, .palette = args->palette,
                     .width = sizes.width, .height = sizes.height, .pad = sizes.pad, .reach = sizes.reach,
                     .cells = cells, .tools = sizes.tools, .lights = lights, .light_count = light_count,
                     .pixels = (Color *)(void *)span);
}

void controls_draw(const ControlsRasterCfg *args)
{
    // the system's title bar holds the controls of a window that it decorates
    if (args->frame->controls_hidden)
    {
        return;
    }
    EMBED_CALL(controls_beads_positioned, ControlsRasterCfg, .buttons = args->buttons, .palette = args->palette,
               .frame = args->frame);
    const int box =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = CONTROL_GLYPH, .scale = args->frame->scale);
    // the controls' pane positions no glass and casts no shadow behind the beads: the beads are on the table alone
    const Color text_color = FRAME_FADED(args->palette->status_text, args->frame->controls_alpha);
    // each control's bead is on the top menu tools' side, centred on the control, as faded as its glyph
    const int side = args->frame->top_menu_tools.height;
    const int pad =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = args->frame->scale);
    for (unsigned int which = CONTROL_MINIMIZE; which <= CONTROL_CLOSE; which += 1u)
    {
        const Rect button = EMBED_CALL(controls_button, ControlsCtx, .frame = args->frame, .which = which);
        const int left = button.x + ((button.width - box) / 2);
        const int top = button.y + ((button.height - box) / 2);
        // the glyphs' strokes in the box, as the icons are in theirs of sixteen: the line at 3.5..12.5 by 8, the
        // square at 4..12, the diagonals from 4.2 to 11.8
        const int low = left + ((box * 4) / 16);
        const int high = left + ((box * 12) / 16) - 1;
        const int middle = top + (box / 2);
        const int above = top + ((box * 4) / 16);
        const int below = top + ((box * 12) / 16) - 1;
        if (which == CONTROL_MINIMIZE)
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = low, .y0 = middle,
                       .x1 = high, .y1 = middle, .color = text_color);
        }
        else if (which == CONTROL_MAXIMIZE)
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = low, .y0 = above,
                       .x1 = high, .y1 = above, .color = text_color);
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = low, .y0 = below,
                       .x1 = high, .y1 = below, .color = text_color);
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = low, .y0 = above,
                       .x1 = low, .y1 = below, .color = text_color);
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = high, .y0 = above,
                       .x1 = high, .y1 = below, .color = text_color);
        }
        else
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = low, .y0 = above,
                       .x1 = high, .y1 = below, .color = text_color);
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = high, .y0 = above,
                       .x1 = low, .y1 = below, .color = text_color);
        }
        // the control's bead over its glyph, faded as the controls are: FIXED_ONE is 255
        EMBED_CALL(buttons_draw_table.draw, ButtonsDrawCfg, .buttons = args->buttons, .raster = args->raster,
                   .tool = which, .x = button.x + ((button.width - side) / 2) - pad,
                   .y = button.y + ((button.height - side) / 2) - pad, .time_ms = args->time_ms,
                   .fade = (unsigned int)(((FIXED_ONE - args->frame->controls_alpha) * 255) / FIXED_ONE));
    }
}

Rect controls_rect(const ControlsCfg *args)
{
    return EMBED_CALL(controls_button, ControlsCtx, .frame = args->frame, .which = args->which);
}

unsigned int controls_hit(const ControlsCfg *args)
{
    for (unsigned int which = CONTROL_MINIMIZE; which <= CONTROL_CLOSE; which += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(controls_button, ControlsCtx, .frame = args->frame, .which = which),
                       .x = args->x, .y = args->y))
        {
            return which;
        }
    }
    return CONTROL_NONE;
}
