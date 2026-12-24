// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// place_commands.h: the commands that act on the file on display and on the place of its cursor. These are Back and
// Forward, the runs of SQL, and the file that the Outline stays on (place_commands.c)
#ifndef CLI_PLACE_COMMANDS_H
#define CLI_PLACE_COMMANDS_H
#include "view_commands.h"

// the places that Back and Forward go to at most. The oldest place goes for a new one past them
#define CLI_PLACES_MAX 32u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_place_commands_command(const CliViewCommandsCfg *args);
// The view calls the first before it opens a file, and the second as that file is on display. They keep the place that
// it leaves and the place that it comes to. The open of Back or of Forward keeps no place
void cli_place_commands_left(void);
void cli_place_commands_came(void);
// the path of the file that the Outline stays on, as the views keep it. It is empty where the Outline has no pin
const char *cli_place_commands_pinned(void);
// the pin gone, as the view of its file closed
void cli_place_commands_pin_ended(void);
// 1 where the pin of the Outline changed since the last call
int cli_place_commands_pin_taken(void);

#endif
