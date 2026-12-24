// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_commands.h: the commands that change what a view of the tree shows. The menus, the keys and the door all run
// them here. Each command leaves what it changed in this module's state, and the window reads that state and draws it.
// The state holds the question for the words that a command needs, the setting saved last, and the view over the editor
// (view_commands.c)
#ifndef CLI_VIEW_COMMANDS_H
#define CLI_VIEW_COMMANDS_H
#include "../../../../includes/command_line/commands.h"
#include "embed_dispatch_layout.h"

// the views that a command opens over the editor: none, a file's changes, a merge's conflicts, and a review
#define CLI_VIEW_OVER_NONE 0u
#define CLI_VIEW_OVER_CHANGES 1u
#define CLI_VIEW_OVER_CONFLICTS 2u
#define CLI_VIEW_OVER_REVIEW 3u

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
// where the command refused. 1 where `name` is a command of this module
int cli_view_commands_command(const CliViewCommandsCfg *args);
// whether a person chose the command that runs next, as `on` says. Such a command asks for the words that it needs
void cli_view_commands_person(const CliViewCommandsCfg *args);
// The question for the words of the command `name`, with `given` as the words that it has, NULL for none. 1 where a
// person chose the command. Else a notice names the words, and the call gives 0
int cli_view_commands_ask(const CliViewCommandsCfg *args);
// the question that no view shows yet, or NULL where there is none. The next call gives NULL until a command asks again
const CliViewQuestion *cli_view_commands_question_taken(void);
// the question asked last. Its command runs with the words typed
const CliViewQuestion *cli_view_commands_question(void);
// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL. A notice says where it fails
void cli_view_commands_setting_save(const CliViewCommandsCfg *args);
// The setting saved last, its key into `key_out` and its value into `value_out`. The first has room for NAME_MAX_LEN
// and the second for PATH_MAX_LEN. 1, or 0 where no setting is new since the last call
int cli_view_commands_setting_taken(const CliViewCommandsCfg *args);
// the view that a command opened over the editor, CLI_VIEW_OVER_NONE where none did since the last call
unsigned int cli_view_commands_over_taken(void);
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
    const char *key;
    const char *value;
    char *key_out;
    char *value_out;
};

typedef struct
{
    int (*command)(const CliViewCommandsCfg *args);
    void (*person)(const CliViewCommandsCfg *args);
    int (*ask)(const CliViewCommandsCfg *args);
    void (*setting_save)(const CliViewCommandsCfg *args);
    int (*setting_taken)(const CliViewCommandsCfg *args);
    int (*switched)(const CliViewCommandsCfg *args);
} CliViewCommandsNs;
EMBED_TABLE_LAYOUT(CliViewCommandsNs, command, person, ask, setting_save, setting_taken, switched);
EMBED_TABLE_STORAGE CliViewCommandsNs cli_view_commands EMBED_UNUSED = {
    .command = cli_view_commands_command,
    .person = cli_view_commands_person,
    .ask = cli_view_commands_ask,
    .setting_save = cli_view_commands_setting_save,
    .setting_taken = cli_view_commands_setting_taken,
    .switched = cli_view_commands_switched,
};

#endif
