// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_commands.h: the commands on the path of a file or the id of a commit, those of the explorer, and those of the
// Comms pane. What they put on the clipboard goes there from here (file_commands.c)
#ifndef CLI_FILE_COMMANDS_H
#define CLI_FILE_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_file_commands_command(const CliViewCommandsCfg *args);
// no path cut or copied and no file selected for a compare, as the view starts
void cli_file_commands_begin(void);

#endif
