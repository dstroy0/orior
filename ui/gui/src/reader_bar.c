// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reader_bar.c: the reader's toolbar row. The buttons go along the row from its start. A line has its own room
// between two of them. Each item comes from the catalog's job of the reader's menus as the call reads it
#include "reader_bar.h"
#include "../../../includes/command_line/reader_menus.h"

typedef struct
{
    const GuiReaderBarCfg *drawn;
    const CliItem *item;
    const char *icon;
    GuiRect button;
    GuiColor color;
} ReaderBarCtx;

GuiRect gui_reader_bar_button(const GuiReaderBarCfg *args)
{
    const GuiFrame *const frame = args->frame;
    const int scale = frame->scale;
    const int side = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_BUTTON, .scale = scale);
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_GAP, .scale = scale);
    const int line = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_LINE, .scale = scale);
    int x = frame->reader_bar.x +
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_START, .scale = scale);
    const int y = frame->reader_bar.y + ((frame->reader_bar.height - side) / 2);
    CliItem item;
    const char *icon = "";
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        if (!EMBED_CALL(cli_reader_menus.toolbar_item, CliReaderMenusCfg, .at = at, .item = &item, .icon_out = &icon))
        {
            return (GuiRect){x, y, 0, 0};
        }
        x += item.line ? line : (side + gap);
    }
    // the button's own item: a line has no button, and a row that does not show has none
    const int shown = (frame->reader_bar.height > 0) &&
                      EMBED_CALL(cli_reader_menus.toolbar_item, CliReaderMenusCfg, .at = args->at, .item = &item,
                                 .icon_out = &icon) &&
                      !item.line;
    return shown ? (GuiRect){x, y, side, side} : (GuiRect){x, y, 0, 0};
}

unsigned int gui_reader_bar_hit(const GuiReaderBarCfg *args)
{
    const unsigned int count = EMBED_CALL(cli_reader_menus.toolbar_count, CliReaderMenusCfg, .at = 0u);
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->frame->reader_bar, .x = args->x,
                    .y = args->y))
    {
        return count;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = args->frame, .at = at),
                       .x = args->x, .y = args->y))
        {
            return at;
        }
    }
    return count;
}

// The face of a button: the icon that its item names, else the name's first character, else the label's. A character
// shows in upper case, centred in the bold face of the bar's heads
EMBED_INLINE void reader_bar_face_draw(const ReaderBarCtx *args)
{
    const GuiReaderBarCfg *const drawn = args->drawn;
    const int scale = drawn->frame->scale;
    const unsigned int icon_side =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_ICON, .scale = scale);
    const GuiMask *const mask_bits =
        (args->icon[0] != '\0')
            ? EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = drawn->icons, .name = args->icon, .size = icon_side,
                         .stroke = GUI_ICON_STROKE * (float)icon_side / GUI_ICON_UNITS)
            : NULL;
    if (mask_bits != NULL)
    {
        // the icon's side is far inside what an int represents
        EMBED_CALL(gui_raster_xy_color.mask_bits, GuiRasterXYColorCfg, .raster = drawn->raster, .mask_bits = mask_bits,
                   .x = args->button.x + ((args->button.width - (int)icon_side) / 2),
                   .y = args->button.y + ((args->button.height - (int)icon_side) / 2), .color = args->color,
                   .clip = drawn->frame->reader_bar);
        return;
    }
    const char *const named = (args->icon[0] != '\0') ? args->icon : args->item->label;
    char character[2] = {(named[0] != '\0') ? named[0] : '?', '\0'};
    character[0] = ((character[0] >= 'a') && (character[0] <= 'z')) ? (char)(character[0] - ('a' - 'A')) : character[0];
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_READER_BAR_CHARACTER, .scale = scale);
    const float measured = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = drawn->glyphs,
                                      .face = GUI_FACE_HEAD_BOLD, .size = size, .text = character, .length = 1ULL);
    const int baseline =
        EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = drawn->glyphs, .face = GUI_FACE_HEAD_BOLD,
                   .size = size, .top = args->button.y, .pixel_height = args->button.height);
    (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = drawn->raster,
                     .glyphs = drawn->glyphs, .face = GUI_FACE_HEAD_BOLD, .size = size,
                     .x_f32 = (float)args->button.x + (((float)args->button.width - measured) / 2.0f), .y = baseline,
                     .text = character, .length = 1ULL, .color = args->color, .clip = drawn->frame->reader_bar);
}

void gui_reader_bar_draw(const GuiReaderBarCfg *args)
{
    const GuiFrame *const frame = args->frame;
    if (frame->reader_bar.height <= 0)
    {
        return;
    }
    const int scale = frame->scale;
    const int one = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale);
    const int line_room =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_LINE, .scale = scale);
    const unsigned int radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4,
                                                         .scale = scale);
    const unsigned int count = EMBED_CALL(cli_reader_menus.toolbar_count, CliReaderMenusCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        CliItem item;
        const char *icon = "";
        if (!EMBED_CALL(cli_reader_menus.toolbar_item, CliReaderMenusCfg, .at = at, .item = &item, .icon_out = &icon))
        {
            break;
        }
        const GuiRect button = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = frame, .at = at);
        if (item.line)
        {
            // a line of a pixel down the middle of its room, the button's height, at the row's middle
            const int side =
                EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_READER_BAR_BUTTON, .scale = scale);
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                       .rect = (GuiRect){button.x + (line_room / 2), frame->reader_bar.y +
                                                                         ((frame->reader_bar.height - side) / 2),
                                         one, side},
                       .color = args->palette->line);
            continue;
        }
        // the item is the catalog's, and the window's answer says whether the reader can choose it now
        const int off = cli_menus_disabled(&(CliMenusCfg){.rows = &item});
        // the pointed's index is a button among the items, which an int counts
        if (!off && (args->pointed == (int)at))
        {
            // no corner's bit rounds all four
            EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = args->raster, .rect = button,
                       .radius = radius, .color = args->palette->top_menu_title_hover, .corners = 0u);
        }
        EMBED_CALL(reader_bar_face_draw, ReaderBarCtx, .drawn = args, .item = &item, .icon = icon, .button = button,
                   .color = off ? args->palette->text_3
                                : ((args->pointed == (int)at) ? args->palette->top_menu_bright
                                                              : args->palette->top_menu_text));
    }
}
