// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diffview.h: a file's two texts side by side over the editor, the work host's view of the CLI's compare
// (code/diff_view.h). A bar at its top holds the file's label, the sides sentence and the where sentence. It also holds
// the box that sets white space aside and the box that compares by structure. Each box shows as pressed as the CLI
// answers it, and quieter where the CLI answers that it cannot act. Then the next change, the change before and close
// tools.
//
// Under the bar goes the summary, where the CLI answers one. Then the body: a row for each row of the CLI's, in two
// halves. The older text's line goes on the left and the newer's on the right, each a number cell and a text cell. A
// half has a tint by what its row is, and a side with no line is a gap. The CLI's sentence can stand in place of rows.
//
// A press on a tool steps or closes, and on a box turns its option. The wheel scrolls the rows, and the window's
// `next-change` and `previous-change` come as keys of those names and step. Escape closes through the host.
//
// The view can show a file's changes against its last commit. There, a press on a right line's number begins a review
// comment on that line, in a box under its row. Typed text, Enter and Backspace write it. Ctrl+Enter or Comment keeps
// it, and Escape or Cancel drops it.
//
// Each comment of the file sits in a box under the row of its line, with Resolve or Reopen and Delete. A resolved
// comment's box is quieter. Where no line holds a comment's text, its box has a dashed edge (diffview.c)
#ifndef GUI_WINDOW_DIFFVIEW_H
#define GUI_WINDOW_DIFFVIEW_H
#include "../../../includes/window/work.h"

// the sizes in unscaled pixels: the bar's height, the summary's, a row's, and a number cell's width. Also the padding,
// and a tool's side and its icon's. Then a box's side, the gap after it, and the width that a box takes with its
// words. Last, the text sizes of the bar, the summary, a line and a line's number
#define GUI_DIFFVIEW_BAR 30
#define GUI_DIFFVIEW_SUMMARY 22
#define GUI_DIFFVIEW_ROW 20
#define GUI_DIFFVIEW_NUMBER 44
#define GUI_DIFFVIEW_PAD 8
#define GUI_DIFFVIEW_TOOL 22
#define GUI_DIFFVIEW_TOOL_ICON 14
#define GUI_DIFFVIEW_BOX 11
#define GUI_DIFFVIEW_BOX_GAP 6
#define GUI_DIFFVIEW_BOX_WIDTH 170
#define GUI_DIFFVIEW_BAR_SIZE 12u
#define GUI_DIFFVIEW_SUMMARY_SIZE 12u
#define GUI_DIFFVIEW_LINE_SIZE 12u
#define GUI_DIFFVIEW_NUMBER_SIZE 11u
// the max units of a line that a half shows, with the bytes that they can take as UTF-8 and the end. Also the alpha
// that a half's tint has
#define GUI_DIFFVIEW_LINE_UNITS 256ULL
#define GUI_DIFFVIEW_LINE_BYTES 769u
#define GUI_DIFFVIEW_TINT 0x38u

// What a press is on: the next change, the change before, close, the white space box, and the structure box. Then a
// draft's Comment and Cancel. From GUI_DIFFVIEW_ROWS on, it is the row whose index is its number less
// GUI_DIFFVIEW_ROWS. From GUI_DIFFVIEW_NUMBERS on, the right line's number of such a row. From GUI_DIFFVIEW_NOTES on, a
// comment's button: two for each comment of the CLI's table in turn, Resolve or Reopen, and Delete
#define GUI_DIFFVIEW_NEXT 1u
#define GUI_DIFFVIEW_PREVIOUS 2u
#define GUI_DIFFVIEW_CLOSE 3u
#define GUI_DIFFVIEW_SPACE 4u
#define GUI_DIFFVIEW_STRUCTURE 5u
#define GUI_DIFFVIEW_KEEP 6u
#define GUI_DIFFVIEW_DROP 7u
#define GUI_DIFFVIEW_ROWS 16u
#define GUI_DIFFVIEW_NUMBERS 0x40000000u
#define GUI_DIFFVIEW_NOTES 0x50000000u
// the alpha of a comment box's ground, and the dashes and gaps of a gone comment's edge in unscaled pixels
#define GUI_DIFFVIEW_NOTE_TINT 0x30u
#define GUI_DIFFVIEW_DASH 4

// the compare's table of the work host
const WorkTable *gui_diffview_work_table(void);

#endif
