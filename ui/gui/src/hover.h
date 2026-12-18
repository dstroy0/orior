// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hover.h: the hover panel, as the panels over the editor carry it (servers/servers.h). Its Markdown goes in a box
// under the word's row, with a rule between its parts. The panels decide when the call asks for it and when it goes
// (hover.c)
#ifndef GUI_WINDOW_HOVER_H
#define GUI_WINDOW_HOVER_H
#include "../../../includes/window/panel.h"
#include "../../../includes/servers/servers.h"
#include "embed_dispatch_layout.h"

typedef struct GuiHoverRasterCfg GuiHoverRasterCfg;
typedef struct GuiHoverXCfg GuiHoverXCfg;
typedef struct GuiHoverCfg GuiHoverCfg;

// the box's max width and height in the page's pixels, 36rem by 18rem, and its padding down and across
#define GUI_HOVER_WIDTH 576
#define GUI_HOVER_HEIGHT 288
#define GUI_HOVER_PAD_Y 7
#define GUI_HOVER_PAD_X 11

// The hover: the panel that the call shows, NULL for none. It is the panels', and the call only reads it. Also the
// box's rectangle where the call drew it last
typedef struct
{
    const CliHoverPanel *panel;
    GuiRect rect;
} GuiHover;

// a hover that shows nothing
void gui_hover_init(const GuiHoverCfg *args);
// whether the pixel at x, y is in the box displayed
int gui_hover_holds(const GuiHoverXCfg *args);
// the box drawn for the word whose first cell is `anchor`, placed under the word's row inside `bounds` at `scale`, its
// parts as Markdown; the box's rectangle recorded
void gui_hover_draw(const GuiHoverRasterCfg *args);
struct GuiHoverRasterCfg
{
    GuiHover *hover;
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    const GuiPalette *palette;
    GuiRect anchor;
    GuiRect bounds;
    int scale;
};

struct GuiHoverXCfg
{
    int x;
    int y;
    const GuiHover *hover_read;
};

struct GuiHoverCfg
{
    GuiHover *hover;
};

typedef struct
{
    void (*init)(const GuiHoverCfg *args);
} GuiHoverNs;
EMBED_TABLE_LAYOUT(GuiHoverNs, init);
EMBED_TABLE_STORAGE GuiHoverNs gui_hover EMBED_UNUSED = {
    .init = gui_hover_init,
};

typedef struct
{
    int (*holds)(const GuiHoverXCfg *args);
} GuiHoverXNs;
EMBED_TABLE_LAYOUT(GuiHoverXNs, holds);
EMBED_TABLE_STORAGE GuiHoverXNs gui_hover_x EMBED_UNUSED = {
    .holds = gui_hover_holds,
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
