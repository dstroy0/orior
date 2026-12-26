// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_moves.h: the moves of the pointer, the turns of its wheel, and the tip of the button
// under it. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_moves.c)
#ifndef GUI_WINDOW_MOVES_H
#define GUI_WINDOW_MOVES_H
#include "window_internal.h"

void window_wheel(const InputHandlerCfg *args);

void window_move(const InputHandlerCfg *args);

void window_leave(const InputHandlerCfg *args);

#endif
