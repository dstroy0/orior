// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_setting_values.h: the value of a setting taken into what the window draws with, and the settings read as the
// window starts. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_setting_values.c)
#ifndef GUI_WINDOW_SETTING_VALUES_H
#define GUI_WINDOW_SETTING_VALUES_H
#include "window_internal.h"

// Preferences' window opens where it is not open, and closes where it is open
void window_preferences_toggle(const GuiWindowCtx *args);

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the language of the
// messages, the bar's and the editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of
// `keys.`. The key of any other setting is the CLI's alone and changes nothing here
void window_setting_apply(const GuiWindowCtx *args);

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
void window_settings_read(const GuiWindowCtx *args);

// the row of Preferences for `key` given `value`
void window_preference_row_value(const GuiWindowCtx *args);

#endif
