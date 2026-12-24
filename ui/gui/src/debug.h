// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug.h: the Debug tool's pane table, a foot table: the Debug pane in the panel at the work's foot. Every word and
// count of it is the debug module's (debug/debug_pane.h).
//
// Its head holds the bar, with a box for each step that the module shows. A step that cannot act shows quieter. Each
// shows its icon where the icons carry one, and else its label. The status line comes after them, in the first mark's
// color where it reports a failure. Then the views' choices, with the displayed one lit, and the field of the displayed
// view, which takes the keys.
//
// Its rows are the displayed view's:
//
// - a frame with its function, and its file and line at the right, with the chosen frame marked.
// - a scope or a variable at its depth, with its arrow where it opens, its name, its value and its type.
// - a watch with its box, its expression and its value.
// - a console line in its type's color.
//
// A press on a step runs it, and a press on a choice shows its view. A press on a frame chooses it and opens its file.
// A press on an arrow opens or closes the row. A press on a watch's box takes the watch out (debug.c).
#ifndef GUI_WINDOW_DEBUG_H
#define GUI_WINDOW_DEBUG_H
#include "pane.h"

// the head's actions: the step `at` as GUI_DEBUG_STEP_FIRST and `at` after it, the view `view` as GUI_DEBUG_VIEW_FIRST
// and `view` after it, and the field
#define GUI_DEBUG_STEP_FIRST 1u
#define GUI_DEBUG_VIEW_FIRST 16u
#define GUI_DEBUG_FIELD 32u

// the sizes in unscaled pixels: a step's box across and the gap after it, its icon's side, and a view's choice across.
// Also the gap before a row's second text and before its type at the right, and a watch's box. Last, the text sizes of
// the status line and of a row
#define GUI_DEBUG_STEP 84
#define GUI_DEBUG_STEP_GAP 4
#define GUI_DEBUG_STEP_ICON 14
#define GUI_DEBUG_VIEW 96
#define GUI_DEBUG_GAP 12
#define GUI_DEBUG_BOX 11
#define GUI_DEBUG_STATUS_SIZE 12u
#define GUI_DEBUG_ROW_SIZE 12u

// the Debug tool's pane table
const GuiPaneTable *gui_debug_pane_table(void);

#endif
