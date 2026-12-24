// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook.h: a notebook as cells over the editor, the work host's view of the CLI's notebook model
// (notebooks/notebook_cells.h). A bar at its top holds the kernel's text and the kernel's tools, each an icon. They
// stand for Run All, Restart and Run All, Interrupt, Restart and Stop. A tool that cannot act now is quieter.
//
// Under the bar go the model's rows. A cell's rows have a ground, and a stripe at their left shows the cell's state.
// The stripe is the signal's color on the cell in the edit, and the failure's color on a cell whose run failed. A
// cell that runs has the third mark's color, and a cell out of date the quietest text's color. A code cell's first row
// shows its count in the gutter.
//
// A source line shows in the code face in its runs' colors. An output line shows in the quieter text color, or in the
// error color where it went to stderr. A cut output shows its line and its Show All sentence. The add row shows a plus
// in the gutter and a line across. A notebook with no cells shows an add row alone.
//
// A press on a source row gives the keys to its cell at the line and the column of the press. A press on the add row
// adds a code cell after its cell. A press on a cut row shows the output whole. A press on the kernel's text opens the
// menu of the machine's kernels, and a press on a tool runs it. The wheel scrolls the rows.
//
// The keys and the text go to the cell in the edit, and Escape lets the keys go. The view's menu is the menu of the
// cell under the pointer (notebook.c)
#ifndef GUI_WINDOW_NOTEBOOK_H
#define GUI_WINDOW_NOTEBOOK_H
#include "../../../includes/window/work.h"

// the sizes in unscaled pixels: the bar's height, a row's, the gutter's width, the padding, the stripe's width, a
// tool's side and its icon's. Last, the text sizes of the bar and of a line
#define GUI_NOTEBOOK_BAR 30
#define GUI_NOTEBOOK_ROW 20
#define GUI_NOTEBOOK_GUTTER 56
#define GUI_NOTEBOOK_PAD 8
#define GUI_NOTEBOOK_STRIPE 3
#define GUI_NOTEBOOK_TOOL 22
#define GUI_NOTEBOOK_TOOL_ICON 14
#define GUI_NOTEBOOK_BAR_SIZE 12u
#define GUI_NOTEBOOK_LINE_SIZE 12u

// What a press is on: the kernel's text, then the tools Run All, Restart and Run All, Interrupt, Restart and Stop.
// From GUI_NOTEBOOK_ROWS on, it is the model's row whose index is its number less GUI_NOTEBOOK_ROWS
#define GUI_NOTEBOOK_KERNEL 1u
#define GUI_NOTEBOOK_RUN_ALL 2u
#define GUI_NOTEBOOK_RESTART_RUN_ALL 3u
#define GUI_NOTEBOOK_INTERRUPT 4u
#define GUI_NOTEBOOK_RESTART 5u
#define GUI_NOTEBOOK_STOP 6u
#define GUI_NOTEBOOK_ROWS 16u

// the notebook's table of the work host
const WorkTable *gui_notebook_work_table(void);

// the notebook under `key` made the one that the view shows, and the key that the view shows, empty for none
void gui_notebook_show(const char *key);
const char *gui_notebook_shown(void);

#endif
