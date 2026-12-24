// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tab_commands.h: the commands of the tabs, of their groups and of the marked files. They close and show the views of
// the tree, and the window draws the tabs from those views (tab_commands.c)
#ifndef CLI_TAB_COMMANDS_H
#define CLI_TAB_COMMANDS_H
#include "view_commands.h"

// what a command asks of the window: the view now on display drawn, and the rows of its own menu opened at the editor
#define CLI_TAB_WISH_SHOWN 1u
#define CLI_TAB_WISH_MENU 2u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_tab_commands_command(const CliViewCommandsCfg *args);
// what the commands asked of the window since the last call, CLI_TAB_WISH_* together, 0 for nothing
unsigned int cli_tab_commands_wish_taken(void);
// The place of the tab that `key` names, by the key of its view or by the path of its file. It is the count of the tabs
// where none has it. Then whether the tab under `key` has changes not saved, in its text or in its notebook
unsigned int cli_tab_commands_at(const char *key);
int cli_tab_commands_changed(const char *key);
// the tab `at` closed, with its notebook. A tab with changes not saved closes at the second call
void cli_tab_commands_close(unsigned int at);

#endif
