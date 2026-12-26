// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_view_frames.h: the frames of the views on display, taken anew as a view, its size or its colors move. The
// window comes through a const pointer, and a call that changes it goes through window_own.h (window_view_frames.c)
#ifndef GUI_WINDOW_VIEW_FRAMES_H
#define GUI_WINDOW_VIEW_FRAMES_H
#include "window_internal.h"

// The terminal read again of its tabs: the panel and its panes. Then each pane's frame of its tab's text and the table
// of its runs' tokens, taken anew in place of those it gave back
void window_terminal_take(const GuiWindowCtx *args);

// The lines of the map beside the view, taken of the view where they moved. The map's column is whole, away or on
// display, and the window takes the lines either way. A map that comes back draws at once
void window_map_span(const GuiWindowCtx *args);

// The displayed view's frame and map taken anew in place of those it gave back, and its names table's count read.
// Then the displayed pane's data where the view's change reaches it. `edited` is 1 where the text changed, which the
// map's lines show no more. A take where the view only scrolled, `on` 1, marks the scroll's part of the frame changed.
// Any other take owes a frame whole
void window_view_take(const GuiWindowCtx *args);

// The editor's size goes to the view displayed, and the count of titles the bar shows goes to the menus, where either
// moved. Then the sizes of the terminal's screens
void window_view_resize(const GuiWindowCtx *args);

#endif
