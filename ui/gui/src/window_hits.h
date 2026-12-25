// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_hits.h: the calls of window.c that read what the pointer is on, and keep no state. Each call reads the window
// through a const pointer alone. The state machine is in window.c.
#ifndef GUI_WINDOW_HITS_H
#define GUI_WINDOW_HITS_H
#include "window_internal.h"

// the host of the main window's editor: the one that holds no view while the view floats, else the window's
const Work *window_work_read(const GuiWindowCtx *args);

void window_hit_read(const GuiWindowCtx *args);

unsigned int window_pointer_shape(const GuiWindowCtx *args);

#endif
