// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated.h: the frame, the hits and the draw of the floated window. Each call reads the window through a const
// pointer alone. The inputs of the floated window and its state are in window.c (window_floated.c)
#ifndef GUI_WINDOW_FLOATED_H
#define GUI_WINDOW_FLOATED_H
#include "window_internal.h"

typedef struct
{
    const WindowWindow *window_read;
    WindowFrame *frame_out;
    int pixels;
} WindowFloatedCtx;

// `pixels` of the page at the floated window's scale
int window_floated_pixels(const WindowFloatedCtx *args);

// whether the floated tool is the terminal
int window_floated_terminal(const GuiWindowCtx *args);

// The frame that the pane draws and reads its input in: the client whole, as the side, the panel and the column. The
// pane is all the way in, and its colors are whole. The terminal is under the title row, its tabs' head over its
// screens
void window_floated_frame(const WindowFloatedCtx *args);

// The view or the preview takes the client under the title row, as the editor's rect and the preview's rect. The
// preview shows as it shows beside the text
void window_floated_part_frame(const WindowFloatedCtx *args);

// the close mark's box, at the right end of the pane's title row
Rect window_floated_close_rect(const WindowFloatedCtx *args);

// the number of the pane that the floated tool draws in, and the first tool's where no tool floats
unsigned int window_floated_pane_number(void);

// The floated window drawn on its raster: the pane, the terminal, the view or the preview that floats, then the close
// mark. It draws nothing while no part floats
void window_floated_draw(const GuiWindowCtx *args);

#endif
