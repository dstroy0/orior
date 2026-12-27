// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_commands.h: the commands that change what a view of the tree shows. The menus, the keys and the door all run
// them here. Each command leaves what it changed in this module's state, and the window reads that state and draws it.
// The state holds the question for the words that a command needs, and the view over the editor. It also holds what a
// command asks of the zoom and the panes (view_commands.c)
#ifndef CLI_VIEW_COMMANDS_H
#define CLI_VIEW_COMMANDS_H
#include "../../../../includes/program/command_line/commands.h"
#include "embed_dispatch_layout.h"

// the views that a command opens over the editor: none, a file's changes, a merge's conflicts, a review and
// the form of the print
#define CLI_VIEW_OVER_NONE 0u
#define CLI_VIEW_OVER_CHANGES 1u
#define CLI_VIEW_OVER_CONFLICTS 2u
#define CLI_VIEW_OVER_REVIEW 3u
#define CLI_VIEW_OVER_PRINT 4u

// what a command asks of the zoom: nothing, a step in, a step out, or its default
#define CLI_VIEW_ZOOM_NONE 0u
#define CLI_VIEW_ZOOM_IN 1u
#define CLI_VIEW_ZOOM_OUT 2u
#define CLI_VIEW_ZOOM_RESET 3u

// What a command asks of the pane of a tool. NONE asks nothing. SHOWN shows the pane, and reads its rows again where it
// shows already. KEYS shows it and gives it the keys. SIDE turns the side pane, with the tool for a side that had none
#define CLI_VIEW_PANE_NONE 0u
#define CLI_VIEW_PANE_SHOWN 1u
#define CLI_VIEW_PANE_KEYS 2u
#define CLI_VIEW_PANE_SIDE 3u

// What a command asks of the view: one of CLI_VIEW_ZOOM_*, and one of CLI_VIEW_PANE_* with the place of its tool.
// `preferences` is 1 where Preferences opens or closes, and `layout` is 1 where the frame lays itself out again
typedef struct
{
    unsigned int zoom;
    unsigned int pane;
    unsigned int tool;
    int preferences;
    int layout;
} CliViewWish;

typedef struct CliViewCommandsCfg CliViewCommandsCfg;

// The question for the words of a command: the command, and the words that it has already. Then the label that names
// the words that it needs, and an example of them
typedef struct
{
    char command[LABEL_MAX_LEN];
    char given[NAME_MAX_LEN];
    char label[ERR_MSG_MAX_LEN];
    char hint[ERR_MSG_MAX_LEN];
} CliViewQuestion;

// The command `name` with its `count` `words` run for the tree at `root` at the time `now_ms`. `ran_out` takes 1, or 0
// where the command refused. 1 where `name` is a command of this module. `item` is the row of the menus that asks,
// EMBED_NULL where the command comes by its name alone. `console` is 1 where that row runs in the console
int cli_view_commands_command(const CliViewCommandsCfg *args);
// whether a person chose the command that runs next, as `on` says. Such a command asks for the words that it needs
void cli_view_commands_person(const CliViewCommandsCfg *args);
// The question for the words of the command `name`, with `given` as the words that it has, EMBED_NULL for none. 1 where
// a person chose the command. Else a notice names the words, and the call gives 0
int cli_view_commands_ask(const CliViewCommandsCfg *args);
// The end of a review that a command asked for, opened over the editor or told in a notice. 1 where one ended for the
// tree at `root`, and the window then takes what the command gives
int cli_view_commands_step(const CliViewCommandsCfg *args);
// the question that no view shows yet, or EMBED_NULL where there is none. The next call gives EMBED_NULL until a
// command asks again
const CliViewQuestion *cli_view_commands_question_taken(void);
// the question asked last. Its command runs with the words typed
const CliViewQuestion *cli_view_commands_question(void);
// the view that a command opened over the editor, CLI_VIEW_OVER_NONE where none did since the last call
unsigned int cli_view_commands_over_taken(void);
// the view over the editor that a command of another module opened, one of CLI_VIEW_OVER_*
void cli_view_commands_over_set(unsigned int over);
// what a command asked of the zoom and the panes, with nothing in it where none did since the last call
CliViewWish cli_view_commands_wish_taken(void);
// whether the system asks for less motion, as `on` says
void cli_view_commands_motion_still(const CliViewCommandsCfg *args);
// what a switch that is `on` becomes by the first of its `count` `words`: on, off, or the other state with no word
int cli_view_commands_switched(const CliViewCommandsCfg *args);

struct CliViewCommandsCfg
{
    const char *name;
    const char *const *words;
    unsigned int count;
    const char *root;
    unsigned long long now_ms;
    int *ran_out;
    int on;
    const char *given;
    const CommandLineItem *item;
    int console;
};

typedef struct
{
    int (*command)(const CliViewCommandsCfg *args);
    void (*person)(const CliViewCommandsCfg *args);
    int (*ask)(const CliViewCommandsCfg *args);
    void (*motion_still)(const CliViewCommandsCfg *args);
    int (*switched)(const CliViewCommandsCfg *args);
    int (*step)(const CliViewCommandsCfg *args);
} CliViewCommandsNs;
EMBED_TABLE_LAYOUT(CliViewCommandsNs, command, person, ask, motion_still, switched, step);
EMBED_TABLE_STORAGE CliViewCommandsNs cli_view_commands EMBED_UNUSED = {
    .command = cli_view_commands_command,
    .person = cli_view_commands_person,
    .ask = cli_view_commands_ask,
    .motion_still = cli_view_commands_motion_still,
    .switched = cli_view_commands_switched,
    .step = cli_view_commands_step,
};

#endif
