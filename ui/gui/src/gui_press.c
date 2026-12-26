// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_press.c: the press of a button on the main window (gui_press.h)
#include "gui_press.h"
#include "window_texts.h"

static GuiPress s_press;

const GuiPress *gui_press_state(void)
{
    return &s_press;
}

void gui_press_count(const GuiPressCfg *args)
{
    const unsigned long long now_ms = clock_milliseconds();
    const int adjacent = ((args->x - s_press.clicked_x) <= GUI_CLICK_ADJACENT) &&
                         ((s_press.clicked_x - args->x) <= GUI_CLICK_ADJACENT) &&
                         ((args->y - s_press.clicked_y) <= GUI_CLICK_ADJACENT) &&
                         ((s_press.clicked_y - args->y) <= GUI_CLICK_ADJACENT);
    s_press.clicks = (now_ms <= s_press.double_click_deadline_ms) && adjacent ? s_press.clicks + 1u : 1u;
    s_press.double_click_deadline_ms = now_ms + GUI_DOUBLE_CLICK_MS;
    s_press.clicked_x = args->x;
    s_press.clicked_y = args->y;
}

void gui_press_begin(const GuiPressCfg *args)
{
    s_press.dragging = args->editor;
    s_press.terminal_dragged = args->terminal;
    s_press.moved = *args->hit;
}

void gui_press_over(const GuiPressCfg *args)
{
    s_press.moved = *args->hit;
}

void gui_press_grip(const GuiPressCfg *args)
{
    s_press.grip = args->grip;
    s_press.terminal_height = 0u;
}

int gui_press_height(const GuiPressCfg *args)
{
    const int moved = args->height != s_press.terminal_height;
    s_press.terminal_height = args->height;
    return moved;
}

void gui_press_column(const GuiPressCfg *args)
{
    s_press.column_drag = args->column;
}

void gui_press_work_hold(const GuiPressCfg *args)
{
    s_press.work_dragged = 1;
    if (args->right)
    {
        s_press.work_right = 1;
        s_press.work_menu_skipped = 1;
    }
}

void gui_press_work_release(void)
{
    s_press.work_dragged = 0;
    s_press.work_right = 0;
}

int gui_press_menu_take(void)
{
    const int skipped = s_press.work_menu_skipped;
    s_press.work_menu_skipped = 0;
    return skipped;
}

void gui_press_editor_end(void)
{
    s_press.dragging = 0;
}

void gui_press_terminal_end(void)
{
    s_press.terminal_dragged = 0u;
}
