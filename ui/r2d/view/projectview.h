// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// projectview.h: the Project of r2d at the foot, inside the views alone (consoleview.c). It shows the folders and the
// files of the tree through the explorer of tabvla (ui/gui/src/explorer.h). A press on a folder opens or closes it, and
// a press on a file selects it. A double press opens the file (projectview.c)
#ifndef R2D_PROJECTVIEW_H
#define R2D_PROJECTVIEW_H
#include "../../../includes/window/work.h"

// What a hit answers on a row of the Project, with its place added. The rows are past Clear and the rows of the
// Console, and before R2D_PANEL_SPACES (viewpanels.h)
#define R2D_PROJECTVIEW_ROWS 0x7E010000u

// The tree `root` listed, with each folder over the file at `text` open. The file is the selected row
void r2d_projectview_begun(const WorkCfg *args);
// the rows drawn in `rect`
void r2d_projectview_draw(const WorkCfg *args);
// the number of the row under the place of the work in `rect` into `index_out`. 1, or 0 for no row
int r2d_projectview_hit(const WorkCfg *args);
// the press of the number `index`, with its count of presses in `clicks`
void r2d_projectview_pressed(const WorkCfg *args);
// the wheel moves the rows in `rect`, from the first row to the last
void r2d_projectview_wheel(const WorkCfg *args);
// each listing given back
void r2d_projectview_ended(void);

#endif
