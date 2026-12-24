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
#include "../../../../includes/window/window_calls.h"
#include "view_commands.h"

// What the pointer does. MOVE goes to a place, and TO goes to a control by its name. PRESS, RELEASE and CLICK act where
// the pointer is. DRAG holds the left button from there through each place. WHEEL turns the wheel, and OFF gives the
// pointer back or takes the hand away
#define CLI_DOOR_POINTER_MOVE 0u
#define CLI_DOOR_POINTER_TO 1u
#define CLI_DOOR_POINTER_PRESS 2u
#define CLI_DOOR_POINTER_RELEASE 3u
#define CLI_DOOR_POINTER_CLICK 4u
#define CLI_DOOR_POINTER_DRAG 5u
#define CLI_DOOR_POINTER_WHEEL 6u
#define CLI_DOOR_POINTER_OFF 7u

// What the words of the `pointer` command ask. `hand` is the name of the hand, or NULL for the pointer of the window.
// A MOVE has one place and a DRAG has `places` of them. A TO has the type and the name of its control, and a speed in
// pixels a second. `rows` is the notches of the wheel, less than 0 toward the top. The texts stay until the command
// returns
typedef struct
{
    unsigned int verb;
    const char *hand;
    const char *type;
    char name[PATH_MAX_LEN];
    unsigned int speed;
    unsigned int button;
    int rows;
    unsigned int places;
    int x[WINDOW_DRIVEN];
    int y[WINDOW_DRIVEN];
} CliDoorPointer;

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
// what the last command asked of the pointer, or of the dialog, or NULL. The next call gives NULL
const CliDoorPointer *cli_door_commands_pointer_taken(void);
const CliDoorAsk *cli_door_commands_ask_taken(void);
// the raw input and the lock as the last command left them, and a motion of the mouse added to the counts
const CliDoorInput *cli_door_commands_input(void);
void cli_door_commands_moved(int x, int y);
// whether the telemetry lines go to the error stream
int cli_door_commands_telemetry(void);

#endif
