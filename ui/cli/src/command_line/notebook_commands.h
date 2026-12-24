// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_commands.h: the commands of a tab that is a notebook. Open As makes the tab a notebook or text, and opens a
// skeleton or a game in r2d. The others act on the kernel and on the cells (notebook_commands.c)
#ifndef CLI_NOTEBOOK_COMMANDS_H
#define CLI_NOTEBOOK_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_notebook_commands_command(const CliViewCommandsCfg *args);
// whether Open As changed the view on display, once for each command. The window then takes the view again
int cli_notebook_commands_shown_taken(void);
// the width in pixels of the window of tab, which r2d opens at, 0 for none
void cli_notebook_commands_width(unsigned int width);

#endif
