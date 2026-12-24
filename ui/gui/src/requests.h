// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests.h: the Requests view of the Comms pane. It is the table that the Comms table passes its head, rows and
// presses to, while the Requests view shows. Its head is two rows of choices that the CLI answers
// (requests/requests.h). They are Send and Copy as curl, then the environments, with the chosen one lit.
//
// Its rows are the CLI's: the status in the tone of its class, the times, and the groups with their arrows. Also the
// headers and the sent text, in the code face one guide in, and the body in the code face. Then the rows that tell why
// the window does not draw the body, in a quieter tone. Last, each answer with its box, and a compare's lines, each
// with its sign.
//
// A press on a group opens or closes it, and a press on an answer's box checks it. A press on an answer shows it, and a
// press on Compare compares the two checked answers (requests.c).
#ifndef GUI_WINDOW_REQUESTS_H
#define GUI_WINDOW_REQUESTS_H
#include "pane.h"

// the sizes in the page's pixels: an answer's box and the gap after it, and a row's text size
#define GUI_REQUESTS_BOX 11
#define GUI_REQUESTS_BOX_GAP 6
#define GUI_REQUESTS_SIZE 12u

// the Requests view's table, reached through the Comms table and in no tool's place of its own
const GuiPaneTable *gui_requests_pane_table(void);

#endif
