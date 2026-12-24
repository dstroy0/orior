// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reviewview.h: a change reviewed by its structure over the editor, the work host's view of the CLI's review
// (code/review.h). A bar at its top holds the sentence that names the two sides, and the close tool.
//
// Under the bar go the CLI's rows. A piece's head row has a stripe at its left in the color of how the change touched
// it. A line put in has the second mark's tint, and a line taken out the first's. A line that both texts share has no
// tint. A line's number in the file goes in the gutter, with a plus or a minus after it.
//
// A gap row holds a line across, and a file named apart shows its path in a quieter color. The CLI's sentence stands in
// place of rows where the change touches nothing.
//
// A press on a row with a place in a file closes the view, and the window opens the file at that line. The wheel and
// the arrows, the pages, Home and End scroll the rows. Escape closes through the host (reviewview.c)
#ifndef GUI_WINDOW_REVIEWVIEW_H
#define GUI_WINDOW_REVIEWVIEW_H
#include "../../../includes/window/work.h"

// the sizes in unscaled pixels: the bar's height, a row's, the gutter's width, the padding and the stripe's width.
// Also a tool's side and its icon's. Last, the text sizes of the bar and of a row
#define GUI_REVIEWVIEW_BAR 30
#define GUI_REVIEWVIEW_ROW 20
#define GUI_REVIEWVIEW_GUTTER 56
#define GUI_REVIEWVIEW_PAD 8
#define GUI_REVIEWVIEW_STRIPE 3
#define GUI_REVIEWVIEW_TOOL 22
#define GUI_REVIEWVIEW_TOOL_ICON 14
#define GUI_REVIEWVIEW_BAR_SIZE 12u
#define GUI_REVIEWVIEW_LINE_SIZE 12u
// the alpha of a row's tint
#define GUI_REVIEWVIEW_TINT 0x38u

// what a press is on: the close tool. From GUI_REVIEWVIEW_ROWS on, it is the row whose index is its number less
// GUI_REVIEWVIEW_ROWS
#define GUI_REVIEWVIEW_CLOSE 1u
#define GUI_REVIEWVIEW_ROWS 16u

// the review's table of the work host
const WorkTable *gui_reviewview_work_table(void);

// the file and its line from 0 that the last press went to, into `path_out` and `line_out`: 1 once after each such
// press, else 0
int gui_reviewview_went(char *path_out, unsigned int *line_out);

#endif
