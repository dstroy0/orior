// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frames.h: the Transform and the active flag of each instance, inside the game editor alone (game_editor.h).
// While the game plays, the world gives them. Else the last read of the game gives them (game_frames.c). Each call here
// keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_FRAMES_H
#define R2D_GAME_FRAMES_H
#include "game_editor.h"

// The frames of the instances. First come the game of the last read, EMBED_NULL for none, with the Transform of each
// instance in the room and 1 for an active one. Then comes the world of the game that plays, EMBED_NULL where no game
// plays. Next comes the row in it of each placement, at a bound of `rows`. Last comes the share of the way from the
// last step to the next
typedef struct
{
    const Reddo2dGame *game;
    const Reddo2dTransform *frame;
    const unsigned char *active;
    const Reddo2dWorld *world;
    const unsigned int *row;
    unsigned int rows;
    embed_i32 share;
} GameFrames;

// The Transform at the row `row` of the world `world` into `frame_out`, at the share `share` of the step
void game_frames_live(const Reddo2dWorld *world, unsigned int row, embed_i32 share, Reddo2dTransform *frame_out);

// The Transform of the instance `index` in the room into `frame_out`. 1 where the instance has one, else 0
int game_frames_frame(const GameFrames *frames, unsigned int index, Reddo2dTransform *frame_out);

// 1 where the instance `index` is active, else 0
int game_frames_active(const GameFrames *frames, unsigned int index);

// The Transform `frame` in the room into `local_out`, inside the instance `index`. The room stays where the game has no
// instance `index`. 1 where the Transform has a value, else 0
int game_frames_inside(const GameFrames *frames, unsigned int index, const Reddo2dTransform *frame,
                       Reddo2dTransform *local_out);

// The Transform `frame` in the room into `local_out`, inside the parent of the instance `index`. 1 where the Transform
// has a value, else 0
int game_frames_local(const GameFrames *frames, unsigned int index, const Reddo2dTransform *frame,
                      Reddo2dTransform *local_out);

#endif
