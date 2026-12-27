// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_history.h: Git Blame. While it is on, the CLI holds the commit that last changed each line of the file on
// display. A view draws the commit beside its line (line_history.c)
#ifndef CLI_LINE_HISTORY_H
#define CLI_LINE_HISTORY_H
#include "git.h"

// Git Blame turned on, or off where `on` is 0. Off gives the cells of the history back. 1, or 0 where the pool has no
// room for the history
int cli_line_history_set(int on);
// whether Git Blame is on
int cli_line_history_on(void);
// The history follows the file on display. git reads it once for each view that comes on display, and a notice tells
// why it cannot. 1 where the history changed
int cli_line_history_step(void);
// the next step reads the history of the same file again, as after a save
void cli_line_history_stale(void);
// the history of the file on display, or EMBED_NULL where Git Blame is off or git has none
const CliLineHistory *cli_line_history(void);

#endif
