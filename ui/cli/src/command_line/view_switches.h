// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_switches.h: the commands that turn one setting of the views on or off, and whether each is on. The settings give
// the state as a program starts, and a command turns it and saves it (view_switches.c)
#ifndef CLI_VIEW_SWITCHES_H
#define CLI_VIEW_SWITCHES_H
#include "view_commands.h"

typedef struct CliViewSwitchesCfg CliViewSwitchesCfg;

// The command of `args` run where it is a switch, as cli_view_commands_command runs it. 1, or 0 where the name is no
// switch
int cli_view_switches_command(const CliViewCommandsCfg *args);
// each switch back to the state that it has with no setting
void cli_view_switches_begin(void);
// the setting `key` with the text `value` taken where it is the setting of a switch. 1, or 0 where it is not
int cli_view_switches_setting(const CliViewSwitchesCfg *args);
// whether the switch of the command `name` is on, into `on_out`. 1, or 0 where the name is no switch
int cli_view_switches_checked(const CliViewSwitchesCfg *args);

struct CliViewSwitchesCfg
{
    const char *name;
    const char *key;
    const char *value;
    int *on_out;
};

typedef struct
{
    int (*setting)(const CliViewSwitchesCfg *args);
    int (*checked)(const CliViewSwitchesCfg *args);
} CliViewSwitchesNs;
EMBED_TABLE_LAYOUT(CliViewSwitchesNs, setting, checked);
EMBED_TABLE_STORAGE CliViewSwitchesNs cli_view_switches EMBED_UNUSED = {
    .setting = cli_view_switches_setting,
    .checked = cli_view_switches_checked,
};

#endif
