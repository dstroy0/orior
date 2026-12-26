// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_hits.h: the calls of window.c that read what the pointer is on, and keep no state. Each call reads the window
// through a const pointer alone. The state machine is in window.c.
#ifndef GUI_WINDOW_HITS_H
#define GUI_WINDOW_HITS_H
#include "window_internal.h"

void window_hit_read(const GuiWindowCtx *args);

unsigned int window_pointer_shape(const GuiWindowCtx *args);

// The press a terminal's part names, its place among the terminal's hits, which go in the order the window's go. It is
// 0 for a press on none of the terminal's parts
unsigned int window_terminal_hit(const GuiWindowCtx *args);

#endif
