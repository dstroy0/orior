// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_item_states.h: whether an item of the menus is off and whether it has its check mark, from the view on
// display and the panes. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_item_states.c)
#ifndef GUI_WINDOW_ITEM_STATES_H
#define GUI_WINDOW_ITEM_STATES_H
#include "window_internal.h"

// The displayed view's file under the tree into `value_out`, sized for PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
int window_displayed_place(const GuiWindowCtx *args);

// whether the view over the editor is the diff view or the merge view, which step from change to change
int window_work_compares(const GuiWindowCtx *args);

// The menus' answer to whether an item is off. It is off where it needs a file open and none is, or text chosen in the
// terminal and none is. It is off where it needs the view on display changed and it is not, or any view changed and
// none is. It is off where it needs a file of SQL, of requests or of TeX on display and the file is not of it.
//
// It is off where it needs a file's view on display and none is. It is off where it needs changes, the view on display
// has none, and no diff view or merge view is over the editor. It is off where it needs a compare and no diff view or
// merge view is over the editor.
//
// Play and Retain are off with no macro recorded. A step of the Debug pane's bar is off where the bar has it off. Start
// of the Run menu is off with no job chosen, and its Stop with no displayed run that goes on. Else it is off where the
// reader can never choose it
int window_item_disabled(const CommandLineItem *item);

// The menus' answer to the state an item shows. Reduce Motion shows the saved setting or the system's wish, and Do Not
// Disturb shows while it stops the notices. Then the terminal's own
int window_item_checked(const CommandLineItem *item);

#endif
