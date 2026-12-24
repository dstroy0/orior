// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// split_commands.h: the split of the editor into two halves, and the commands that open it, turn it and close it. The
// module holds how the halves lie and which of them has the keys. The window reads that and draws (split_commands.c)
#ifndef CLI_SPLIT_COMMANDS_H
#define CLI_SPLIT_COMMANDS_H
#include "view_commands.h"

// The split: how its halves lie, one of FRAME_SPLIT_*, and whether the editor with the keys is in the second half
typedef struct
{
    int mode;
    int second;
} CliSplit;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_split_commands_command(const CliViewCommandsCfg *args);
// no split, as the view starts
void cli_split_commands_begin(void);
// the split now
const CliSplit *cli_split_commands(void);
// The split made to follow the views of its two halves. A view beside the one on display opens the split to the right,
// unless it is open already. Where the two views traded places, the keys go to the other half. No view beside shuts the
// split. 1 where the split or its views changed since the last call
int cli_split_commands_step(void);
// The keys go to the other half of an open split. Two views trade places. One view in both halves stays, and only the
// half with the keys changes
void cli_split_commands_move(void);
// whether a command opened a file since the last call, which is now the view on display
int cli_split_commands_shown_taken(void);

#endif
