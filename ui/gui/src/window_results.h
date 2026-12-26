// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_results.h: what a command of the CLI left for the window to show. The window comes through a const pointer,
// and a call that changes it goes through window_own.h (window_results.c)
#ifndef GUI_WINDOW_RESULTS_H
#define GUI_WINDOW_RESULTS_H
#include "window_internal.h"

// The question of the command, the setting that it saved, and the view that it opened over the editor. Then what it
// asked of the zoom, the panes and the tabs
void window_view_result_shown(const GuiWindowCtx *args);
// What the commands of the tabs ask of the window. The window draws the view now on display, with its notebook. It also
// opens the menu of the marked files, or of the bookmarks, at the editor
void window_tab_wish_done(const GuiWindowCtx *args);

#endif
