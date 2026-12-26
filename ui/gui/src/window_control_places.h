// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_control_places.h: the place on the window of a control that the pointer command names. The window comes
// through a const pointer, and a call that changes it goes through window_own.h (window_control_places.c)
#ifndef GUI_WINDOW_CONTROL_PLACES_H
#define GUI_WINDOW_CONTROL_PLACES_H
#include "window_internal.h"

// Find the control of the type `key` with the name `name`, as the pointer command's `to` names one. Put its
// rectangle into `rect_out` and return 1. Return 0 if the window has no such control.
//
// The types are a strip tool, a bar tool, a menu, an item, a tab, a window control, the grip, a row and an action. A
// tool and a tab go by name, and a menu by its title. An item goes by the command it runs, to the next control on the
// way to it. That is its menu's title, the row whose items hold it, or its own row.
//
// A window control is minimize, maximize or close. The grip is the foot panel's top line. A row of the side pane or the
// foot pane goes by its text, and a pane head's action by its label.
int window_control_rect(const GuiWindowCtx *args);

#endif
