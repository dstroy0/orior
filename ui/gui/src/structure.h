// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// structure.h: the Structure tool's side pane table, the Outline. It has a row for each declaration of the displayed
// file, read where the symbols' outline is (code/symbols.h). The table's mark goes before each row's name, with a guide
// down each level it is under. The row of the declaration that the cursor is in is the current one. A press on a row
// puts the cursor on its line (gui_structure.c)
#ifndef GUI_WINDOW_STRUCTURE_H
#define GUI_WINDOW_STRUCTURE_H
#include "pane.h"

// the sizes in the page's pixels: the mark's box, the gap after it and the mark's text size
#define GUI_STRUCTURE_MARK 16
#define GUI_STRUCTURE_GAP 6
#define GUI_STRUCTURE_MARK_SIZE 11u

// the Structure tool's pane table
extern const GuiPaneTable gui_structure_table;
// The Outline kept on the file at `path`, as the views keep its path, while a view holds it. NULL ends the pin, and the
// Outline follows the file displayed again
void gui_structure_pin(const GuiPaneCfg *args);

#endif
