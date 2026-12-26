// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compare_commands.h: the commands of the two views that compare texts. One sets white space aside in the changes of a
// file. The others settle the conflicts of a merge, and write the result (compare_commands.c)
#ifndef CLI_COMPARE_COMMANDS_H
#define CLI_COMPARE_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_compare_commands_command(const CliViewCommandsCfg *args);
// The step of the window, for the tree at `root`. It takes what git ended for the merge view: the file in conflict that
// the view then shows, or the file that the reader resolved. 1 where the window has a result to show, else 0
int cli_compare_commands_step(const char *root);
// The row at the top of the changes on display, which a command keeps there. The second call gives the row that has
// that line now into `row_out`. It gives 1 once after a command laid the rows again, else 0
void cli_compare_commands_row(unsigned int row);
int cli_compare_commands_row_taken(unsigned int *row_out);
// whether a command laid the rows again and no call took the row
int cli_compare_commands_laid(void);
// The file that a command wrote and staged into `path_out`, of PATH_MAX_LEN bytes. 1 once for each such file, else 0
int cli_compare_commands_resolved_taken(char *path_out);

#endif
