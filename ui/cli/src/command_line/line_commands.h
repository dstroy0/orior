// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_commands.h: the commands on a line of a file, which are those of the breakpoints and of the bookmarks. The
// window draws the marks of the lines from the lists of the two (line_commands.c)
#ifndef CLI_LINE_COMMANDS_H
#define CLI_LINE_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_line_commands_command(const CliViewCommandsCfg *args);
// 1 once where a command left the rows of its own menu for the window to open at the editor, else 0
int cli_line_commands_menu_taken(void);

#endif
