// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_scrolls.h: the scroll of the editor, and the presses and the drags of the scrollbars and of the terminal's top
// edge. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_scrolls.c)
#ifndef GUI_WINDOW_SCROLLS_H
#define GUI_WINDOW_SCROLLS_H
#include "window_internal.h"

// a line's height and a cell's width of the editor's code, in pixels at the frame's scale, into `line_out` and
// `cell_out`
void window_scroll_units(const GuiWindowCtx *args);

// The part of the frame a scroll changes: the editor's text and gutter, its two scrollbars and the map's column
void window_scroll_damage(const GuiWindowCtx *args);

// One step of the autoscroll and of the scroll at a frame. A thumb's drag puts the view at its line first. Then the
// scroll moves, and the window takes the view's frame anew where the view moved. The editor draws the part of a line
// past them
void window_scroll_step(const GuiWindowCtx *args);

// A press at x, y on the editor's scrollbar down, `on` 0, or across, 1. An arrow moves the view one line or one cell,
// and the track a view's length. The thumb begins a drag, kept where the press took it. It returns 1 where the press
// was on the scrollbar
int window_editor_bar_press(const GuiWindowCtx *args);

// the thumb of the scrollbar a press took dragged to x, y, the view's first line or cell column where it puts it
void window_editor_bar_drag(const GuiWindowCtx *args);

// A press at x, y on the tabs row's scrollbar. An arrow moves the row by GUI_TABS_STEP pixels, the track by the row's
// width, and the thumb begins a drag. It returns 1 where the press was on the scrollbar
int window_tabs_bar_press(const GuiWindowCtx *args);

// the tabs row's thumb dragged to x, the row moved to show the side_menu where the thumb puts it
void window_tabs_bar_drag(const GuiWindowCtx *args);

// The terminal's height for its top edge dragged to y, in the page's pixels. It stays between its least and its max
// as the frame lays it out, and goes to the terminal where it moved
void window_terminal_drag(const GuiWindowCtx *args);

#endif
