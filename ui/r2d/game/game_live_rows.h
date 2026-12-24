// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live_rows.h: the rows of an instance in the Inspector while the game plays, inside the game editor alone
// (game_inspector.c). Each row has the value of the instance in the world. An edit goes to the world, and the text of
// the game does not change (game_live_rows.c). Each call here keeps no state, and the state machine is in
// game_editor.c.
#ifndef R2D_GAME_LIVE_ROWS_H
#define R2D_GAME_LIVE_ROWS_H
#include "game_editor.h"

// the rows before the keys: the object, x and y
#define LIVE_PLACES 3u

// whether the row `row` takes a truth
int game_live_truth(unsigned int row);

// the place of the frame at the share `share` of a step, between the place `before` the step and the place `after` it
embed_i32 game_live_between(embed_i32 share, embed_i32 before, embed_i32 after);

#endif
