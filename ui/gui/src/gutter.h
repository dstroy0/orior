// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gutter.h: the change marks in the editor's gutter, a bar a row just before the text. Lines put in show in the second
// mark's color, and lines changed in the third's. Lines taken out after a row show as a short bar in the first's color
// across the row's foot. A row's mark comes from the store's diff for its line (editor/document_changes.h). A press on
// the bar's column shows that line's change (gutter.c)
#ifndef GUI_WINDOW_GUTTER_H
#define GUI_WINDOW_GUTTER_H
#include "../../../includes/raster/raster.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"
typedef struct GuiGutterCfg GuiGutterCfg;
// the sizes in unscaled pixels: how far the bar's right is before the text, and its width. Also the reach of a press
// about it, and the height of a mark of lines taken out
#define GUI_GUTTER_MARK_RIGHT 4
#define GUI_GUTTER_MARK_WIDTH 3
#define GUI_GUTTER_MARK_REACH 4
#define GUI_GUTTER_MARK_FOOT 4
// the mark `mark` drawn on the row `rect`, whose text starts at `text_x`, at `scale`, cut to `clip`. Nothing where the
// mark is none. Also whether the pixel column `x` is on the marks' column before `text_x`
void gui_gutter_mark_draw(const GuiGutterCfg *args);
int gui_gutter_mark_hit(const GuiGutterCfg *args);
struct GuiGutterCfg
{
    GuiRaster *raster;
    const GuiPalette *palette;
    unsigned int mark;
    GuiRect rect;
    int text_x;
    int x;
    int scale;
    GuiRect clip;
};
typedef struct
{
    void (*mark_draw)(const GuiGutterCfg *args);
    int (*mark_hit)(const GuiGutterCfg *args);
} GuiGutterNs;
EMBED_TABLE_LAYOUT(GuiGutterNs, mark_draw, mark_hit);
EMBED_TABLE_STORAGE GuiGutterNs gui_gutter EMBED_UNUSED = {
    .mark_draw = gui_gutter_mark_draw,
    .mark_hit = gui_gutter_mark_hit,
};
#endif
