// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// references.h: the References tool's side pane table, the references that Find Usages found, as the CLI lists them
// (code/references.h). Under the pane's head is the report: the references and files counted with the name, or that it
// found none. Then a row for each file, with its mark, name, folder and count of references. Under a file that is open
// is a row for each reference, with its line and column at the right. Each has its line's text, with the name in
// signal. A press on a file's row closes or opens its references, and a press on a reference's row opens the file at
// the name (gui_references.c)
#ifndef GUI_WINDOW_REFERENCES_H
#define GUI_WINDOW_REFERENCES_H
#include "pane.h"

// the sizes in unscaled pixels: the report row, a count pill's padding, and the text sizes of the report, a place and a
// line's text. Also the bytes of a line that show before the name where the name is past the lead
#define GUI_REFERENCES_REPORT 20
#define GUI_REFERENCES_COUNT_PAD 6
#define GUI_REFERENCES_REPORT_SIZE 12u
#define GUI_REFERENCES_PLACE_SIZE 11u
#define GUI_REFERENCES_TEXT_SIZE 12u
#define GUI_REFERENCES_LEAD 30ULL
#define GUI_REFERENCES_LEAD_PAST 40ULL

// the References tool's pane table
extern const GuiPaneTable gui_references_table;

#endif
