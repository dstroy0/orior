// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// project_commands.h: the commands that open and make files, folders, projects, repositories and workspaces, and those
// that open a window of its own. The clone of a repository and the picker of the system each run on a thread of its own
// (project_commands.c)
#ifndef CLI_PROJECT_COMMANDS_H
#define CLI_PROJECT_COMMANDS_H
#include "embed_dispatch_layout.h"
#include "view_commands.h"

// What a command asks of the view. That is the box for the address of a far tree, the question of the trust of the
// tree, and the plugins read again
#define CLI_PROJECT_WISH_REMOTE 1u
#define CLI_PROJECT_WISH_TRUST 2u
#define CLI_PROJECT_WISH_PLUGINS 4u

typedef struct CliProjectCfg CliProjectCfg;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_project_commands_command(const CliViewCommandsCfg *args);
// what the commands asked of the view since the last call, CLI_PROJECT_WISH_* together, 0 for nothing
unsigned int cli_project_commands_wish_taken(void);
// The call that wakes the view as a clone or a picker ends. Then each folder of the workspace of this program mounted,
// but the first, which is its tree
void cli_project_commands_begin(void (*woken)(void));
void cli_project_commands_mounted(void);
// The clone or the picker that ended taken at a step of the view. A repository cloned opens in a window of its own, and
// the command of the picker runs on the path chosen. The notice of a repository that a worker made comes here too. 1
// where the view has a result to show. Then 1 while a worker makes a repository
int cli_project_commands_step(void);
int cli_project_commands_waits(void);
// A window of its own on the folder `folder`, EMBED_NULL for none, with the workspace file `workspace` and the file
// `file`, each EMBED_NULL for none. Then one on the far tree at `address`. Each returns 1, or 0 with a notice
int cli_project_commands_window(const CliProjectCfg *args);
int cli_project_commands_remote(const CliProjectCfg *args);
// `path` whole into `path_out`: as it is from a root, else under the top of the tree, and empty with no tree
void cli_project_commands_whole(const CliProjectCfg *args);

struct CliProjectCfg
{
    const char *folder;
    const char *workspace;
    const char *file;
    const char *address;
    const char *path;
    char *path_out;
};

typedef struct
{
    int (*window)(const CliProjectCfg *args);
    int (*remote)(const CliProjectCfg *args);
    void (*whole)(const CliProjectCfg *args);
} CliProjectCommandsNs;
EMBED_TABLE_LAYOUT(CliProjectCommandsNs, window, remote, whole);
EMBED_TABLE_STORAGE CliProjectCommandsNs cli_project_commands EMBED_UNUSED = {
    .window = cli_project_commands_window,
    .remote = cli_project_commands_remote,
    .whole = cli_project_commands_whole,
};

#endif
