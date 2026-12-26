// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// history_commands.h: the commands on the past of a file. They compare a file with a commit, with a save of Local
// History or with the clipboard. They also open a file of a commit, and write a save back (history_commands.c)
#ifndef CLI_HISTORY_COMMANDS_H
#define CLI_HISTORY_COMMANDS_H
#include "view_commands.h"

// What the commands ask of the window: to take the view again, or to open the menu of the saves
#define CLI_HISTORY_WISH_SHOWN 1u
#define CLI_HISTORY_WISH_MENU 2u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_history_commands_command(const CliViewCommandsCfg *args);
// The step of the window. It opens a file of a commit as the worker that read it ended. 1 where the window has a result
// to show, else 0. Then 1 while such a read goes on
int cli_history_commands_step(void);
int cli_history_commands_waits(void);
// what the commands asked of the window since the last call, CLI_HISTORY_WISH_* together, 0 for nothing
unsigned int cli_history_commands_wish_taken(void);

#endif
