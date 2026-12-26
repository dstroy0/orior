// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_menu_gesture.h: the gesture of the system for a menu, which opens the menu of what is under the pointer. The
// window comes through a const pointer, and a call that changes it goes through window_own.h (window_menu_gesture.c)
#ifndef GUI_WINDOW_MENU_GESTURE_H
#define GUI_WINDOW_MENU_GESTURE_H
#include "window_internal.h"

// The system's gesture for a menu. The open menus close first, and the menu of what is at the pointer opens there. No
// menu opens on an open menu. The terminal's panel gives its own for every place on it. Then a tab's, the side_menu's,
// the editor's, and the displayed pane's table's for a row of it or for the pane off its rows
void window_menu(const InputHandlerCfg *args);

#endif
