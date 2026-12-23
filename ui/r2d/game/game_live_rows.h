// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live_rows.h: the rows of an instance in the Inspector while the game plays, inside the game editor alone
// (game_inspector.c). Each row has the value of the instance in the world. An edit goes to the world, and the text of
// the game does not change (game_live_rows.c)
#ifndef R2D_GAME_LIVE_ROWS_H
#define R2D_GAME_LIVE_ROWS_H
#include "game_editor.h"

typedef struct GameLiveRowsCfg GameLiveRowsCfg;

// 1 where the row `row` of the placement `index` has a value of the world, else 0. The game must play, and the row of
// the object has no such value
int game_live_rows_lives(const GameLiveRowsCfg *args);
// The value of that row put over the value of its line in `row_out`. A row of an instance that the world has no more is
// empty, and it takes no edit
void game_live_rows_shown(const GameLiveRowsCfg *args);
// The `field_length` bytes at `field` put into the world as the value of that row. The answer is REDDO2D_READ, or the
// reason why the value does not go in
unsigned int game_live_rows_entered(const GameLiveRowsCfg *args);

struct GameLiveRowsCfg
{
    unsigned int index;
    unsigned int row;
    R2dGameEditorRow *row_out;
    const char *field;
    unsigned int field_length;
};

#endif
