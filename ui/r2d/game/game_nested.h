// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nested.h: the instances with a parent in the game editor, inside the editor alone (game_editor.h). The line of
// an instance has its values inside its parent, and the Scene shows the instance in the room. This module gives the
// Transform of each instance in the room, and takes a Transform of the room back inside a parent (game_nested.c)
#ifndef R2D_GAME_NESTED_H
#define R2D_GAME_NESTED_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/transform.h"

typedef struct GameNestedCfg GameNestedCfg;

// The Transforms and the states of the instances of `game` worked out, after each read of the game. A game of NULL
// leaves none
void game_nested_read(const GameNestedCfg *args);
// The Transform in the room of the instance `index` into `frame_out`. While the game plays, it is that of the last
// frame, between two steps. 1, or 0 where the game has no such instance or the world has it no more
int game_nested_frame(const GameNestedCfg *args);
// The Transform `frame` of the room as the values of the line of the instance `index`, into `local_out`. 1, or 0 where
// the parent of the instance has no area and gives no way back
int game_nested_local(const GameNestedCfg *args);
// The Transform `frame` of the room inside the instance `index` into `local_out`. An index of REDDO2D_NONE is the room.
// 1, or 0 where that instance has no area
int game_nested_inside(const GameNestedCfg *args);
// 1 where the instance `index` and each instance above it are active, else 0
int game_nested_active(const GameNestedCfg *args);

struct GameNestedCfg
{
    const Reddo2dGame *game;
    unsigned int index;
    Reddo2dTransform *frame_out;
    const Reddo2dTransform *frame;
    Reddo2dTransform *local_out;
};

#endif
