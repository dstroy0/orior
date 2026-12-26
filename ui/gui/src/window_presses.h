// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_presses.h: a press of each button on the window's parts, and its release. The window comes through a const
// pointer, and a call that changes it goes through window_own.h (window_presses.c)
#ifndef GUI_WINDOW_PRESSES_H
#define GUI_WINDOW_PRESSES_H
#include "window_internal.h"

void window_press(const InputHandlerCfg *args);

void window_release(const InputHandlerCfg *args);

#endif
