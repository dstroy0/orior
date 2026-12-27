// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_layout.h: where the parts of the view go. It holds the tools, the dock of each tool, the icons that the strip
// hides, and the order of the status bar's items. The commands strip-icon, tool-dock, status-show, status-move and
// status-reset change them, and the settings keep them. The window reads them and draws (view_layout.c)
#ifndef CLI_VIEW_LAYOUT_H
#define CLI_VIEW_LAYOUT_H
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/window/side_menu.h"
#include "embed_dispatch_layout.h"
#include "view_commands.h"

// the count of the status bar's items
#define CLI_STATUS_ITEMS 9u

// Where the status bar's items go. Each place from the right holds the number of an item. A bit by the item's number
// hides it
typedef struct
{
    unsigned char order[CLI_STATUS_ITEMS];
    unsigned int hidden;
} CliStatusLayout;

// the layout as the bar starts: the items in the order of their numbers, none hidden
#define CLI_STATUS_LAYOUT_FIRST {{0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}, 0u}

typedef struct CliViewLayoutCfg CliViewLayoutCfg;

// The tools of the view, the top group then the foot group, and how many. The window gives them to its side menu
static const Tool cli_view_tools[] = {
    {"explorer", "folder", "tool.explorer", "edit-view", TOOL_TOP, 0, 1},
    {"search", "search", "tool.search", "search", TOOL_TOP, 0, 1},
    {"references", "references", "tool.references", "", TOOL_TOP, 0, 1},
    {"structure", "structure", "tool.structure", "", TOOL_TOP, 0, 1},
    {"commit", "commit", "tool.commit", "commit-view", TOOL_TOP, 0, 1},
    {"review", "review", "tool.review", "", TOOL_TOP, 0, 1},
    {"more", "more", "tool.more-tool-windows", "", TOOL_TOP, 1, 0},
    {"run", "run", "tool.run", "run-view", TOOL_FOOTER, 0, 0},
    {"debug", "debug", "tool.debug", "debug-view", TOOL_FOOTER, 0, 0},
    {"terminal", "terminal", "tool.terminal", "terminal-view", TOOL_FOOTER, 0, 0},
    {"profile", "profile", "tool.profile", "profile-view", TOOL_FOOTER, 0, 0},
    {"containers", "containers", "tool.containers", "containers-view", TOOL_FOOTER, 0, 0},
    {"database", "database", "tool.database", "database-view", TOOL_FOOTER, 0, 0},
    {"comms", "comms", "tool.comms", "comms-view", TOOL_FOOTER, 0, 0},
    {"plugins", "plugins", "tool.plugins", "", TOOL_FOOTER, 0, 0},
    {"problems", "problems", "tool.problems", "", TOOL_FOOTER, 0, 1},
    {"tests", "tests", "tool.tests", "", TOOL_FOOTER, 0, 1},
    {"git", "git", "tool.git", "", TOOL_FOOTER, 0, 1},
    {"runs", "runs", "tool.runs", "", TOOL_FOOTER, 0, 1},
};
static const unsigned int cli_view_tools_count = EMBED_SIZEOF(cli_view_tools) / EMBED_SIZEOF(cli_view_tools[0]);

// a command of this module run as cli_view_commands_command runs one. 1 where `name` is one of them
int cli_view_layout_command(const CliViewCommandsCfg *args);
// each tool in its own dock, and each icon in the strip, as the view starts
void cli_view_layout_begin(void);
// the setting `key` with the value `value` read where it is of a tool's dock or icon: 1, or 0 where it is another key
int cli_view_layout_setting(const CliViewLayoutCfg *args);
// the status bar's layout read back from the settings `entries`
void cli_view_layout_status_read(const CliViewLayoutCfg *args);
// the status bar's layout now
const CliStatusLayout *cli_view_layout_status(void);
// the place of the tool named `name`, cli_view_tools_count where no tool has the name
unsigned int cli_view_layout_tool(const CliViewLayoutCfg *args);
// the dock of the tool `at`, one of TOOL_DOCK_LEFT, TOOL_DOCK_BOTTOM and TOOL_DOCK_RIGHT
unsigned int cli_view_layout_dock(const CliViewLayoutCfg *args);
// the icons that the strip hides, a bit for each by the place of its tool
unsigned int cli_view_layout_hidden(void);

struct CliViewLayoutCfg
{
    const char *key;
    const char *value;
    const StateEntries *entries;
    const char *name;
    unsigned int at;
};

typedef struct
{
    int (*setting)(const CliViewLayoutCfg *args);
    void (*status_read)(const CliViewLayoutCfg *args);
    unsigned int (*tool)(const CliViewLayoutCfg *args);
    unsigned int (*dock)(const CliViewLayoutCfg *args);
} CliViewLayoutNs;
EMBED_TABLE_LAYOUT(CliViewLayoutNs, setting, status_read, tool, dock);
EMBED_TABLE_STORAGE CliViewLayoutNs cli_view_layout EMBED_UNUSED = {
    .setting = cli_view_layout_setting,
    .status_read = cli_view_layout_status_read,
    .tool = cli_view_layout_tool,
    .dock = cli_view_layout_dock,
};

#endif
