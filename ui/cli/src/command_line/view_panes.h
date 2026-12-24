// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_panes.h: which tool's pane shows in each part of the view, and which tool or part is in a window of its own. The
// commands pane-open, pane-show, float, solo and the views of the tools change them. The window reads them and draws
// (view_panes.c)
#ifndef CLI_VIEW_PANES_H
#define CLI_VIEW_PANES_H
#include "../../../../includes/window/side_menu.h"
#include "embed_dispatch_layout.h"
#include "view_commands.h"

// what the window beside the main one holds: a tool or nothing, the view over the editor, or the preview
#define CLI_VIEW_FLOATED_TOOL 0u
#define CLI_VIEW_FLOATED_WORK 1u
#define CLI_VIEW_FLOATED_PREVIEW 2u

// The state of the panes:
//
// - `sides`: the tool of each part. The side menu of the window draws with it.
// - `floated`: the tool in the window beside the main one, SIDE_MENU_NONE for none
// - `part`: one of CLI_VIEW_FLOATED_*
// - `solo`: the part that takes the whole inside, one of FRAME_SOLO_*
// - `minimized`: how many times a command asked for the main window to minimize
// - `displays`: how many times a command asked for the main window on the next display
// - `closes`: how many times a command asked for the main window to close
// - `definitions`: whether the column of the definitions shows
typedef struct
{
    SidePanes sides;
    int floated;
    unsigned int part;
    int solo;
    unsigned int minimized;
    unsigned int displays;
    unsigned int closes;
    int definitions;
} CliViewPanes;

typedef struct CliViewPanesCfg CliViewPanesCfg;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_view_panes_command(const CliViewCommandsCfg *args);
// no pane on display, none in a window of its own, and no part alone, as the view starts
void cli_view_panes_begin(void);
// the state now
const CliViewPanes *cli_view_panes(void);
// The tools of the parts, for the side menu that draws with them. The rest of the pointer on an icon shows and hides a
// pane through it
SidePanes *cli_view_panes_sides(void);
// whether the pane of the tool `at` shows in the main window
int cli_view_panes_shown(const CliViewPanesCfg *args);
// the pane of the tool `at` shown in the part where the tool docks, or away where it shows
void cli_view_panes_turn(const CliViewPanesCfg *args);
// the pane of the tool `name` shown at the foot where it is not there
void cli_view_panes_footed(const char *name);
// the tool `at` in a window of its own, or none where `at` is cli_view_tools_count
void cli_view_panes_float(const CliViewPanesCfg *args);
// each pane moved to the part where its tool docks now. A pane that shows still shows there
void cli_view_panes_docked(void);
// the part `part` in a window of its own, or none where it is CLI_VIEW_FLOATED_TOOL
void cli_view_panes_part(const CliViewPanesCfg *args);

struct CliViewPanesCfg
{
    unsigned int at;
    unsigned int part;
    unsigned long long now_ms;
};

typedef struct
{
    int (*shown)(const CliViewPanesCfg *args);
    void (*turn)(const CliViewPanesCfg *args);
    void (*float_tool)(const CliViewPanesCfg *args);
    void (*part)(const CliViewPanesCfg *args);
} CliViewPanesNs;
EMBED_TABLE_LAYOUT(CliViewPanesNs, shown, turn, float_tool, part);
EMBED_TABLE_STORAGE CliViewPanesNs cli_view_panes_table EMBED_UNUSED = {
    .shown = cli_view_panes_shown,
    .turn = cli_view_panes_turn,
    .float_tool = cli_view_panes_float,
    .part = cli_view_panes_part,
};

#endif
