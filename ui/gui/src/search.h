// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// search.h: the Search tool's side pane table, Find in Files as the search pane lists it (editor/files.h). Under the
// pane's head is a field for the query, with the case, whole word and regular expression choices at its right. Each
// choice lights in signal while it is on. Under the field is the set of files that the search reads, there while
// Preferences lists a set. A press chooses the next set. Under that is the report: the results and files counted, or
// that the search found none.
//
// Then comes a row for each file with its mark, name, folder and count of lines. Under an open file is a row for each
// line, with the match in signal. The line starts a little before the match.
//
// A press on the field takes the keys, and a press elsewhere or Escape lets them go. A press on a file's row closes or
// opens its lines. A press on a line's row opens the file at the match (search.c).
#ifndef GUI_WINDOW_SEARCH_H
#define GUI_WINDOW_SEARCH_H
#include "pane.h"

// the sizes in unscaled pixels: a choice's padding across, the gap between choices, and the radius of a choice's
// corners. Also the report row, and the text sizes of the choices, the report and a line found. Last, the bytes of a
// line that show before its match, where the match is past the lead
#define GUI_SEARCH_OPTION_PAD 5
#define GUI_SEARCH_OPTION_GAP 2
#define GUI_SEARCH_OPTION_RADIUS 2
#define GUI_SEARCH_REPORT 20
#define GUI_SEARCH_OPTION_SIZE 11u
#define GUI_SEARCH_REPORT_SIZE 12u
#define GUI_SEARCH_HIT_SIZE 12u
#define GUI_SEARCH_LEAD 30ULL
#define GUI_SEARCH_LEAD_PAST 40ULL

// The command of the Search pane that the catalog names `name`: a choice beside the field turns, or the set moves on,
// and the tree is searched again. Returns 1, or 0 where `name` is no command of the pane
int gui_search_command_run(const GuiPaneCfg *args);
// the ID of the command that the pane's choice or set `which` runs, empty where it runs no command
const char *gui_search_command(const GuiPaneCfg *args);

typedef struct
{
    int (*run)(const GuiPaneCfg *args);
    const char *(*command)(const GuiPaneCfg *args);
} GuiSearchCommandNs;
EMBED_TABLE_LAYOUT(GuiSearchCommandNs, run, command);
EMBED_TABLE_STORAGE GuiSearchCommandNs gui_search_command_table EMBED_UNUSED = {
    .run = gui_search_command_run,
    .command = gui_search_command,
};

// the Search tool's pane table
extern const GuiPaneTable gui_search_table;

#endif
