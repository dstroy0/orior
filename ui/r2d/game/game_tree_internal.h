// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree_internal.h: the rows of the Hierarchy for the module of its selection (game_picks.c). Each call stands in
// game_tree.c, and no other module reads this header
#ifndef R2D_GAME_TREE_INTERNAL_H
#define R2D_GAME_TREE_INTERNAL_H
#include "game_tree.h"

// The row `row` of all rows, those of a closed arrow among them, or NULL past the last one. It stays until the next
// read of the tree
R2dGameTreeRow *game_tree_at(unsigned int row);
// the place among all rows of the row `at` of those on show, or REDDO2D_NONE past them
unsigned int game_tree_shown(unsigned int at);
// the place among all rows of the active row
unsigned int game_tree_active(void);
// the row `row` of all rows made the active one. Each `chosen` stays as it is
void game_tree_activated(unsigned int row);
// the arrow of each row over the active one opened
void game_tree_revealed(void);

// The camera of the Scene follows each instance whose byte in `marks` is not 0 (game_camera.c), in place of the last
// ones. `marks` has a byte for each instance of the game. Each read of a text keeps the marks
void game_tree_followed(const unsigned char *marks);
// 1 where the camera follows the instance `index`, or 0
int game_tree_follows(unsigned int index);

#endif
