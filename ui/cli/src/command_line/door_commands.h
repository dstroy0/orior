// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// door_commands.h: the commands that act on the window through its door. They are the sessions on other hosts, the door
// macros, and the pointer that a test drives. They are also the raw input of the mouse, a question in the dialog, and
// the telemetry (door_commands.c).
//
// This module reads the words and holds the state. The window does what needs its own places: it puts the inputs of the
// pointer on its queue, and it shows the dialog
#ifndef CLI_DOOR_COMMANDS_H
#define CLI_DOOR_COMMANDS_H
#include "../../../../includes/window/pointer_words.h"
#include "view_commands.h"

// The question of the `ask` command: its title, its body and `count` labels of buttons. `error` is 1 where it tells of
// an error. The texts stay until the command returns
typedef struct
{
    const char *title;
    const char *body;
    const char *const *labels;
    unsigned int count;
    int error;
} CliDoorAsk;

// whether the mouse gives its raw input, and whether the window holds the pointer in its middle
typedef struct
{
    int raw;
    int lock;
} CliDoorInput;

// the state as a window starts: nothing waits, the raw input, the lock and the telemetry are off, and no motion counts
void cli_door_commands_begin(void);
// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module. A command whose answer comes later gives REACH_HOLD into `ran_out` where it came
// through the door
int cli_door_commands_command(const CliViewCommandsCfg *args);
// The command `name` with its `count` `words` comes through the door, and a door macro that records takes it as a step.
// The second call says that the command returned
void cli_door_commands_came(const CliViewCommandsCfg *args);
void cli_door_commands_went(void);
// The answers that wait, each given once it is whole. An answer goes through the door where its command came through
// it, and else it is a notice. 1 where the window steps again at once for an answer
int cli_door_commands_step(void);
// what the last command asked of the pointer, or of the dialog, or EMBED_NULL. The next call gives EMBED_NULL
const PointerDrive *cli_door_commands_pointer_taken(void);
const CliDoorAsk *cli_door_commands_ask_taken(void);
// the raw input and the lock as the last command left them, and a motion of the mouse added to the counts
const CliDoorInput *cli_door_commands_input(void);
void cli_door_commands_moved(int x, int y);
// whether the telemetry lines go to the error stream
int cli_door_commands_telemetry(void);

#endif
