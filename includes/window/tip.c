// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tip.c: the tooltip under the button that the pointer rests on. A panel box holds the label of the button in the
// interface face, and its keys after it in the quieter text. It shows as the rest on the button ends
#include "tip.h"

// the max bytes a tip holds, a label with its keys
#define TIP_LABEL_MAX 256u
#include "cellularum_laboro/cellularum_laboro.h"
#include "frame.h"
#include "panel.h"
#include "top_menu.h"

typedef struct
{
    const Rect *one;
    const Rect *other;
} TipCtx;

// whether two rectangles are the same
EMBED_INLINE int tip_rect_same(const TipCtx *args)
{
    return (args->one->x == args->other->x) && (args->one->y == args->other->y) &&
           (args->one->width == args->other->width) && (args->one->height == args->other->height);
}

void tip_init(const TipCfg *args)
{
    args->tip->label = NULL;
    args->tip->keys = NULL;
    args->tip->anchor = (Rect){0, 0, 0, 0};
    args->tip->due_ms = 0ULL;
    args->tip->displayed = 0;
    args->tip->rect = (Rect){0, 0, 0, 0};
}

int tip_point(const TipPointCfg *args)
{
    Tip *const tip = args->tip;
    const int same_button = (tip->label != NULL) && (args->label != NULL) &&
                            EMBED_CALL(tip_rect_same, TipCtx, .one = &tip->anchor, .other = &args->anchor);
    if (same_button)
    {
        return 0;
    }
    const int went = tip->displayed;
    tip->label = args->label;
    tip->keys = args->keys;
    tip->anchor = args->anchor;
    tip->beside = args->beside;
    tip->displayed = 0;
    tip->rect = (Rect){0, 0, 0, 0};
    tip->due_ms = (args->label != NULL) ? args->time_ms + TIP_REST_MS : 0ULL;
    return went;
}

int tip_tick(const TipTimeCfg *args)
{
    Tip *const tip = args->tip;
    if ((tip->label == NULL) || tip->displayed || (args->time_ms < tip->due_ms))
    {
        return 0;
    }
    tip->displayed = 1;
    return 1;
}

unsigned long long tip_deadline_ms(const TipReadCfg *args)
{
    const Tip *const tip = args->tip_read;
    return ((tip->label != NULL) && !tip->displayed) ? tip->due_ms : 0ULL;
}

void tip_draw(const TipRasterCfg *args)
{
    Tip *const tip = args->tip;
    tip->rect = (Rect){0, 0, 0, 0};
    if ((tip->label == NULL) || !tip->displayed)
    {
        return;
    }
    const int scale = args->scale;
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = HEAD_SIZE, .scale = scale);
    const int pad_x = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TIP_PAD_X, .scale = scale);
    const int pad_y = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TIP_PAD_Y, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TIP_GAP, .scale = scale);
    const int off = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TIP_OFF, .scale = scale);
    const unsigned long long label_length = cellul.len(&(CatenaFinitaCfg){.src = tip->label, .cap = TIP_LABEL_MAX});
    const unsigned long long keys_length =
        (tip->keys != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = tip->keys, .cap = TIP_LABEL_MAX}) : 0ULL;
    const float label_width =
        EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs, .face = FACE_HEAD,
                   .size = size, .text = tip->label, .length = label_length);
    const float keys_width = (keys_length != 0ULL) ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg,
                                                                .glyphs = args->glyphs, .face = FACE_HEAD,
                                                                .size = size, .text = tip->keys, .length = keys_length)
                                                   : 0.0f;
    // the widths are pixels, a few hundred at max. The sum thus rounds up into an int
    const int text_width = (int)(label_width + ((keys_length != 0ULL) ? ((float)gap + keys_width) : 0.0f) + 0.5f);
    const int line =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PANEL_TEXT_LINE, .scale = scale);
    const int pixel_width = text_width + (2 * pad_x);
    const int pixel_height = line + (2 * pad_y);
    if (tip->beside)
    {
        // the box at the right of the button, off it by its own distance, and centered on the row of the button. It
        // stays inside the bounds. It goes at the left of the button where the right has no room
        int x = tip->anchor.x + tip->anchor.width + off;
        if (x + pixel_width > args->bounds.x + args->bounds.width)
        {
            x = tip->anchor.x - off - pixel_width;
        }
        int y = tip->anchor.y + ((tip->anchor.height - pixel_height) / 2);
        const int lowest = args->bounds.y + args->bounds.height - pixel_height;
        y = (y > lowest) ? lowest : y;
        y = (y < args->bounds.y) ? args->bounds.y : y;
        x = (x < args->bounds.x) ? args->bounds.x : x;
        tip->rect = (Rect){x, y, pixel_width, pixel_height};
    }
    else
    {
        // the box is off the button by its own distance. The anchor that it sits under thus grows by that, less the own
        // offset of the panel. It centers on the button by a step back of half the width that the box has over it
        const Rect anchor = {tip->anchor.x, tip->anchor.y - (off - PANEL_OFF), tip->anchor.width,
                                tip->anchor.height + (2 * (off - PANEL_OFF))};
        tip->rect = EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = anchor, .pixel_width = pixel_width,
                               .pixel_height = pixel_height, .back = (pixel_width - tip->anchor.width) / 2,
                               .bounds = args->bounds, .above = 0, .scale = scale);
    }
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = args->raster, .palette = args->palette, .rect = tip->rect,
               .scale = scale);
    const int baseline =
        EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs, .face = FACE_HEAD,
                   .size = size, .top = tip->rect.y + pad_y, .pixel_height = line);
    const Rect clip =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = tip->rect, .other = args->bounds);
    const float after =
        EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                   .face = FACE_HEAD, .size = size, .x_f32 = (float)(tip->rect.x + pad_x), .y = baseline,
                   .text = tip->label, .length = label_length, .color = args->palette->text, .clip = clip);
    if (keys_length != 0ULL)
    {
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = FACE_HEAD, .size = size, .x_f32 = after + (float)gap,
                         .y = baseline, .text = tip->keys, .length = keys_length, .color = args->palette->text_2,
                         .clip = clip);
    }
}
