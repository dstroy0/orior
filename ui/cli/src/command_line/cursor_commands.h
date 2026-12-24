// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cursor_commands.h: the commands that move the cursor of the view on display. It goes to a place, to a declaration of
// the breadcrumbs, or to a change of the file. The switch of the breadcrumbs is here too (cursor_commands.c)
#ifndef CLI_CURSOR_COMMANDS_H
#define CLI_CURSOR_COMMANDS_H
#include "view_commands.h"

// What the commands ask of the window. PLACED takes the view again at its cursor, and gives it the keys. CRUMBS reads
// the breadcrumbs again. NEXT and PREVIOUS step the diff view or the merge view that is
// over the editor
#define CLI_CURSOR_WISH_PLACED 1u
#define CLI_CURSOR_WISH_CRUMBS 2u
#define CLI_CURSOR_WISH_NEXT 4u
#define CLI_CURSOR_WISH_PREVIOUS 8u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_cursor_commands_command(const CliViewCommandsCfg *args);
// whether a diff view or a merge view is over the editor, as `on` says. The steps through the changes then go there
void cli_cursor_commands_compares(int on);
// what the commands asked of the window since the last call, CLI_CURSOR_WISH_* together, 0 for nothing
unsigned int cli_cursor_commands_wish_taken(void);

#endif
