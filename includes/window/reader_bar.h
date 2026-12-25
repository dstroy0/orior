// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reader_bar.h: the reader's toolbar, a row of buttons under the bar's titles as menus.json sets it out. Each button
// shows the icon that it names. A name that no icon has shows its first character, and with no name the label's first
// character shows. A line goes for each "-". A button whose command the reader cannot choose now shows faded, and the
// pointer's button shows on its own ground (reader_bar.c)
#ifndef WINDOW_READER_BAR_H
#define WINDOW_READER_BAR_H
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "icons.h"
#include "palette.h"

typedef struct WindowReaderBarCfg WindowReaderBarCfg;

// In the pixels of the page: a button's side, the gap between two buttons, and the room of a line. Then the room before
// the first button, the icon's side in its button, and the size of a character that stands for an icon
#define WINDOW_READER_BAR_BUTTON 26
#define WINDOW_READER_BAR_GAP 4
#define WINDOW_READER_BAR_LINE 9
#define WINDOW_READER_BAR_START 12
#define WINDOW_READER_BAR_ICON 16
#define WINDOW_READER_BAR_CHARACTER 14u

// The rectangle of the button `at` in the frame's toolbar row, of no width for a line or past the items. Then the
// button at x, y, the toolbar's count where none is. Then the row drawn, with the button `pointed` on its ground, -1
// for none
Rect window_reader_bar_button(const WindowReaderBarCfg *args);
unsigned int window_reader_bar_hit(const WindowReaderBarCfg *args);
void window_reader_bar_draw(const WindowReaderBarCfg *args);

struct WindowReaderBarCfg
{
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
    unsigned int at;
    int x;
    int y;
    int pointed;
};

typedef struct
{
    Rect (*button)(const WindowReaderBarCfg *args);
    unsigned int (*hit)(const WindowReaderBarCfg *args);
    void (*draw)(const WindowReaderBarCfg *args);
} WindowReaderBarNs;
EMBED_TABLE_LAYOUT(WindowReaderBarNs, button, hit, draw);
EMBED_TABLE_STORAGE WindowReaderBarNs window_reader_bar EMBED_UNUSED = {
    .button = window_reader_bar_button,
    .hit = window_reader_bar_hit,
    .draw = window_reader_bar_draw,
};

#endif
