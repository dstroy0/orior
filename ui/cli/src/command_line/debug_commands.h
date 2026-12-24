// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_commands.h: the commands of the debugger. They start a session, attach to a process or to an address, and run
// the steps and the own commands of the Debug pane (debug_commands.c)
#ifndef CLI_DEBUG_COMMANDS_H
#define CLI_DEBUG_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_debug_commands_command(const CliViewCommandsCfg *args);
// whether a command left the processes of the machine as the rows of a menu to open, once for each command
int cli_debug_commands_menu_taken(void);
// The session of Debug File with Its C followed, in each step of the view. Once it reports its process, a session of C
// attaches to that process. 1 where that session began, else 0
int cli_debug_commands_step(void);

#endif
