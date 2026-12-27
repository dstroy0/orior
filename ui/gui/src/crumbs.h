// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// crumbs.h: the crumbs at the status bar's left as the CLI reads them (code/crumbs.h). Each folder goes in the bar's
// text, the file in its bright text, and each declaration in the link's color. The crumbs' mark goes between them in
// the path's color.
//
// The call lays them out from an x as far as a right edge. It leaves out a crumb that does not fit whole, with every
// one after it. Each crumb's rectangle stays as the call last laid it out, in the order of x. Thus a press finds its
// crumb by a binary search (gui_crumbs.c)
#ifndef GUI_WINDOW_CRUMBS_H
#define GUI_WINDOW_CRUMBS_H
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/window/statusbar.h"
#include "../../cli/src/code/crumbs.h"
#include "embed_dispatch_layout.h"

typedef struct GuiCrumbsCfg GuiCrumbsCfg;

// the gap about the crumbs' mark in the page's pixels
#define GUI_CRUMBS_GAP 5

// the crumbs laid out from `x_f32` on `baseline` in the head face at `size`, cut to `clip`. The call draws them on
// `raster` where it is not EMBED_NULL, else only lays them out. The x after the last crumb, `x_f32` where none is. Also
// how many it laid out, and the rectangle of the crumb `index` as laid out, empty past the last. Then the crumb at x,
// y: 1 with its place into `index_out`, else 0
float gui_crumbs_draw(const GuiCrumbsCfg *args);
unsigned int gui_crumbs_count(const GuiCrumbsCfg *args);
Rect gui_crumbs_place(const GuiCrumbsCfg *args);
int gui_crumbs_hit(const GuiCrumbsCfg *args);
// the crumbs drawn in the room that the status bar gives them (statusbar.h)
float gui_crumbs_status(const WindowStatusCrumbsCfg *args);
struct GuiCrumbsCfg
{
    Raster *raster;
    const Palette *palette;
    unsigned int size;
    float x_f32;
    int baseline;
    Rect clip;
    int scale;
    unsigned int index;
    int x;
    int y;
    unsigned int *index_out;
};

typedef struct
{
    float (*draw)(const GuiCrumbsCfg *args);
    unsigned int (*count)(const GuiCrumbsCfg *args);
    Rect (*place)(const GuiCrumbsCfg *args);
    int (*hit)(const GuiCrumbsCfg *args);
} GuiCrumbsNs;
EMBED_TABLE_LAYOUT(GuiCrumbsNs, draw, count, place, hit);
EMBED_TABLE_STORAGE GuiCrumbsNs gui_crumbs EMBED_UNUSED = {
    .draw = gui_crumbs_draw,
    .count = gui_crumbs_count,
    .place = gui_crumbs_place,
    .hit = gui_crumbs_hit,
};

#endif
