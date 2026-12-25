// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_calls.h: the part of command_line.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef COMMAND_LINE_CALLS_H
#define COMMAND_LINE_CALLS_H
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CommandLineInputCfg CommandLineInputCfg;
typedef struct CommandLineNamedCfg CommandLineNamedCfg;
typedef struct CommandLineCfg CommandLineCfg;
typedef struct CommandLineLaunchOutCfg CommandLineLaunchOutCfg;

// the max words that a command the window runs gets, and the bytes they take
#define LAUNCH_ARGS 256u
#define LAUNCH_TEXT (1u << 16u)

// What the command line's words come to: the code to exit with, or, where `window`, the window to open. That is the
// tree to open it on, where the words named one, or the tree on another machine, as the link reads its address. Also
// the command of its menus to run once it is up, with its words. With no command, the window opens and runs none
typedef struct
{
    int window;
    int code;
    char root[PATH_MAX_LEN];
    int has_root;
    char menu[NAME_MAX_LEN];
    char command[NAME_MAX_LEN];
    unsigned int args;
    unsigned int arg_at[LAUNCH_ARGS];
    char text[LAUNCH_TEXT];
    unsigned int used;
} Outcome;

// the words given on the command line, `count` of them, run, into `outcome`. A command runs here, with the code to exit
// with, or the window opens for one that acts there
void command_line_run(const CommandLineInputCfg *args);
// the words that name a launch's command, as the command line takes them, written into `out`
void command_line_launch_words(const CommandLineLaunchOutCfg *args);
// the word `at` of a launch's command
const char *command_line_launch_arg(const CommandLineCfg *args);
// the tree that a command works on, into `root`, sized for PATH_MAX_LEN: 1, or 0 with why given. That is the folder
// that `named` names, else the one above which the code finds the tree's marker. It becomes the tree whose tools come
// first
int command_line_tree(const CommandLineNamedCfg *args);
// the console let go where this process is the only one on it (windows_container.c, posix_container.c). That is the
// console that Windows opens for a console program started from outside a terminal. A process started from a terminal
// keeps the terminal's console, and elsewhere the call does nothing
void console_let_go(void);

struct CommandLineInputCfg
{
    const char *const *supplied;
    unsigned int count;
    Outcome *outcome;
};

struct CommandLineNamedCfg
{
    const char *named;
    char *root;
    VerbaLinea *err_msg;
};

struct CommandLineCfg
{
    const Outcome *launch;
    unsigned int at;
};

struct CommandLineLaunchOutCfg
{
    const Outcome *launch;
    VerbaLinea *out;
};

#endif
