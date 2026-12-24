// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest.h: the parent of an instance by hand, inside the game editor alone (game_editor.h). The order of the
// siblings is that of their lines, and a parent stands before its children. Thus a new parent moves the line of the
// instance, with the lines of each instance below it. A new place among the siblings moves them too (game_nest.c)
#ifndef R2D_GAME_NEST_H
#define R2D_GAME_NEST_H
#include "game_editor.h"

typedef struct GameNestCfg GameNestCfg;

// 1 where `name` is a command of a parent or of the siblings, whether it has a use now or not. Else 0
int game_nest_named(const GameNestCfg *args);
// 1 where the command `name` has a use for the instance `index` of `game`. Those of a parent and of the siblings need a
// top with a parent (game_nest_order.h). Make Parent needs another selected instance that can go below that one. Clear
// Default Parent is for the default parent, and Set as Default Parent for each other one
int game_nest_offered(const GameNestCfg *args);
// The command `name` written for the instance `index`, as game_nest_written writes a place
int game_nest_commanded(const GameNestCfg *args);
// The command `name` of the default parent run for the instance `index`. It changes the tree of the editor and writes
// no text. 1, or 0 where `name` is no such command or has no use
int game_nest_adopted(const GameNestCfg *args);
// 1 where the tops for the instance `index` can go below `parent`, before its child `before`, and one of them gets a
// new place. With an `own` past GAME_NEST_OWN_NONE, each of them goes before or after its own siblings, and `parent`
// and `before` have no use
int game_nest_placeable(const GameNestCfg *args);
// The tops for the instance `index` of `game` put at that place in the text of the view `key`, in the order of their
// lines. A parent of REDDO2D_NONE is the room. A `before` of REDDO2D_NONE puts them after each other child.
//
// Each of them stays where it is in the room. A new parent with no area gives no way back, and then the values of the
// line stay. A parent with no name gets one. The new place of the instance `index` among the instances goes into
// `index_out`. 1 where the view took the text, as one step of the undo
int game_nest_written(const GameNestCfg *args);

// The drag `drag` of a row of the Hierarchy (game_editor.h) as an instance, a parent and a child before it, into
// `nest`. For a selected row, the instance of `nest` stays the active one. 1, or 0 where the row is not that of an
// instance or `nest` has no game
int game_nest_rowed(GameNestCfg *nest, const R2dGameNestCfg *drag);

// where each top goes: to the place of `parent` and `before`, before its own siblings, or after them
#define GAME_NEST_OWN_NONE 0u
#define GAME_NEST_OWN_FIRST 1u
#define GAME_NEST_OWN_LAST 2u

struct GameNestCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int parent;
    unsigned int before;
    unsigned int own;
    unsigned int nested;
    unsigned int heads;
    unsigned int *index_out;
};

#endif
