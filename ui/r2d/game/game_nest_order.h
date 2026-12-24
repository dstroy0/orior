// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_order.h: the lines that a write of a place moves, and where each of them goes (game_nest.c). A top moves
// with each instance below it, and their lines keep their order. Each other line keeps its order too
#ifndef R2D_GAME_NEST_ORDER_H
#define R2D_GAME_NEST_ORDER_H
#include "game_nest.h"

// The order of a write, by the place of each instance in the text:
// - `top` is 1 for an instance that the write takes, and `below` for each of those and each instance below one.
// - `moves` is 1 for an instance whose line goes to another place.
// - `before` and `after` are the first line that goes before the line of the instance, and after it.
// - `next` is the line that goes after a line that moves, at the same place.
// - `places` is the place of the instance among the instances of the new text.
//
// REDDO2D_NONE is no line
typedef struct
{
    unsigned char top[REDDO2D_INSTANCES];
    unsigned char below[REDDO2D_INSTANCES];
    unsigned char moves[REDDO2D_INSTANCES];
    unsigned int before[REDDO2D_INSTANCES];
    unsigned int after[REDDO2D_INSTANCES];
    unsigned int next[REDDO2D_INSTANCES];
    unsigned int places[REDDO2D_INSTANCES];
} GameNestOrder;

// The tops of the write marked: those of the selection where the instance `index` is part of it, and else that instance
// alone. With `nested`, an instance with no parent is no top. With `heads`, the instance `index` is the new parent: it
// is no top, and neither is a child that it has. The answer is the count of the tops
unsigned int game_nest_marked(const GameNestCfg *args);
// The first child of `parent` from the place `at` on that no top takes with it, REDDO2D_NONE for none. The tops are
// those of the last call of game_nest_marked
unsigned int game_nest_child(const GameNestCfg *args, unsigned int at);
// The order of the write for the marked tops. It is NULL where a top would go below itself, or where no line moves. The
// order stays until the next call
const GameNestOrder *game_nest_ordered(const GameNestCfg *args);

#endif
