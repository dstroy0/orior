// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.h: the frame of the room in the game editor, inside the editor alone (game_editor.h). The frame is a
// raster apart from the view of the runner. The runner composes only the dirty tiles of its view, and the texts of the
// game are no part of that view. Thus the frame takes the box of those tiles, and the texts go over that box alone
// (game_frame.c). Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_FRAME_H
#define R2D_GAME_FRAME_H
#include "game_editor.h"

// The frame of the room in the game editor, inside the editor alone (game_editor.h). The frame is a
// raster apart from the view of the runner. The runner composes only the dirty tiles of its view, and the texts of the
// game are no part of that view. Thus the frame takes the box of those tiles, and the texts go over that box alone
// (game_editor.c)

typedef struct GameFrameCfg GameFrameCfg;

struct GameFrameCfg
{
    Reddo2dRunner *runner;
    unsigned int shrink;
    const Reddo2dSceneHidden *hidden;
};

// A raster of the frame, and the pixels that its cell has the room for
typedef struct
{
    Raster raster;
    unsigned long long room;
} GameFrameCell;

// the cell of `cell` given back, with no raster left
void game_frame_released(GameFrameCell *cell);

// The raster of `cell` at `width` by `height`, in a cell with the room for `room` pixels at least. 1, or 0 where the
// pool has no cell
int game_frame_sized(GameFrameCell *cell, unsigned int width, unsigned int height, unsigned long long room);

// Each pixel of the cell `mean`, `mean_width` pixels wide, that the box `box` of the raster `frame` covers. It is the
// mean of the `shrink` by `shrink` pixels of its square of `frame`, each channel rounded to the nearest
void game_frame_averaged(const Raster *frame, Color *mean, unsigned int mean_width, CompositorRect box,
                         unsigned int shrink);

#endif
