// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_hits.h: the codes of what a pixel of the main window of tab is on, after those of the bars of the library
#ifndef GUI_HITS_H
#define GUI_HITS_H
#include "../../../includes/window/hits.h"

// a tab of the editor and its close button. Then a tool of the side menu, and a row and an action of its pane
#define GUI_HIT_TAB (WINDOW_HIT_PROGRAM + 0u)
#define GUI_HIT_TAB_CLOSE (WINDOW_HIT_PROGRAM + 1u)
#define GUI_HIT_TOOL (WINDOW_HIT_PROGRAM + 2u)
#define GUI_HIT_PANE_ROW (WINDOW_HIT_PROGRAM + 3u)
#define GUI_HIT_PANE_ACTION (WINDOW_HIT_PROGRAM + 4u)
// a row of the completion list, the map, the text of the editor, its gutter, and the wordmark
#define GUI_HIT_SUGGEST_ROW (WINDOW_HIT_PROGRAM + 5u)
#define GUI_HIT_MAP (WINDOW_HIT_PROGRAM + 6u)
#define GUI_HIT_EDITOR (WINDOW_HIT_PROGRAM + 7u)
#define GUI_HIT_GUTTER (WINDOW_HIT_PROGRAM + 8u)
#define GUI_HIT_WORDMARK (WINDOW_HIT_PROGRAM + 9u)
// the box of the hover, the box of the signature, and the rest of the completion list
#define GUI_HIT_HOVER_BOX (WINDOW_HIT_PROGRAM + 10u)
#define GUI_HIT_SIGNATURE_BOX (WINDOW_HIT_PROGRAM + 11u)
#define GUI_HIT_SUGGEST_LIST (WINDOW_HIT_PROGRAM + 12u)
// in the terminal: its pane, a tab, the close button of a tab, New Terminal, Split, and the rest of the panel
#define GUI_HIT_TERMINAL (WINDOW_HIT_PROGRAM + 13u)
#define GUI_HIT_TERMINAL_TAB (WINDOW_HIT_PROGRAM + 14u)
#define GUI_HIT_TERMINAL_TAB_CLOSE (WINDOW_HIT_PROGRAM + 15u)
#define GUI_HIT_TERMINAL_NEW (WINDOW_HIT_PROGRAM + 16u)
#define GUI_HIT_TERMINAL_SPLIT (WINDOW_HIT_PROGRAM + 17u)
#define GUI_HIT_TERMINAL_PANEL (WINDOW_HIT_PROGRAM + 18u)
// a row and an action of the pane at the foot
#define GUI_HIT_FOOT_ROW (WINDOW_HIT_PROGRAM + 19u)
#define GUI_HIT_FOOT_ACTION (WINDOW_HIT_PROGRAM + 20u)
// on the view that is over the editor in its place: a control or a row of it, or none of them
#define GUI_HIT_WORK (WINDOW_HIT_PROGRAM + 21u)
// the preview's rectangle beside the text or over it
#define GUI_HIT_PREVIEW (WINDOW_HIT_PROGRAM + 22u)
// while the quick open is: a row of it, the rest of its box, and anywhere outside the box
#define GUI_HIT_QUICK_ROW (WINDOW_HIT_PROGRAM + 23u)
#define GUI_HIT_QUICK_BOX (WINDOW_HIT_PROGRAM + 24u)
#define GUI_HIT_QUICK_OUTSIDE (WINDOW_HIT_PROGRAM + 25u)
// a crumb of the status bar, its place among the crumbs. Then the control of the change peek over the editor
#define GUI_HIT_STATUS_CRUMB (WINDOW_HIT_PROGRAM + 26u)
#define GUI_HIT_CHANGE_PEEK (WINDOW_HIT_PROGRAM + 27u)
// a sticky row pinned over the editor's top, `row` its line
#define GUI_HIT_STICKY (WINDOW_HIT_PROGRAM + 28u)
// a tool of the bar's, before the controls, `index` its place among them
#define GUI_HIT_BAR_TOOL (WINDOW_HIT_PROGRAM + 29u)
// a row of the Definitions pane at the right, `index` its row. Then an action of its head, `index` which
#define GUI_HIT_DEFINITIONS_ROW (WINDOW_HIT_PROGRAM + 30u)
#define GUI_HIT_DEFINITIONS_ACTION (WINDOW_HIT_PROGRAM + 31u)
// a row of the pane in the side at the right, `index` its row. Then an action of its head, `index` which
#define GUI_HIT_RIGHT_ROW (WINDOW_HIT_PROGRAM + 32u)
#define GUI_HIT_RIGHT_ACTION (WINDOW_HIT_PROGRAM + 33u)
// the label of a group of the tabs, `index` the group's first tab
#define GUI_HIT_TAB_GROUP (WINDOW_HIT_PROGRAM + 34u)
// a button of the reader's toolbar, `index` its item
#define GUI_HIT_READER_TOOL (WINDOW_HIT_PROGRAM + 35u)
// the reference peek over the editor, `level` the part of it and `index` the row of its list
#define GUI_HIT_REFERENCE_PEEK (WINDOW_HIT_PROGRAM + 36u)

#endif
