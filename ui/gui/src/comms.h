// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comms.h: the Comms tool's pane table, which is in the panel at the work's foot. Its head is a row of four choices,
// Channels, Requests, Network and Report, with the displayed view lit.
//
// Under the head, the Channels view lays out the comms layer's count of parts and channels, and Read Again. Then a row
// for each group, part, channel and message that the CLI lists (comms/comms.h). A part's or a channel's row has its
// dot, in signal while it refused nothing and in the error's color while it did. Also its name, its status in a quieter
// color, and its detail quieter still. While another view shows, the head's second part, the rows, their drawing and
// their presses are that view's table's (gui_comms.c)
#ifndef GUI_WINDOW_COMMS_H
#define GUI_WINDOW_COMMS_H
#include "pane.h"

// the sizes in unscaled pixels: the dot's side and the gap after it, and the width of Read Again. Also the gap between
// a row's name, status and detail
#define GUI_COMMS_DOT 7
#define GUI_COMMS_DOT_GAP 6
#define GUI_COMMS_AGAIN 96
#define GUI_COMMS_GAP 10

// the Comms tool's pane table
const GuiPaneTable *gui_comms_pane_table(void);

#endif
