// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_commands.h: a command that the window runs, by its name, for a pane or from the command line, and the pointer
// that one drives. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_commands.c)
#ifndef GUI_WINDOW_COMMANDS_H
#define GUI_WINDOW_COMMANDS_H
#include "window_internal.h"

// The command `name` run by the CLI with its `count` `words`, whoever asked for it. The window then draws what the
// command left. The catalog's `item` comes where a person chose a row or pressed the keys of one, and EMBED_NULL where
// the command comes by its name alone. 1, or 0 where the CLI refused it or has no such command
int window_command_run(const GuiWindowCtx *args);

// A command the command line asks for, through the interface or as the window started. A path's file opens, or a
// command of the menus, the window's or the view's runs. Returns 1, 0 where its part refused it, and REACH_NONE
// where it is none of them
int window_command_named(const char *command, const char *const *words, unsigned int count);

// a command of the command line run, with each notice that it posts shown at once as its answer
int window_command_asked(const char *command, const char *const *words, unsigned int count);

// the command `name` of the menus run for a pane with its `count` `words`: 1 where it ran
int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count);

// The tool `at` of the bar pressed. It runs the command of its name, and Notifications presses the notice on display
void window_bar_tool_pressed(const GuiWindowCtx *args);

#endif
