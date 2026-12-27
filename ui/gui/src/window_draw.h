// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_draw.h: the draw of the main window. It reads the window through a const pointer alone, and
// draws on the window's raster. What the draw needs changed in the window, window.c changes before it (window_draw.c)
#ifndef GUI_WINDOW_DRAW_H
#define GUI_WINDOW_DRAW_H
#include "window_internal.h"

// The view of `window_read` drawn, with its panels. `key` is the key of the view on display and `name` the key of the
// second split's view, each EMBED_NULL for none. The scrollbars have their places, and the caret has its ink
void window_view_draw(const GuiWindowCtx *args);

// The base of the frame on the window's raster: the lattice, then the glass sheet about the work. The grounds of the
// work's parts and the panes that slid in go over them. While the large name is there, the lattice shows through the
// work. `time_ms` is the frame's time
void window_base_draw(const GuiWindowCtx *args);

// The parts about the view and over it: the work's outline, the bars, the menus, the tip, the caret and the busy
// circle. `top_tools` is the tools of the bar, and `time_ms` the frame's time. It gives 1 where it drew the caret
int window_parts_draw(const GuiWindowCtx *args);

#endif
