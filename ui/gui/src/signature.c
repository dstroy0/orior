// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// signature.c: the parameter info panel, as the panels over the editor carry it. The call draws the label piece by
// piece, each parameter's span its own run. Thus the active parameters and those that differ take their colors and
// lines without a second layout
#include "signature.h"

#include "../../../includes/develop/servers/servers.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/frame.h"

// The signature of the program. It keeps the panel shown (EMBED_NULL for none), which the panels own. It also keeps the
// rectangle of the box that the call drew last
typedef struct
{
    const SignaturePanel *panel;
    Rect rect;
} GuiSignature;

static GuiSignature s_signature;

void gui_signature_init(const GuiSignatureCfg *args)
{
    (void)args;
    memor.set(&(MemoriaCfg){.dst = &s_signature, .val = 0, .bytes = EMBED_SIZEOF(s_signature)});
}

int gui_signature_take(const GuiSignatureCfg *args)
{
    (void)args;
    s_signature.panel = servers_panels_signature();
    return s_signature.panel != EMBED_NULL;
}

void gui_signature_end(const GuiSignatureCfg *args)
{
    (void)args;
    s_signature.panel = EMBED_NULL;
}

const SignaturePanel *gui_signature_shown(const GuiSignatureCfg *args)
{
    (void)args;
    return s_signature.panel;
}

void gui_signature_box_clear(const GuiSignatureCfg *args)
{
    (void)args;
    s_signature.rect = (Rect){0, 0, 0, 0};
}

int gui_signature_meets(const GuiSignatureCfg *args)
{
    return (s_signature.panel != EMBED_NULL) &&
           !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = s_signature.rect,
                                          .other = args->rect));
}

typedef struct
{
    const SignaturePanel *panel;
    unsigned int param;
    unsigned long long at;
    Raster *raster;
    const Palette *palette;
    int x;
    int y;
    int pixel_width;
    int scale;
    Rect clip;
} SignatureCtx;

int gui_signature_holds(const GuiSignatureCfg *args)
{
    return (s_signature.panel != EMBED_NULL) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                           .rect = s_signature.rect, .x = args->x, .y = args->y);
}

// whether the parameter `param` is among those the arguments differ from
EMBED_INLINE int signature_differs(const SignatureCtx *args)
{
    for (unsigned int at = 0u; at < args->panel->differing; at += 1u)
    {
        if (args->panel->differs[at] == args->param)
        {
            return 1;
        }
    }
    return 0;
}

// the parameter whose span starts at byte `at` of the label, or -1
EMBED_INLINE int signature_param_at(const SignatureCtx *args)
{
    for (unsigned int param = 0u; param < args->panel->parameters; param += 1u)
    {
        if ((args->panel->parameter[param].from == args->at) && (args->panel->parameter[param].to > args->at))
        {
            // the parameters are fewer than an int counts
            return (int)param;
        }
    }
    return -1;
}

