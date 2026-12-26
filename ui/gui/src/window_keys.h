// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_keys.h: the keys and the typed text of the window, and the focus that comes and goes. The window comes through
// a const pointer, and a call that changes it goes through window_own.h (window_keys.c)
#ifndef GUI_WINDOW_KEYS_H
#define GUI_WINDOW_KEYS_H
#include "window_internal.h"

// The key `name` taken, `on` where the name's pane is and no view takes it. The menu key and Shift+F10 open the
// terminal's menu at its key field while the panel takes the keys. They open the view's menu under the caret while the
// editor has them. The panel takes the keys ahead of the window while no menu is open. Then the menus' keys, a
// command's own, a tool's, the panels' and else the view's
void window_key_take(const GuiWindowCtx *args);

void window_key(const InputHandlerCfg *args);

// The keys gone to another window: the menus open close, and the caret stands still until the keys come back.
void window_blur(const InputHandlerCfg *args);

// The focus come to the main window or to Preferences' window: the signal moves to the edge of the one that holds it.
// On the main window, the caret's blink begins again after the input rest.
void window_focus(const InputHandlerCfg *args);

void window_text(const InputHandlerCfg *args);

#endif
