// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suggest.h: the completion panel, as the panels over the editor rank and carry it (servers/servers.h). It lists under
// the prefix's first cell, with the chosen row on the selection's ground. Each row has its table's mark, and its label
// with the prefix in signal and its detail quieter at the right. A detail pane goes beside the list for the chosen
// item. The panels decide what keys and presses do to it (suggest.c)
#ifndef GUI_WINDOW_SUGGEST_H
#define GUI_WINDOW_SUGGEST_H
#include "../../../includes/develop/servers/servers.h"
#include "../../../includes/window/panel.h"
#include "embed_dispatch_layout.h"

typedef struct GuiSuggestRasterCfg GuiSuggestRasterCfg;
typedef struct GuiSuggestCfg GuiSuggestCfg;

// the sizes in unscaled pixels: a row's height, and the list's least and max width, 16rem and 26rem. Also the detail
// pane's width, 18rem, and its max height, 14rem, and a table's mark, 0.55rem. Then a row's padding across, 0.55rem,
// the gap between a row's parts, 0.5rem, and the list's padding down, 0.2rem. Last, how far the list's left is before
// the prefix's cell, and the detail's padding
#define GUI_SUGGEST_ROW 22
#define GUI_SUGGEST_MIN 256
#define GUI_SUGGEST_MAX 416
#define GUI_SUGGEST_DETAIL 288
#define GUI_SUGGEST_DETAIL_HEIGHT 224
#define GUI_SUGGEST_TYPE 9
#define GUI_SUGGEST_PAD_X 9
#define GUI_SUGGEST_GAP 8
#define GUI_SUGGEST_PAD_Y 3
#define GUI_SUGGEST_BACK 22
#define GUI_SUGGEST_DETAIL_PAD_X 11
#define GUI_SUGGEST_DETAIL_PAD_Y 6

// The completion is static state of suggest.c: the rows that the panels gave last, the panel shown and its rectangles

// a completion that shows nothing
void gui_suggest_init(const GuiSuggestCfg *args);
// the rows read again from the servers' panels; 1 where a panel shows after the read
int gui_suggest_take(const GuiSuggestCfg *args);
// the panel shown goes, and the rows that the panels gave last stay
void gui_suggest_end(const GuiSuggestCfg *args);
// the panel shown, EMBED_NULL for none
const CompletionPanel *gui_suggest_shown(const GuiSuggestCfg *args);
// the list's rectangles cleared before a frame draws the panels
void gui_suggest_box_clear(const GuiSuggestCfg *args);
// whether the list displayed meets `rect`
int gui_suggest_meets(const GuiSuggestCfg *args);
// whether the pixel at x, y is in the list or its detail pane
int gui_suggest_holds(const GuiSuggestCfg *args);
// the row's place among the items at x, y, into `at`. 1, or 0 where the pixel is on no row
int gui_suggest_row_at(const GuiSuggestCfg *args);
// the list drawn for the prefix whose first cell is `anchor`, under its row inside `bounds` at `scale`. The detail pane
// goes beside it where the chosen item has a detail. The call records the rectangles
void gui_suggest_draw(const GuiSuggestRasterCfg *args);
struct GuiSuggestRasterCfg
{
    Raster *raster;
    const Palette *palette;
    Rect anchor;
    Rect bounds;
    int scale;
};

struct GuiSuggestCfg
{
    int x;
    int y;
    unsigned int *at;
    Rect rect;
};

typedef struct
{
    void (*init)(const GuiSuggestCfg *args);
    int (*take)(const GuiSuggestCfg *args);
    void (*end)(const GuiSuggestCfg *args);
    const CompletionPanel *(*shown)(const GuiSuggestCfg *args);
    void (*box_clear)(const GuiSuggestCfg *args);
    int (*meets)(const GuiSuggestCfg *args);
    int (*holds)(const GuiSuggestCfg *args);
    int (*row_at)(const GuiSuggestCfg *args);
} GuiSuggestNs;
EMBED_TABLE_LAYOUT(GuiSuggestNs, init, take, end, shown, box_clear, meets, holds, row_at);
EMBED_TABLE_STORAGE GuiSuggestNs gui_suggest EMBED_UNUSED = {
    .init = gui_suggest_init,
    .take = gui_suggest_take,
    .end = gui_suggest_end,
    .shown = gui_suggest_shown,
    .box_clear = gui_suggest_box_clear,
    .meets = gui_suggest_meets,
    .holds = gui_suggest_holds,
    .row_at = gui_suggest_row_at,
};

typedef struct
{
    void (*draw)(const GuiSuggestRasterCfg *args);
} GuiSuggestRasterNs;
EMBED_TABLE_LAYOUT(GuiSuggestRasterNs, draw);
EMBED_TABLE_STORAGE GuiSuggestRasterNs gui_suggest_raster EMBED_UNUSED = {
    .draw = gui_suggest_draw,
};

#endif
