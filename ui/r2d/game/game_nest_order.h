// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_order.h: the lines that a write of a place moves, and where each of them goes (game_nest.c). A top moves
// with each instance below it, and their lines keep their order. Each other line keeps its order too. Each call here
// keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_NEST_ORDER_H
#define R2D_GAME_NEST_ORDER_H
#include "game_editor.h"

// The group of the instances with no parent. Each other group has the place of its parent
#define ORDER_ROOM REDDO2D_INSTANCES

// the group of the parent `parent`
unsigned int game_order_group(unsigned int parent);

#endif
