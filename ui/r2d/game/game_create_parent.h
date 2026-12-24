// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create_parent.h: Create Empty Parent of the menu GameObject (game_create.h). A new object with nothing on it
// gets an instance, and the tops of the selection (r2d_game_picks_tops) go below it. The new instance stands at the
// mean of their places, below the parent that they had. Each of them stays where it is in the room
#ifndef R2D_GAME_CREATE_PARENT_H
#define R2D_GAME_CREATE_PARENT_H
#include "game_editor.h"

typedef struct GameCreateParentCfg GameCreateParentCfg;

// 1 where the tops for the instance `index` of `game` have one parent, or none of them has one. Else 0
int game_create_parent_offered(const GameCreateParentCfg *args);
// The new parent written into the text of the view `key`, with the name `object` for its object. The place of its
// instance among the instances goes into `index_out`. 1 where the view took the text, as one step of the undo
int game_create_parent_written(const GameCreateParentCfg *args);

struct GameCreateParentCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *object;
    unsigned int index;
    unsigned int *index_out;
};

#endif
