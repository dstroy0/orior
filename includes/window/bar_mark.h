// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bar_mark.h: the mark of a program at the head of the bar. It is one icon of the program in one color. It moves with
// the claim, and it shrinks toward its own top left where the bar and the side menu are both away (bar_mark.c)
#ifndef WINDOW_BAR_MARK_H
#define WINDOW_BAR_MARK_H
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct BarMarkCfg BarMarkCfg;

// the side of the mark in the pixels of the page, where the claim takes nothing of it
#define BAR_MARK_SIDE 32.0f

// The square of the mark in `frame`, empty where it shrank out. Then the icon `name` drawn on that square in `color`.
// `line` is the width of its line as a share of the side. An icon that the program does not have draws nothing
Rect bar_mark_rect(const BarMarkCfg *args);
void bar_mark_draw(const BarMarkCfg *args);
struct BarMarkCfg
{
    const WindowFrame *frame;
    Raster *raster;
    const char *name;
    float line;
    Color color;
};

typedef struct
{
    Rect (*rect)(const BarMarkCfg *args);
    void (*draw)(const BarMarkCfg *args);
} BarMarkNs;
EMBED_TABLE_LAYOUT(BarMarkNs, rect, draw);
EMBED_TABLE_STORAGE BarMarkNs window_bar_mark EMBED_UNUSED = {
    .rect = bar_mark_rect,
    .draw = bar_mark_draw,
};

#endif
