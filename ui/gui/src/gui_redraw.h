// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_redraw.h: what the main window owes the screen. That is a whole frame, the parts of the frame that changed, or
// the caret or the busy circle alone. It is static state of gui_redraw.c, one for each program. The view's thread reads
// it after each step and pays it (gui_redraw.c)
#ifndef GUI_REDRAW_H
#define GUI_REDRAW_H
#include "../../../includes/graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct GuiRedrawCfg GuiRedrawCfg;

// Whether the window owes a whole frame. Then the union of the parts of the frame that changed since its last display,
// empty for none. A whole frame draws them all. Then whether the caret alone changed its ink, and whether the busy
// circle alone changed its stage, with nothing else to draw
typedef struct
{
    int pending;
    Rect damage;
    int caret_alone;
    int busy_alone;
} GuiRedraw;

// Whether the window owes a frame, and a part of the frame. Then whether the caret and the busy circle draw alone.
// Last, whether a draw is of the whole frame
struct GuiRedrawCfg
{
    int on;
    Rect rect;
    int caret;
    int busy;
    int whole;
};

const GuiRedraw *gui_redraw_state(void);
// nothing owed
void gui_redraw_begin(void);
// a whole frame owed
void gui_redraw_owe(void);
// a whole frame owed where `on`, and what the window owed stays where it is 0
void gui_redraw_owe_where(const GuiRedrawCfg *args);
// The rectangle `rect` joined to the parts that changed, where an empty one adds nothing. Their union is the smallest
// rectangle that holds both
void gui_redraw_damage_add(const GuiRedrawCfg *args);
// the parts that changed, taken: the window then owes none of them
Rect gui_redraw_damage_take(void);
// whether the caret and the busy circle each draw alone at the next draw
void gui_redraw_alone(const GuiRedrawCfg *args);
// a draw of the frame begun. With `whole` it draws every change, and the window then owes nothing
void gui_redraw_drawn(const GuiRedrawCfg *args);
// the caret drawn, and the busy circle drawn
void gui_redraw_caret_drawn(void);
void gui_redraw_busy_drawn(void);

typedef struct
{
    const GuiRedraw *(*state)(void);
    void (*begin)(void);
    void (*owe)(void);
    void (*owe_where)(const GuiRedrawCfg *args);
    void (*damage_add)(const GuiRedrawCfg *args);
    Rect (*damage_take)(void);
    void (*alone)(const GuiRedrawCfg *args);
    void (*drawn)(const GuiRedrawCfg *args);
    void (*caret_drawn)(void);
    void (*busy_drawn)(void);
} GuiRedrawNs;
EMBED_TABLE_LAYOUT(GuiRedrawNs, state, begin, owe, owe_where, damage_add, damage_take, alone, drawn, caret_drawn,
                   busy_drawn);
EMBED_TABLE_STORAGE GuiRedrawNs gui_redraw EMBED_UNUSED = {
    .state = gui_redraw_state,
    .begin = gui_redraw_begin,
    .owe = gui_redraw_owe,
    .owe_where = gui_redraw_owe_where,
    .damage_add = gui_redraw_damage_add,
    .damage_take = gui_redraw_damage_take,
    .alone = gui_redraw_alone,
    .drawn = gui_redraw_drawn,
    .caret_drawn = gui_redraw_caret_drawn,
    .busy_drawn = gui_redraw_busy_drawn,
};

#endif
