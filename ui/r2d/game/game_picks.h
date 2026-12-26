// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.h: the selection of more than one instance in the Hierarchy (game_tree.h), as the Unity editor has it. One
// selected instance is the active one, and that is the selected row of the tree. A command that needs one instance
// takes it. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_PICKS_H
#define R2D_GAME_PICKS_H
#include "game_editor.h"
#include "game_hierarchy.h"
#include "game_tree.h"

#define PICKS_COMMANDS 4u

// 1 where the row `read` is in the selection, as `chosen` gives it, with no selected row over it. `top` is the depth of
// the last such row, and a depth past each row for none. The rows below it come next, each of them deeper. Thus a walk
// over the rows needs no memory
int game_picks_top(const R2dGameTreeRow *read, int chosen, unsigned int *top);

// the place of the command `name` among the commands, PICKS_COMMANDS where it is none of them
unsigned int game_picks_command(const char *name);

// the row of the instance `index` among the rows of `tree`, or REDDO2D_NONE
unsigned int game_picks_row(const GameTreeRows *tree, unsigned int index);

// 1 where a row of `tree` is an instance, else 0
int game_picks_instances(const GameTreeRows *tree);

// A mark for each instance of `tree` into `tops_out` of `args`, at a bound of `count`. The mark is 1 where the instance
// is in the selection, 2 where a row of the selection is over it, else 0
void game_picks_marked(const GameTreeRows *tree, const R2dGamePicksCfg *args);

// the count of the selected rows of `tree`, or with `tops` of `args` the count of those with no selected row over them
unsigned int game_picks_count(const GameTreeRows *tree, const R2dGamePicksCfg *args);

// A mark into the `count` bytes of `tops_out` of `args` for each selected instance of `tree` with no selected row over
// it. Where `has` is 0, the instance `index` alone gets the mark, and with `heads` none does
void game_picks_tops(const GameTreeRows *tree, const R2dGamePicksCfg *args, int has);

#endif
