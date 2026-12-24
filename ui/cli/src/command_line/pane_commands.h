// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane_commands.h: the commands of the Commit pane and of the Search pane. A button of a pane takes the name of its
// command here, and the menus, the keys and the door run the same command (pane_commands.c)
#ifndef CLI_PANE_COMMANDS_H
#define CLI_PANE_COMMANDS_H
#include "embed_dispatch_layout.h"
#include "view_commands.h"

typedef struct CliPaneCommandsCfg CliPaneCommandsCfg;

// The command of `args` run where it is one of a pane, as cli_view_commands_command runs it. 1, or 0 where the name is
// no command of a pane
int cli_pane_commands_command(const CliViewCommandsCfg *args);
// The calls of the program that holds the open views. A commit saves each view first with `save_all`, and a roll back
// reads the view of each of its files again with `file_reread`. Both take `context`, and each can be NULL
void cli_pane_commands_views(const CliPaneCommandsCfg *args);
// the name of the command that the tool `which` of the Commit pane runs, empty where the tool runs none
const char *cli_pane_commands_changes(const CliPaneCommandsCfg *args);
// the name of the command that the choice `which` of the Search pane runs, empty where it runs none
const char *cli_pane_commands_search(const CliPaneCommandsCfg *args);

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
} CliPaneCommandsNs;
EMBED_TABLE_LAYOUT(CliPaneCommandsNs, views, changes, search);
EMBED_TABLE_STORAGE CliPaneCommandsNs cli_pane_commands EMBED_UNUSED = {
    .views = cli_pane_commands_views,
    .changes = cli_pane_commands_changes,
    .search = cli_pane_commands_search,
};

#endif
