// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_starts.h: what the window reads back from the last session as it starts. The window comes through a const
// pointer, and a call that changes it goes through window_own.h (window_starts.c)
#ifndef GUI_WINDOW_STARTS_H
#define GUI_WINDOW_STARTS_H
#include "window_internal.h"

typedef struct WindowModulesCfg WindowModulesCfg;

// The entries of the folder of the program, the folder of the tree, EMBED_NULL for none, and the call that wakes the
// view
struct WindowModulesCfg
{
    const StateEntries *entries;
    const char *root;
    void (*woken)(void);
};

// Each module of the panes begun, with what it keeps from the last session
void window_modules_begin(const WindowModulesCfg *args);

// What the name does in this session: it is on the first start in it, and goes home on any start after. The session on
// disk is `seconds logon`, and the boot time reads a few seconds either way from one start to the next
void window_wordmark_read(const GuiWindowCtx *args);

// the side_menu's group saved displayed, the tool of that name where its window is the side
void window_group_read(const GuiWindowCtx *args);

#endif
