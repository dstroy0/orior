// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_handle.h: the handles of the instances on the frame, inside the game editor alone (game_editor.c). A handle
// stands at the place of its instance, that of the world while the game plays (game_live.h). The light of its object
// has a place beside it (game_handle.c)
#ifndef R2D_GAME_HANDLE_H
#define R2D_GAME_HANDLE_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameHandleCfg GameHandleCfg;

// The handle `index` of the game of `runner` into `handle_out`, on the frame through the lens `lens`. An instance that
// the world has no more has a hidden handle. 1, or 0 where the game has no such instance
int game_handle_of(const GameHandleCfg *args);
// The handle nearest to `x`, `y` on the frame inside R2D_GAME_EDITOR_GRIP, or R2D_GAME_EDITOR_NONE. The last of two
// handles at one distance is the answer, as it draws over the first
unsigned int game_handle_nearest(const GameHandleCfg *args);

struct GameHandleCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int x;
    int y;
    R2dGameEditorHandle *handle_out;
};

#endif
