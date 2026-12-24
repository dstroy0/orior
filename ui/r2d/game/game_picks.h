// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.h: the selection of more than one instance in the Hierarchy (game_tree.h), as the Unity editor has it. One
// selected instance is the active one, and that is the selected row of the tree. A command that needs one instance
// takes it. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_PICKS_H
#define R2D_GAME_PICKS_H
#include "game_editor.h"

#define PICKS_COMMANDS 4u

// 1 where the row `read` is in the selection, as `chosen` gives it, with no selected row over it. `top` is the depth of
// the last such row, and a depth past each row for none. The rows below it come next, each of them deeper. Thus a walk
// over the rows needs no memory
int game_picks_top(const R2dGameTreeRow *read, int chosen, unsigned int *top);

// the place of the command `name` among the commands, PICKS_COMMANDS where it is none of them
unsigned int game_picks_command(const char *name);

#endif
