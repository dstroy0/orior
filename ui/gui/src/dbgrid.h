// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dbgrid.h: a statement's result over the editor, as the Database tool's grid holds it (databases/db_grid.h). A bar at
// the top holds the grid's title and its sentence. Under it go the columns' labels, then a row a row of the result. A
// column starts where the grid places it in characters, and a number goes at its column's right. A null is quiet, and
// a failure is in the error's color. The arrows scroll the rows, and Left, Right, Home and End move the columns
// (dbgrid.c)
#ifndef GUI_WINDOW_DBGRID_H
#define GUI_WINDOW_DBGRID_H
#include "../../../includes/window/work.h"

// The sizes in unscaled pixels: the bar's height, a row's height and the padding at the left. Then the text sizes of
// the bar and of a row
#define GUI_DBGRID_BAR 30
#define GUI_DBGRID_ROW 22
#define GUI_DBGRID_PAD 8
#define GUI_DBGRID_BAR_SIZE 12u
#define GUI_DBGRID_SIZE 13u

// the grid's table of the work's views
const WorkTable *gui_dbgrid_work_table(void);

#endif
