// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_bars.h: the three scrollbars of the main window: down and across the editor, and along the row of tabs. The
// drag of a thumb is here too. The scrollbars are static state of window_bars.c, one set for each program. The caller
// gives the numbers of what scrolls to each call, and it moves the view itself (window_bars.c)
#ifndef GUI_WINDOW_BARS_H
#define GUI_WINDOW_BARS_H
#include "../../../includes/window/scrollbar.h"
#include "embed_dispatch_layout.h"

typedef struct WindowBarsCfg WindowBarsCfg;

// the scrollbars by number. 0 is none
#define WINDOW_BARS_NONE 0u
#define WINDOW_BARS_DOWN 1u
#define WINDOW_BARS_ACROSS 2u
#define WINDOW_BARS_TABS 3u

// The scrollbar `bar`, positioned at `rect`, that runs `across` or down, at `scale`, a percent. Then the raster and the
// palette of a draw. Then the whole `total`, the part in view `displayed`, and the first in view `first`. Then a press
// or a move at x, y. Last, where the first in view goes that a dragged thumb gives
struct WindowBarsCfg
{
    unsigned int bar;
    Rect rect;
    int across;
    int scale;
    Raster *raster;
    const Palette *palette;
    unsigned long long total;
    unsigned long long displayed;
    unsigned long long first;
    int x;
    int y;
    unsigned long long *first_out;
};

// the scrollbar `bar` arranged at `rect`
void window_bars_layout(const WindowBarsCfg *args);
// where the scrollbar `bar` is, as its last layout put it
Rect window_bars_rect(const WindowBarsCfg *args);
// the scrollbar `bar` drawn, its thumb lit while the pointer drags it
void window_bars_draw(const WindowBarsCfg *args);
// what a press at x, y lands on, one of the SCROLLBAR_ numbers. A press on the thumb begins its drag
unsigned int window_bars_press(const WindowBarsCfg *args);
// the first in view that puts the dragged thumb at x, y, into `first_out`. The press keeps its place on the thumb
void window_bars_drag(const WindowBarsCfg *args);
// the number of the scrollbar that the pointer drags, WINDOW_BARS_NONE for none
unsigned int window_bars_dragged(void);
// the drag ended: 1 where one was on
int window_bars_release(void);

typedef struct
{
    void (*layout)(const WindowBarsCfg *args);
    Rect (*rect)(const WindowBarsCfg *args);
    void (*draw)(const WindowBarsCfg *args);
    unsigned int (*press)(const WindowBarsCfg *args);
    void (*drag)(const WindowBarsCfg *args);
    unsigned int (*dragged)(void);
    int (*release)(void);
} WindowBarsNs;
EMBED_TABLE_LAYOUT(WindowBarsNs, layout, rect, draw, press, drag, dragged, release);
EMBED_TABLE_STORAGE WindowBarsNs window_bars EMBED_UNUSED = {
    .layout = window_bars_layout,
    .rect = window_bars_rect,
    .draw = window_bars_draw,
    .press = window_bars_press,
    .drag = window_bars_drag,
    .dragged = window_bars_dragged,
    .release = window_bars_release,
};

#endif
