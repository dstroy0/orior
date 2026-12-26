// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_place.h: the scale and the turn of an instance in the game editor, inside the editor alone (game_editor.h). The
// light, the shape and the caster of an object have their own places. Those places go to the room through the scale of
// the instance and then through its turn. A drag of the pointer goes the way back (game_place.c). Each call here keeps
// no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_PLACE_H
#define R2D_GAME_PLACE_H
#include "game_editor.h"

// The scale and the turn of an instance in the game editor, inside the editor alone (game_editor.h). The
// light, the shape and the caster of an object have their own places. Those places go to the room through the scale of
// the instance and then through its turn. A drag of the pointer goes the way back (game_editor.c)

typedef struct GamePlaceCfg GamePlaceCfg;

// The matrix of an instance in the room. A place of its own across goes to the room by the numbers 0 and 2,
// and a place down goes by the numbers 1 and 3
typedef struct
{
    double way[4];
} GamePlace;

struct GamePlaceCfg
{
    const Reddo2dTransform *frame;
    GamePlace *place_out;
    const GamePlace *place;
    embed_i32 own_x;
    embed_i32 own_y;
    long long *way_out;
    int x;
    int y;
    int *pixels_out;
};

// the matrix of the Transform `frame` of the room into `place_out`, from its scales, its turn and its skew
void game_place_of(const GamePlaceCfg *args);

// the own place `own_x`, `own_y` in 16.16 as the way from the origin of the instance `place` into `way_out`, in 16.16
void game_place_out(const GamePlaceCfg *args);

// The way `x`, `y` in pixels of the window as the way of the own place of the instance `place` into `pixels_out`. An
// instance with a scale of 0 has no way back, and the way is then 0, 0
void game_place_back(const GamePlaceCfg *args);

#endif
