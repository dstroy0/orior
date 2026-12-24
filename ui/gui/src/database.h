// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// database.h: the Database tool's pane table, which is in the panel at the work's foot. Its head is two rows. The first
// is the connection the pane works on, which a press steps on to the next. The second is the bar of tools, each lit
// while it can act (databases/db_pane.h).
//
// Under the head go the rows as the CLI lists them. They are the schema's nodes with their guides and arrows, and the
// connection form's fields, choices, boxes and buttons. While the pane asks, they are the ask's rows (database.c)
#ifndef GUI_WINDOW_DATABASE_H
#define GUI_WINDOW_DATABASE_H
#include "pane.h"

// The sizes in unscaled pixels. They are the gap between a row's parts and a form row's label column. Then a button's
// padding across, the gap between two buttons, and a box's side
#define GUI_DATABASE_GAP 10
#define GUI_DATABASE_LABEL 120
#define GUI_DATABASE_BUTTON_PAD 12
#define GUI_DATABASE_BUTTON_GAP 6
#define GUI_DATABASE_BOX 12

// the Database tool's pane table
const GuiPaneTable *gui_database_pane_table(void);

#endif
