// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_wakes.h: the time until the next work of the window. The earliest deadline of its parts gives it, and the
// source of the last wait is static state of window_wakes.c
#ifndef GUI_WINDOW_WAKES_H
#define GUI_WINDOW_WAKES_H
#include "window_internal.h"

// The milliseconds until the earliest deadline, 0 where no part has one. A deadline that passed gives 1
unsigned long long window_timeout_ms_called(const GuiWindowInputCfg *args);

#endif
