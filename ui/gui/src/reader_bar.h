// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reader_bar.h: the reader's toolbar, a row of buttons under the bar's titles as menus.json sets it out. Each button
// shows the icon that it names. A name that no icon has shows its first character, and with no name the label's first
// character shows. A line goes for each "-". A button whose command the reader cannot choose now shows faded, and the
// pointer's button shows on its own ground (reader_bar.c)
#ifndef GUI_READER_BAR_H
#define GUI_READER_BAR_H
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"

typedef struct GuiReaderBarCfg GuiReaderBarCfg;

// In the pixels of the page: a button's side, the gap between two buttons, and the room of a line. Then the room before
// the first button, the icon's side in its button, and the size of a character that stands for an icon
#define GUI_READER_BAR_BUTTON 26
#define GUI_READER_BAR_GAP 4
#define GUI_READER_BAR_LINE 9
#define GUI_READER_BAR_START 12
#define GUI_READER_BAR_ICON 16
#define GUI_READER_BAR_CHARACTER 14u

// The rectangle of the button `at` in the frame's toolbar row, of no width for a line or past the items. Then the
// button at x, y, the toolbar's count where none is. Then the row drawn, with the button `pointed` on its ground, -1
// for none
GuiRect gui_reader_bar_button(const GuiReaderBarCfg *args);
unsigned int gui_reader_bar_hit(const GuiReaderBarCfg *args);
void gui_reader_bar_draw(const GuiReaderBarCfg *args);

struct GuiReaderBarCfg
{
    const GuiFrame *frame;
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    GuiIcons *icons;
    const GuiPalette *palette;
    unsigned int at;
    int x;
    int y;
    int pointed;
};

typedef struct
{
    GuiRect (*button)(const GuiReaderBarCfg *args);
    unsigned int (*hit)(const GuiReaderBarCfg *args);
    void (*draw)(const GuiReaderBarCfg *args);
} GuiReaderBarNs;
EMBED_TABLE_LAYOUT(GuiReaderBarNs, button, hit, draw);
EMBED_TABLE_STORAGE GuiReaderBarNs gui_reader_bar EMBED_UNUSED = {
    .button = gui_reader_bar_button,
    .hit = gui_reader_bar_hit,
    .draw = gui_reader_bar_draw,
};

#endif
