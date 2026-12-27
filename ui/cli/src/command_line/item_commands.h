// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// item_commands.h: the commands that no module of the views has. A command of the command line runs in a tab of the
// terminal. A command of the editor goes to the part of the view that has the keys (item_commands.c)
#ifndef CLI_ITEM_COMMANDS_H
#define CLI_ITEM_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where the menus have it and no module of the views does. 1, or 0 where it is no such
// command
int cli_item_commands_command(const CliViewCommandsCfg *args);
// the command of the editor that the part with the keys takes as a key, or EMBED_NULL where there is none. The next
// call gives EMBED_NULL until such a command runs again
const char *cli_item_commands_key_taken(void);
// whether a command went to a tab of the terminal since the last call
int cli_item_commands_terminal_taken(void);

#endif
