// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hover.h: the hover panel, as the panels over the editor carry it (servers/servers.h). Its Markdown goes in a box
// under the word's row, with a rule between its parts. The panels decide when the call asks for it and when it goes
// (hover.c)
#ifndef GUI_WINDOW_HOVER_H
#define GUI_WINDOW_HOVER_H
#include "../../../includes/develop/servers/servers.h"
#include "../../../includes/window/panel.h"
#include "embed_dispatch_layout.h"

typedef struct GuiHoverRasterCfg GuiHoverRasterCfg;
typedef struct GuiHoverCfg GuiHoverCfg;

// the box's max width and height in the page's pixels, 36rem by 18rem, and its padding down and across
#define GUI_HOVER_WIDTH 576
#define GUI_HOVER_HEIGHT 288
#define GUI_HOVER_PAD_Y 7
#define GUI_HOVER_PAD_X 11

// The hover is static state of hover.c: the panel that the panels gave last, the panel shown and the box's rectangle

// a hover that shows nothing
void gui_hover_init(const GuiHoverCfg *args);
// the panel read again from the servers' panels; 1 where a panel shows after the read
int gui_hover_take(const GuiHoverCfg *args);
// the panel shown goes, and the panel that the panels gave last stays
void gui_hover_end(const GuiHoverCfg *args);
// the panel shown, EMBED_NULL for none
const HoverPanel *gui_hover_shown(const GuiHoverCfg *args);
// the panel that the panels gave last, shown or not
const HoverPanel *gui_hover_held(const GuiHoverCfg *args);
// the box's rectangle cleared before a frame draws the panels
void gui_hover_box_clear(const GuiHoverCfg *args);
// whether the box displayed meets `rect`
int gui_hover_meets(const GuiHoverCfg *args);
// whether the pixel at x, y is in the box displayed
int gui_hover_holds(const GuiHoverCfg *args);
// the box drawn for the word whose first cell is `anchor`, placed under the word's row inside `bounds` at `scale`, its
// parts as Markdown; the box's rectangle recorded
void gui_hover_draw(const GuiHoverRasterCfg *args);
struct GuiHoverRasterCfg
{
    Raster *raster;
    const Palette *palette;
    Rect anchor;
    Rect bounds;
    int scale;
};

struct GuiHoverCfg
{
    int x;
    int y;
    Rect rect;
};

typedef struct
{
    void (*init)(const GuiHoverCfg *args);
    int (*take)(const GuiHoverCfg *args);
    void (*end)(const GuiHoverCfg *args);
    const HoverPanel *(*shown)(const GuiHoverCfg *args);
    const HoverPanel *(*held)(const GuiHoverCfg *args);
    void (*box_clear)(const GuiHoverCfg *args);
    int (*holds)(const GuiHoverCfg *args);
    int (*meets)(const GuiHoverCfg *args);
} GuiHoverNs;
EMBED_TABLE_LAYOUT(GuiHoverNs, init, take, end, shown, held, box_clear, holds, meets);
EMBED_TABLE_STORAGE GuiHoverNs gui_hover EMBED_UNUSED = {
    .init = gui_hover_init,
    .take = gui_hover_take,
    .end = gui_hover_end,
    .shown = gui_hover_shown,
    .held = gui_hover_held,
    .box_clear = gui_hover_box_clear,
    .holds = gui_hover_holds,
    .meets = gui_hover_meets,
};

typedef struct
{
    void (*draw)(const GuiHoverRasterCfg *args);
} GuiHoverRasterNs;
EMBED_TABLE_LAYOUT(GuiHoverRasterNs, draw);
EMBED_TABLE_STORAGE GuiHoverRasterNs gui_hover_raster EMBED_UNUSED = {
    .draw = gui_hover_draw,
};

#endif
