// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated_input.h: the size, the close and the inputs of the floated window. The state is in window_floated.c. A
// call that changes the main window goes through window_own.h, and none here writes to it (window_floated_input.c)
#ifndef GUI_WINDOW_FLOATED_INPUT_H
#define GUI_WINDOW_FLOATED_INPUT_H
#include "window_internal.h"

// the client of the floated window at its new size, with the frame and the raster made again
void window_floated_resize(const GuiWindowWidthCfg *args);
// the floated tool, view or preview put back in the main window
void window_floated_close(void);
// The input `input` of the floated tool, or of the floated view or preview. A press on the close mark is the floated
// window's own, whatever floats in it
void window_floated_input(const GuiWindowCtx *args);

#endif
