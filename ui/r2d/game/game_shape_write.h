// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape_write.h: the lines of a shape that the game editor writes into the view: a point moved, a point
// added and a point taken out. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_SHAPE_WRITE_H
#define R2D_GAME_SHAPE_WRITE_H
#include "game_editor.h"
#include "game_shape.h"

// The place `place_x`, `place_y` in whole pixels of the game, moved by `x`, `y` pixels of the frame through the lens
// `lens`. The new place goes over the third and the fourth word of the line `line` at `at` of the view `key`, with
// the drag `drag` of view.h. 1 where the view took a change
int game_shape_placed(const GameShapeCfg *args);

// A new line after the line `line` at `at` of the view `key`, with the first two words of that line. Its place is
// `place_x`, `place_y` moved by `x`, `y` pixels of the frame through the lens `lens`. 1 where the view took it
int game_shape_added(const GameShapeCfg *args);

// the line `line` at `at` taken out of the view `key`, with one end of a line. 1 where the view took it
int game_shape_cut(const GameShapeCfg *args);

#endif
