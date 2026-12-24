// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane_commands.h: the commands of the Commit, Search, Git, Problems, Plugins and Testing panes, and the update of the
// snapshots of a build. A button of a pane takes the name of its command here. The menus, the keys and the door run
// the same command (pane_commands.c)
#ifndef CLI_PANE_COMMANDS_H
#define CLI_PANE_COMMANDS_H
#include "embed_dispatch_layout.h"
#include "view_commands.h"

// What a button of the Plugins pane is: the choice of a panel, a tab of the panel or an action of the panel. The word
// of its command is its number from 0
#define CLI_PANE_PANELS_VIEW 0u
#define CLI_PANE_PANELS_TAB 1u
#define CLI_PANE_PANELS_ACTION 2u

typedef struct CliPaneCommandsCfg CliPaneCommandsCfg;

// The command of `args` run where it is one of a pane, as cli_view_commands_command runs it. 1, or 0 where the name is
// no command of a pane
int cli_pane_commands_command(const CliViewCommandsCfg *args);
// The calls of the program that holds the open views. A commit and a run of the tests save each view first with
// `save_all`. A roll back reads the view of each of its files again with `file_reread`. Both take `context`, and each
// can be NULL
void cli_pane_commands_views(const CliPaneCommandsCfg *args);
// each changed view saved by the call of the program that holds the views, before a command that reads the files
void cli_pane_commands_save(void);
// the name of the command that the tool `which` of the Commit pane runs, empty where the tool runs none
const char *cli_pane_commands_changes(const CliPaneCommandsCfg *args);
// the name of the command that the choice `which` of the Search pane runs, empty where it runs none
const char *cli_pane_commands_search(const CliPaneCommandsCfg *args);
// the name of the command that the choice `which` of the Git pane runs, empty where it runs none
const char *cli_pane_commands_git(const CliPaneCommandsCfg *args);
// the name of the command that a button of the Plugins pane runs, with `which` as one of CLI_PANE_PANELS_*
const char *cli_pane_commands_panels(const CliPaneCommandsCfg *args);
// the name of the command that the action `which` of the Testing pane runs, empty where it runs none
const char *cli_pane_commands_tests(const CliPaneCommandsCfg *args);

struct CliPaneCommandsCfg
{
    unsigned int which;
    void (*save_all)(void *context);
    void (*file_reread)(void *context, const char *path);
    void *context;
};

typedef struct
{
    void (*views)(const CliPaneCommandsCfg *args);
    const char *(*changes)(const CliPaneCommandsCfg *args);
    const char *(*search)(const CliPaneCommandsCfg *args);
    const char *(*git)(const CliPaneCommandsCfg *args);
    const char *(*panels)(const CliPaneCommandsCfg *args);
    const char *(*tests)(const CliPaneCommandsCfg *args);
} CliPaneCommandsNs;
EMBED_TABLE_LAYOUT(CliPaneCommandsNs, views, changes, search, git, panels, tests);
EMBED_TABLE_STORAGE CliPaneCommandsNs cli_pane_commands EMBED_UNUSED = {
    .views = cli_pane_commands_views,
    .changes = cli_pane_commands_changes,
    .search = cli_pane_commands_search,
    .git = cli_pane_commands_git,
    .panels = cli_pane_commands_panels,
    .tests = cli_pane_commands_tests,
};

#endif
