// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create.h: the commands of the menus GameObject and Component, inside the game editor alone (game_editor.h). The
// names and the defaults are those of the Unity editor. Each command writes its statements into the text of the view,
// and one undo takes them back (game_create.c)
#ifndef R2D_GAME_CREATE_H
#define R2D_GAME_CREATE_H
#include "game_editor.h"

typedef struct GameCreateCfg GameCreateCfg;

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_create_named(const GameCreateCfg *args);
// 1 where the command `name` has a use for `game` and its selected instance `selected`. A command of the menu
// Component adds to the object of that instance. 0 where `game` is NULL
int game_create_offered(const GameCreateCfg *args);
// The command `name` written into the text of the view `key`. A new instance goes to `place_x`, `place_y`, in whole
// pixels of the room. Below the default parent `adopter` it has the same place in the room. An `adopter` of
// REDDO2D_NONE is no default parent.
//
// The kind of the row of the Hierarchy that the command makes goes into `kind_out`, and its index into `index_out`. The
// kind is R2D_GAME_EDITOR_NONE where the selection stays. 1 where the view took the text
int game_create_written(const GameCreateCfg *args);

struct GameCreateCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int selected;
    unsigned int adopter;
    long long place_x;
    long long place_y;
    unsigned int *kind_out;
    unsigned int *index_out;
};

#endif
