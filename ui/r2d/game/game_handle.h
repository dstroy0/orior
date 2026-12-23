// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_handle.h: the handles of the instances on the frame, inside the game editor alone (game_editor.c). A handle
// stands at the place of its instance as the game begins, and the light of its object has a place beside it. A press
// holds a handle, and each move writes the new place of its instance into the text (game_handle.c)
#ifndef R2D_GAME_HANDLE_H
#define R2D_GAME_HANDLE_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameHandleCfg GameHandleCfg;

// The handle `index` of the game of `runner` into `handle_out`, on the frame through the lens `lens`. 1, or 0 where the
// game has no such instance
int game_handle_of(const GameHandleCfg *args);
// The handle nearest to `x`, `y` on the frame inside R2D_GAME_EDITOR_GRIP, or R2D_GAME_EDITOR_NONE. The last of two
// handles at one distance is the answer, as it draws over the first
unsigned int game_handle_nearest(const GameHandleCfg *args);
// the drag of the handle `index` of the game of `runner` begun by a press at `x`, `y`
void game_handle_taken(const GameHandleCfg *args);
// The instance `index` moved with its handle to `x`, `y`, from its place at the press. The first write of a drag
// begins a step of the undo in the view `key`, and each later write goes into that step. 1 where the text changed, and
// 0 where no press holds a handle or the place did not change
int game_handle_moved(const GameHandleCfg *args);
// the drag of the handle ended
void game_handle_released(const GameHandleCfg *args);

struct GameHandleCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int x;
    int y;
    const char *key;
    R2dGameEditorHandle *handle_out;
};

#endif
