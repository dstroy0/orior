// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugin_panels.h: the Plugins tool's pane table, which is in the panel at the work's foot. Its head is a row of
// choices, one for each panel that a script plugin shows, by its title, with the panel on display lit.
//
// Under the choices, the panel on display has a row of its tabs, with the chosen tab lit, and a row of its actions.
// Then a row for each of its rows. An item's row has its dot, in the error's color where it failed and in signal where
// it did not. Also its name, its status in a quieter color, and its detail quieter still.
//
// A field's row has its label and a box of its text after it, a star for each character where it is secret. A press
// on a row, a tab or an action sends its command to the plugin. A press on a field gives it the keys (scripts.h,
// gui_plugin_panels.c)
#ifndef GUI_WINDOW_PLUGIN_PANELS_H
#define GUI_WINDOW_PLUGIN_PANELS_H
#include "pane.h"

// The first action of the panels' choices, of the tabs and of the actions. Each kind takes the actions from its first,
// one for each panel, tab or action
#define GUI_PLUGIN_PANELS_CHOOSE 1u
#define GUI_PLUGIN_PANELS_TAB 32u
#define GUI_PLUGIN_PANELS_ACTION 48u

// the sizes in unscaled pixels: the dot's side and the gap after it, and the gap between a row's name, status and
// detail
#define GUI_PLUGIN_PANELS_DOT 7
#define GUI_PLUGIN_PANELS_DOT_GAP 6
#define GUI_PLUGIN_PANELS_GAP 10

// the width in unscaled pixels of a field's label, the field's box after it
#define GUI_PLUGIN_PANELS_LABEL 160

// the Plugins tool's pane table
const GuiPaneTable *gui_plugin_panels_pane_table(void);

#endif
