// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mergeview.h: a file in conflict over the editor, the work host's view of the CLI's merge (code/merge_view.h). A bar
// at its top names the file and how many conflicts stay open. Mark Resolved, Previous, Next and the close tool go at
// its right.
//
// Under the bar go three columns: Yours, the result and Theirs. Each stretch that the three share sits level across
// them, with each line's number in its column's gutter. A conflict's head row holds git's name for each side, and the
// buttons Yours, Both, Edit and Theirs in the middle. Yours and Theirs have tints of their own. An open result has
// stripes. While the reader writes a conflict, Done takes the place of the buttons, and a caret follows the text.
//
// The wheel, the arrows, the pages, Home and End scroll the rows. The window's `next-change` and `previous-change` come
// as keys of those names and step from conflict to conflict.
// While the reader writes, the text and Enter and Backspace go to the conflict's text, and Escape or Ctrl+Enter ends
// it. Mark Resolved writes the result, stages the file and closes the view (mergeview.c)
#ifndef GUI_WINDOW_MERGEVIEW_H
#define GUI_WINDOW_MERGEVIEW_H
#include "../../../includes/window/work.h"

// The sizes in unscaled pixels: the bar's height, a row's, a gutter's width, the padding, and a tool's side with its
// icon's. Then a button's height and the gap between two buttons. Last, the text sizes of the bar and of a row
#define GUI_MERGEVIEW_BAR 30
#define GUI_MERGEVIEW_ROW 20
#define GUI_MERGEVIEW_GUTTER 44
#define GUI_MERGEVIEW_PAD 8
#define GUI_MERGEVIEW_TOOL 22
#define GUI_MERGEVIEW_TOOL_ICON 14
#define GUI_MERGEVIEW_BUTTON 18
#define GUI_MERGEVIEW_GAP 6
#define GUI_MERGEVIEW_BAR_SIZE 12u
#define GUI_MERGEVIEW_LINE_SIZE 12u
// the alpha of a side's tint, of an open result's stripes, and the room between two stripes in unscaled pixels
#define GUI_MERGEVIEW_TINT 0x30u
#define GUI_MERGEVIEW_STRIPES 0x40u
#define GUI_MERGEVIEW_STRIPE_ROOM 6

// What a press is on: the close tool, Mark Resolved, Previous and Next. From GUI_MERGEVIEW_TAKES on, a button of a
// conflict's head: GUI_MERGEVIEW_ACTIONS of them for each conflict in turn, Yours, Both, Edit, Theirs and Done. From
// GUI_MERGEVIEW_ROWS on, the row whose index is the number less GUI_MERGEVIEW_ROWS
#define GUI_MERGEVIEW_CLOSE 1u
#define GUI_MERGEVIEW_RESOLVE 2u
#define GUI_MERGEVIEW_PREVIOUS 3u
#define GUI_MERGEVIEW_NEXT 4u
#define GUI_MERGEVIEW_TAKES 16u
#define GUI_MERGEVIEW_ACTIONS 5u
#define GUI_MERGEVIEW_ROWS 0x10000u

// the merge's table of the work host
extern const GuiWorkTable gui_mergeview_table;

// The file that the last Mark Resolved wrote and staged, into `path_out`, sized for CLI_PATH_MAX_LEN. 1 once for each
// such write, else 0. The window then reads the file again in an open tab of it
int gui_mergeview_resolved(char *path_out);

#endif
