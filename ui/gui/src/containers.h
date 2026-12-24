// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers.h: the Containers tool's pane table, a foot table: the Containers pane in the panel at the work's foot.
// Every word and count of it is the Containers pane module's (deploy/containers_pane.h).
//
// Its head holds the status line, in the first mark's color where it reports a failure. A Read Again button follows it
// at the right while no read runs.
//
// Its rows are the containers or the pods. A row shows the name, then the image or the containers, and the status at
// the right. A row that does not run shows quieter. The menu of a row acts on its container or pod (gui_containers.c)
#ifndef GUI_WINDOW_CONTAINERS_H
#define GUI_WINDOW_CONTAINERS_H
#include "pane.h"

// the head's action: Read Again
#define GUI_CONTAINERS_READ 1u

// The sizes in unscaled pixels: the Read Again button across, and the gap before a row's second text. Then the text
// sizes of the status line and of a row
#define GUI_CONTAINERS_READ_WIDTH 88
#define GUI_CONTAINERS_GAP 12
#define GUI_CONTAINERS_STATUS_SIZE 12u
#define GUI_CONTAINERS_ROW_SIZE 12u

// the Containers tool's pane table
const GuiPaneTable *gui_containers_pane_table(void);

#endif
