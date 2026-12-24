// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// profile.h: the Profile tool's pane table, a foot table: the Profile pane in the panel at the work's foot. Every word
// and count of it is the Profile pane module's (debug/profile_pane.h).
//
// Its head holds the status line, in the first mark's color where it reports a failure. A Stop button follows it at the
// right while a profile runs.
//
// Its rows are the zoom chain's functions, each at its depth, then the functions of the table below them. A row shows
// the function's name, then its file and line, and its counts at the right. A notice row shows quieter.
//
// A press on Stop stops the profile. A press on a function opens its file at its line, where the file is in the tree.
// The menu of a row zooms and opens (gui_profile.c)
#ifndef GUI_WINDOW_PROFILE_H
#define GUI_WINDOW_PROFILE_H
#include "pane.h"

// the head's action: Stop
#define GUI_PROFILE_STOP 1u

// The sizes in unscaled pixels: the Stop button across, and the gap before a row's second text. Then the text sizes of
// the status line and of a row
#define GUI_PROFILE_STOP_WIDTH 64
#define GUI_PROFILE_GAP 12
#define GUI_PROFILE_STATUS_SIZE 12u
#define GUI_PROFILE_ROW_SIZE 12u

// the Profile tool's pane table
const GuiPaneTable *gui_profile_pane_table(void);

#endif
