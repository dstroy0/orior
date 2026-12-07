// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// definitions.h: the Definitions pane's table, in the column at the right of the work. It has a row for each row of the
// displayed file's definitions (editor/definitions.h). A head is a quiet line.
//
// A form shows its gloss on a second line under it, and a pair shows its verdict there. A name of a map and a ruleset's
// type go at a column of their own. A guide goes down each level that a row is under. A press on a row opens its file
// at its line (gui_definitions.c)
#ifndef GUI_WINDOW_DEFINITIONS_H
#define GUI_WINDOW_DEFINITIONS_H
#include "pane.h"

// the sizes in the page's pixels: the column of the second text of a map's or a ruleset's row, from the row's text.
// Also the height of a row's second line, and the text size on it
#define GUI_DEFINITIONS_ASIDE 120
#define GUI_DEFINITIONS_ASIDE_LINE 18
#define GUI_DEFINITIONS_ASIDE_SIZE 12u

// the Definitions pane's table
extern const GuiPaneTable gui_definitions_table;

#endif
