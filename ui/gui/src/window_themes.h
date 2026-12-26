// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_themes.h: the palette of the window made for the scheme, for the theme on display and for the color that the
// reader edits. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_themes.c)
#ifndef GUI_WINDOW_THEMES_H
#define GUI_WINDOW_THEMES_H
#include "window_internal.h"

// The palette made anew: the scheme's colors and the displayed file's tokens. The color settings go over them, and the
// chosen theme's colors over those. Then the frame lays out again, and Preferences' chosen palette comes again from it.
// Last, the chosen theme's icons go to the explorer, and its image to the raster behind the editor
void window_palette_rebuild(const GuiWindowCtx *args);

void window_theme_wish_done(const GuiWindowCtx *args);

// the themes read from the settings as the window starts, with the palette of the theme and of the scheme
void window_themes_read(const GuiWindowCtx *args);

// a color of Colors edited while a theme shows, which goes into the theme and into the palette
void window_theme_colored(const GuiWindowCtx *args);

#endif
