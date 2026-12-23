// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// consoleview.h: the foot of the views of r2d, inside the game view and the skeleton view alone. A press on a tab of
// the foot shows its panel. The Console has its rows in the foot, the last at the bottom, and Clear at the right of the
// tabs. The Project has its rows there too (projectview.h, consoleview.c)
#ifndef R2D_CONSOLEVIEW_H
#define R2D_CONSOLEVIEW_H
#include "../../../includes/window/work.h"
#include "viewpanels.h"

// What a hit answers in the foot: a tab, with its place added, then Clear, then the rows. They are past each number of
// a view and before R2D_PANEL_SPACES
#define R2D_CONSOLEVIEW_TABS 0x7E000000u
#define R2D_CONSOLEVIEW_CLEAR 0x7E000100u
#define R2D_CONSOLEVIEW_ROWS 0x7E000101u

// The rows of the Project, or Clear and the rows of the Console, drawn in the foot of `laid` where they are on show
void r2d_consoleview_draw(const WorkCfg *args, const R2dViewPanels *laid);
// The number of the tab, of Clear or of a row under the place of the work into `index_out`. 1, or 0 elsewhere
int r2d_consoleview_hit(const WorkCfg *args, const R2dViewPanels *laid);
// the press of the number `index`. 1 where the foot took it, or 0
int r2d_consoleview_pressed(const WorkCfg *args);
// The wheel over the rows of the Project or of the Console moves them. 1, or 0 elsewhere
int r2d_consoleview_wheel(const WorkCfg *args, const R2dViewPanels *laid);

#endif
