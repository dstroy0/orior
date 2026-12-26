// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_menu_choices.h: what a choice of a menu or of the quick open runs, and the close of the open menus. The window
// comes through a const pointer, and a call that changes it goes through window_own.h (window_menu_choices.c)
#ifndef GUI_WINDOW_MENU_CHOICES_H
#define GUI_WINDOW_MENU_CHOICES_H
#include "window_internal.h"

// The open menus closed, as menu.js closes them on a press or the wheel away from them. They also close as the window
// resizes or its keys go to another window
void window_menus_close(const GuiWindowCtx *args);

// The right button pressed or the wheel turned at x, y. Away from the open menus it closes them, as menu.js closes them
// on any press or wheel outside them. On a menu, or on the bar's titles while the bar's menu is open, it does nothing
void window_menus_away(const GuiWindowCtx *args);

// a menu's choice: the menus laid out again and, `on` where the reader chose an item, the `item`'s command run with
// its keys
void window_menu_chosen(const GuiWindowCtx *args);

// What a choice of the quick open opens: a file at its place where it has one, or a command run with its keys
void window_quick_chosen(const GuiWindowCtx *args);

#endif
