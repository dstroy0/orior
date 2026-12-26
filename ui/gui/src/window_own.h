// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_own.h: what the other files ask of the main window. window.c holds the window, and each call here works on
// that one. Thus a caller passes no window, and has no pointer that writes to it (window.c)
#ifndef GUI_WINDOW_OWN_H
#define GUI_WINDOW_OWN_H
#include "embed_dispatch_layout.h"
#include "window_internal.h"

// the view on display taken anew, with its text changed where `edited`
void window_own_view_take(const GuiWindowCtx *args);
// the terminal's screens read again
void window_own_terminal_take(const GuiWindowCtx *args);
// the terminal's panel laid out as its tabs are
void window_own_terminal(const GuiWindowCtx *args);
// the command `name` run with its words: 1 where it ran
int window_own_command_run(const GuiWindowCtx *args);
// the file `name` opened, at `place` where the caller gives one
void window_own_file_open(const GuiWindowCtx *args);
// what a row of a pane opens
void window_own_pane_opened(const GuiWindowCtx *args);
// the panes laid out as the CLI has them now
void window_own_panes_follow(void);
// a key and a typed text, each taken as the main window takes its own
void window_own_key(const InputHandlerCfg *args);
void window_own_text(const InputHandlerCfg *args);
// The calls that a pane makes back: each file saved, a file read again, and a command run. No call reads the
// context
void window_own_save_all(void *context);
void window_own_file_reread(void *context, const char *path);
int window_own_pane_command(void *context, const char *name, const char *const *words, unsigned int count);

typedef struct
{
    void (*view_take)(const GuiWindowCtx *args);
    void (*terminal_take)(const GuiWindowCtx *args);
    void (*terminal)(const GuiWindowCtx *args);
    int (*command_run)(const GuiWindowCtx *args);
    void (*file_open)(const GuiWindowCtx *args);
    void (*pane_opened)(const GuiWindowCtx *args);
    void (*panes_follow)(void);
    void (*key)(const InputHandlerCfg *args);
    void (*text)(const InputHandlerCfg *args);
} WindowOwnNs;
EMBED_TABLE_LAYOUT(WindowOwnNs, view_take, terminal_take, terminal, command_run, file_open, pane_opened, panes_follow,
                   key, text);
EMBED_TABLE_STORAGE WindowOwnNs window_own EMBED_UNUSED = {
    .view_take = window_own_view_take,
    .terminal_take = window_own_terminal_take,
    .terminal = window_own_terminal,
    .command_run = window_own_command_run,
    .file_open = window_own_file_open,
    .pane_opened = window_own_pane_opened,
    .panes_follow = window_own_panes_follow,
    .key = window_own_key,
    .text = window_own_text,
};

#endif
