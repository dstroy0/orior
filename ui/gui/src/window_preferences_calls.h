// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_preferences_calls.h: the calls between the main window and the window of Preferences. Preferences asks the
// main window for a setting, a command or a color, and the program passes the inputs of Preferences on
// (window_preferences_calls.c)
#ifndef GUI_WINDOW_PREFERENCES_CALLS_H
#define GUI_WINDOW_PREFERENCES_CALLS_H
#include "window_internal.h"

// Preferences begun with the answers of the main window: 1, or 0 where no place is there for its ground
int window_preferences_begin(void);

#endif
