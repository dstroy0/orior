// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_region.h: the presses in the Scene that select more than one instance (game_picks.h), as in the Unity editor. A
// drag from a place with no handle makes a rectangle, and it selects each instance that it touches. Each call here
// keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_REGION_H
#define R2D_GAME_REGION_H
#include "game_editor.h"

// 1 where the box of four corners `corner` touches the rectangle `box`. Two shapes with no dent are apart only where a
// line along a side of one of them parts them
int game_region_touches(int corner[4][2], const int box[4]);

#endif
