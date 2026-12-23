// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.h: the frame of the room in the game editor, inside the editor alone (game_editor.h). The frame is a
// raster apart from the view of the runner. The runner composes only the dirty tiles of its view, and the texts of the
// game are no part of that view. Thus the frame takes the box of those tiles, and the texts go over that box alone
// (game_frame.c)
#ifndef R2D_GAME_FRAME_H
#define R2D_GAME_FRAME_H
#include "../../../includes/reddo/reddo2d/runner.h"

typedef struct GameFrameCfg GameFrameCfg;

// The world of `runner` drawn into its view. The box of the tiles that it made then goes into the frame, with the texts
// of the game over it. A view of another size takes a new cell for the frame where its cell has no room for it. Each
// `shrink` by `shrink` pixels of the view then give one pixel of the frame. The view of an editor draws without what
// `hidden` hides, NULL for nothing. 1, or 0 where the pool has no cell
int game_frame_drawn(const GameFrameCfg *args);
// the cell of the frame given back, with no frame left
void game_frame_cleared(const GameFrameCfg *args);

struct GameFrameCfg
{
    Reddo2dRunner *runner;
    unsigned int shrink;
    const Reddo2dSceneHidden *hidden;
};

#endif
