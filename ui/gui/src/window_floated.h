// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated.h: the window beside the main one, with its frame, its hits and its draw. It holds a tool, the view
// over the editor or the preview (view_panes.h). Its state is static in window_floated.c, one for each program. The
// calls read the main window through a const pointer alone. The inputs come through window.c (window_floated.c)
#ifndef GUI_WINDOW_FLOATED_H
#define GUI_WINDOW_FLOATED_H
#include "embed_dispatch_layout.h"
#include "window_internal.h"

typedef struct
{
    int pixels;
} WindowFloatedCtx;

typedef struct GuiFloatedCfg GuiFloatedCfg;

// `dragged` while a press of the right button holds the view
#define GUI_FLOATED_HELD_RIGHT 2u

// The frame that its pane or the terminal draws in. Then the screen of the terminal that a drag began in, one past it,
// 0 for none. `dragged` is 1 while a press of the left button on the view holds, and GUI_FLOATED_HELD_RIGHT while a
// press of the right button holds. Then its pointer, and floated_raster.c holds its raster. Then the size of its
// client, and the scale that the system draws it at. Last, whether it owes a frame
typedef struct
{
    WindowFrame frame;
    unsigned int dragged;
    Pointer pointer;
    unsigned int width;
    unsigned int height;
    int scale;
    int pending;
} GuiFloated;

// The size of the client and its scale. Then what a press holds. Last, whether a layout gives the view or the preview
// its place under the title row
struct GuiFloatedCfg
{
    unsigned int width;
    unsigned int height;
    int scale;
    unsigned int dragged;
    int part;
};

const GuiFloated *gui_floated_state(void);
// the record of its pointer, for the calls of pointer.h
Pointer *gui_floated_pointer(void);
void gui_floated_size(const GuiFloatedCfg *args);
void gui_floated_drag(const GuiFloatedCfg *args);
// a frame owed, and then the frame drawn
void gui_floated_owe(void);
void gui_floated_drawn(void);
// The frame made again for the size, the scale and what floats. It is the client whole, as the side, the panel and the
// column. The terminal is under the title row, its tabs' head over its screens. With `part`, the view or the preview
// takes the client under the title row
void gui_floated_layout(const GuiFloatedCfg *args);

typedef struct
{
    const GuiFloated *(*state)(void);
    Pointer *(*pointer)(void);
    void (*size)(const GuiFloatedCfg *args);
    void (*drag)(const GuiFloatedCfg *args);
    void (*owe)(void);
    void (*drawn)(void);
    void (*layout)(const GuiFloatedCfg *args);
} GuiFloatedNs;
EMBED_TABLE_LAYOUT(GuiFloatedNs, state, pointer, size, drag, owe, drawn, layout);
EMBED_TABLE_STORAGE GuiFloatedNs gui_floated EMBED_UNUSED = {
    .state = gui_floated_state,
    .pointer = gui_floated_pointer,
    .size = gui_floated_size,
    .drag = gui_floated_drag,
    .owe = gui_floated_owe,
    .drawn = gui_floated_drawn,
    .layout = gui_floated_layout,
};

// `pixels` of the page at the floated window's scale
int window_floated_pixels(const WindowFloatedCtx *args);

// whether the floated tool is the terminal
int window_floated_terminal(void);

// the close mark's box, at the right end of the pane's title row
Rect window_floated_close_rect(void);

// the number of the pane that the floated tool draws in, and the first tool's where no tool floats
unsigned int window_floated_pane_number(void);

// The floated window drawn on its raster: the pane, the terminal, the view or the preview that floats, then the close
// mark. It draws nothing while no part floats
void window_floated_draw(const GuiWindowCtx *args);

#endif
