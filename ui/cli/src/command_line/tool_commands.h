// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tool_commands.h: the commands of the containers, of the profiler, of the quick open and of the tabs of the terminal.
// A few commands of the program itself are with them (tool_commands.c)
#ifndef CLI_TOOL_COMMANDS_H
#define CLI_TOOL_COMMANDS_H
#include "view_commands.h"

// What a command asks of the window. The first asks for the terminal as its tabs now are. The second asks for the
// quick open with as many rows as its box has room for
#define CLI_TOOL_WISH_TERMINAL 1u
#define CLI_TOOL_WISH_QUICK 2u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_tool_commands_command(const CliViewCommandsCfg *args);
// what the commands asked of the window since the last call, CLI_TOOL_WISH_* together, 0 for nothing
unsigned int cli_tool_commands_wish_taken(void);

#endif
