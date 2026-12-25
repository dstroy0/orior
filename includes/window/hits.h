// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hits.h: the codes of what a pixel of a window is on, for the bars of the window and for its programs
#ifndef WINDOW_HITS_H
#define WINDOW_HITS_H

// what a pixel of the main window is on, as the window sets it out. A key sent on the name's pane names the wordmark,
// and no view takes it. In the terminal: its pane, a tab, a tab's ×, New Terminal, Split, and the panel on none of
// these. On the status bar: the notice it shows, the Silence beside it, and Do Not Disturb. In the side's pane: a row,
// and an action of the pane's head
#define CLI_HIT_NONE 0u
#define CLI_HIT_MENU_TITLE 1u
#define CLI_HIT_MENU_ROW 2u
#define CLI_HIT_TAB 3u
#define CLI_HIT_TAB_CLOSE 4u
#define CLI_HIT_TOOL 5u
#define CLI_HIT_PANE_ROW 6u
#define CLI_HIT_PANE_ACTION 7u
#define CLI_HIT_SUGGEST_ROW 9u
#define CLI_HIT_MAP 10u
#define CLI_HIT_EDITOR 11u
#define CLI_HIT_GUTTER 12u
#define CLI_HIT_WORDMARK 13u
#define CLI_HIT_HOVER_BOX 14u
#define CLI_HIT_SIGNATURE_BOX 15u
#define CLI_HIT_SUGGEST_LIST 16u
#define CLI_HIT_TERMINAL 17u
#define CLI_HIT_TERMINAL_TAB 18u
#define CLI_HIT_TERMINAL_TAB_CLOSE 19u
#define CLI_HIT_TERMINAL_NEW 20u
#define CLI_HIT_TERMINAL_SPLIT 21u
#define CLI_HIT_TERMINAL_PANEL 22u
#define CLI_HIT_STATUS_NOTICE 23u
#define CLI_HIT_STATUS_SILENCE 24u
#define CLI_HIT_STATUS_FOCUS 25u
#define CLI_HIT_FOOT_ROW 26u
#define CLI_HIT_FOOT_ACTION 27u
// on the view that is over the editor in its place: a control or a row of it, or none of them
#define CLI_HIT_WORK 28u
// the preview's rectangle beside the text or over it
#define CLI_HIT_PREVIEW 29u
// while the quick open is: a row of it, the rest of its box, and anywhere outside the box
#define CLI_HIT_QUICK_ROW 30u
#define CLI_HIT_QUICK_BOX 31u
#define CLI_HIT_QUICK_OUTSIDE 32u
// a crumb of the status bar, its place among the crumbs; and the change peek over the editor, its control
#define CLI_HIT_STATUS_CRUMB 33u
#define CLI_HIT_CHANGE_PEEK 34u
// a sticky row pinned over the editor's top, `row` its line
#define CLI_HIT_STICKY 35u
// a tool of the bar's, before the controls, `index` its place among them
#define CLI_HIT_BAR_TOOL 36u
// a row of the Definitions pane in its column at the right, `index` its row; and an action of its head, `index` which
#define CLI_HIT_DEFINITIONS_ROW 37u
#define CLI_HIT_DEFINITIONS_ACTION 38u
// a row of the pane in the side at the right, `index` its row; and an action of its head, `index` which
#define CLI_HIT_RIGHT_ROW 39u
#define CLI_HIT_RIGHT_ACTION 40u
// the label of a group of the tabs, `index` the group's first tab
#define CLI_HIT_TAB_GROUP 41u
// a button of the reader's toolbar, `index` its item
#define CLI_HIT_READER_TOOL 42u
// the reference peek over the editor, `level` the part of it and `index` the row of its list
#define CLI_HIT_REFERENCE_PEEK 43u

#endif