// the label laid out from x, y `pixel_width` pixels wide, wrapped by characters, each parameter's span in its color
// with its line. The call draws it where the caller gives `raster`. The height taken
static int signature_label_layout(const SignatureCtx *args)
{
    Raster *raster = args->raster;
    const Palette *palette = args->palette;
    int x = args->x;
    int y = args->y;
    int scale = args->scale;
    Rect clip = args->clip;
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PANEL_CODE_SIZE, .scale = scale);
    const int line_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PANEL_CODE_LINE, .scale = scale);
    const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_CODE, .size = size, .top = 0,
                                    .pixel_height = line_height);
    const Color type =
        EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = palette, .name_read = "type", .length = 4ULL);
    float pen = (float)x;
    int top = y;
    int param = -1;
    unsigned long long param_end = 0ULL;
    unsigned long long at = 0ULL;
    while (at < args->panel->length)
    {
        if (at >= param_end)
        {
            param = EMBED_CALL(signature_param_at, SignatureCtx, .panel = args->panel, .at = at);
            param_end = (param >= 0) ? args->panel->parameter[param].to : 0ULL;
        }
        unsigned long long consumed = 0ULL;
        (void)EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->panel->label, .size = args->panel->length,
                         .at = at, .length = &consumed);
        consumed = (consumed != 0ULL) ? consumed : 1ULL;
        const float character_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE,
                                                 .size = size, .text = args->panel->label + at, .length = consumed);
        if ((pen + character_width > (float)(x + args->pixel_width)) && (pen > (float)x))
        {
            top += line_height;
            pen = (float)x;
        }
        const int active = (param >= 0) && (param == args->panel->active);
        const int differs = (param >= 0) && EMBED_CALL(signature_differs, SignatureCtx, .panel = args->panel,
                                                       .param = (unsigned int)param);
        if (raster != EMBED_NULL)
        {
            const Color color = active ? type : palette->editor_text;
            const float after =
                EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster,
                           .face = active ? FACE_CODE_BOLD : FACE_CODE, .size = size, .x_f32 = pen, .y = top + baseline,
                           .text = args->panel->label + at, .length = consumed, .color = color, .clip = clip);
            if (active || differs)
            {
                const int under =
                    top + baseline + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 3, .scale = scale);
                EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                           .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                              .one = (Rect){(int)pen, under, (int)(after - pen + 0.5f),
                                                            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                       .pixels = 1, .scale = scale)},
                                              .other = clip),
                           .color = differs ? palette->fail : type);
            }
            pen = after;
        }
        else
        {
            pen += character_width;
        }
        at += consumed;
    }
    return (top - y) + line_height;
}

void gui_signature_draw(const GuiSignatureRasterCfg *args)
{
    Raster *raster = args->raster;
    const Palette *palette = args->palette;
    Rect anchor = args->anchor;
    Rect bounds = args->bounds;
    int scale = args->scale;
    const SignaturePanel *const panel = s_signature.panel;
    if (panel == EMBED_NULL)
    {
        return;
    }
    const int pad_x =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SIGNATURE_PAD_X, .scale = scale);
    const int pad_y =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SIGNATURE_PAD_Y, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SIGNATURE_GAP, .scale = scale);
    int pixel_width =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SIGNATURE_WIDTH, .scale = scale);
    pixel_width = (pixel_width > bounds.width) ? bounds.width : pixel_width;
    const int inner = pixel_width - (2 * pad_x);
    const int label_height =
        EMBED_CALL(signature_label_layout, SignatureCtx, .panel = panel, .raster = EMBED_NULL, .palette = palette,
                   .x = 0, .y = 0, .pixel_width = inner, .scale = scale, .clip = bounds);
    const int doc_height = (panel->doc_length != 0ULL)
                               ? gap + EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = EMBED_NULL,
                                                  .palette = palette, .text = panel->doc, .length = panel->doc_length,
                                                  .x = 0, .y = 0, .pixel_width = inner, .scale = scale, .clip = bounds)
                               : 0;
    int pixel_height = label_height + doc_height + (2 * pad_y);
    const int max =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SIGNATURE_HEIGHT, .scale = scale);
    pixel_height = (pixel_height > max) ? max : pixel_height;
    s_signature.rect =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = anchor, .pixel_width = pixel_width,
                   .pixel_height = pixel_height, .back = 0, .bounds = bounds, .above = 1, .scale = scale);
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = raster, .palette = palette, .rect = s_signature.rect,
               .scale = scale);
    const Rect clip = EMBED_CALL(
        raster_one.rect_intersect, RasterOneCfg,
        .one = (Rect){s_signature.rect.x + pad_x, s_signature.rect.y + pad_y, inner, pixel_height - (2 * pad_y)},
        .other = bounds);
    const int positioned =
        EMBED_CALL(signature_label_layout, SignatureCtx, .panel = panel, .raster = raster, .palette = palette,
                   .x = s_signature.rect.x + pad_x, .y = s_signature.rect.y + pad_y, .pixel_width = inner,
                   .scale = scale, .clip = clip);
    if (panel->doc_length != 0ULL)
    {
        (void)EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = raster, .palette = palette,
                         .text = panel->doc, .length = panel->doc_length, .x = s_signature.rect.x + pad_x,
                         .y = s_signature.rect.y + pad_y + positioned + gap, .pixel_width = inner, .scale = scale,
                         .clip = clip);
    }
}
