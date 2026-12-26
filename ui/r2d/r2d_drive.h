// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_drive.h: the inputs that the door gives r2d, from its commands `r2d-pointer` and `r2d-input` (r2d_drive.c)
#ifndef R2D_DRIVE_H
#define R2D_DRIVE_H
#include "../../includes/window/input_event.h"
#include "r2d.h"

// the commands of the menu Window that give r2d its inputs
#define R2D_COMMAND_POINTER "r2d-pointer"
#define R2D_COMMAND_INPUT "r2d-input"

// The command `text` run with its words where it is one of the two, and its inputs put on the queue. 1 where it ran, 0
// where r2d refuses its words, and REACH_NONE where `text` is another command
int r2d_drive_run(const R2dCfg *args);
// The next input of the queue into `input`: 1, or 0 with none left. The inputs of the pointer go before those of the
// keys. The name and the text of an input last until the next call
int r2d_drive_next(Input *input);

#endif
