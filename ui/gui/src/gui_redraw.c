// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_redraw.c: what the main window owes the screen (gui_redraw.h)
#include "gui_redraw.h"

static GuiRedraw s_redraw;

const GuiRedraw *gui_redraw_state(void)
{
    return &s_redraw;
}

void gui_redraw_begin(void)
{
    s_redraw = (GuiRedraw){0};
}

void gui_redraw_owe(void)
{
    s_redraw.pending = 1;
}

void gui_redraw_owe_where(const GuiRedrawCfg *args)
{
    s_redraw.pending = s_redraw.pending || args->on;
}

void gui_redraw_damage_add(const GuiRedrawCfg *args)
{
    const Rect add = args->rect;
    const Rect had = s_redraw.damage;
    if ((add.width <= 0) || (add.height <= 0))
    {
        return;
    }
    if ((had.width <= 0) || (had.height <= 0))
    {
        s_redraw.damage = add;
        return;
    }
    const int left = (had.x < add.x) ? had.x : add.x;
    const int top = (had.y < add.y) ? had.y : add.y;
    const int right = ((had.x + had.width) > (add.x + add.width)) ? (had.x + had.width) : (add.x + add.width);
    const int foot = ((had.y + had.height) > (add.y + add.height)) ? (had.y + had.height) : (add.y + add.height);
    s_redraw.damage = (Rect){left, top, right - left, foot - top};
}

Rect gui_redraw_damage_take(void)
{
    const Rect damage = s_redraw.damage;
    s_redraw.damage = (Rect){0, 0, 0, 0};
    return damage;
}

void gui_redraw_alone(const GuiRedrawCfg *args)
{
    s_redraw.caret_alone = args->caret;
    s_redraw.busy_alone = args->busy;
}

void gui_redraw_drawn(const GuiRedrawCfg *args)
{
    s_redraw.pending = 0;
    if (args->whole)
    {
        gui_redraw_begin();
    }
}

void gui_redraw_caret_drawn(void)
{
    s_redraw.caret_alone = 0;
}

void gui_redraw_busy_drawn(void)
{
    s_redraw.busy_alone = 0;
}
