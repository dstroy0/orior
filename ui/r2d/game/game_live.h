// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live.h: the instances of a game that plays, inside the game editor alone (game_editor.h). While the game plays,
// a placement of the game has the values of its instance in the world. The handles, the tools, the bodies and the
// Inspector read them here. A write then changes the world alone, and the end of the play takes it back, as in the
// Unity editor (game_live.c)
#ifndef R2D_GAME_LIVE_H
#define R2D_GAME_LIVE_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameLiveCfg GameLiveCfg;

// the game of `runner` read as the editor begins it, NULL where no game runs
void game_live_begun(const GameLiveCfg *args);
// the rows of the instances read again at their next use, as a step or a draw needs it
void game_live_owed(const GameLiveCfg *args);
// 1 where the game plays, and each write goes to its world. Else 0
int game_live_plays(const GameLiveCfg *args);
// The row of the world that has the instance of the placement `index`, REDDO2D_NONE where the world has it no more
unsigned int game_live_row(const GameLiveCfg *args);
// The placement `index` into `placement_out`. While the game plays, its place, its scales, its turn and its other
// values are those of its instance. They are inside its parent, as those of the line are. 1, or 0 where the game has
// no such placement or the world has its instance no more
int game_live_placement(const GameLiveCfg *args);
// The Transform in the room of the instance of the placement `index` into `frame_out`, while the game plays. Its place
// is that of the last frame, between two steps. 1, or 0 where the world has the instance no more
int game_live_frame(const GameLiveCfg *args);
// 1 where the world has the instance of the placement `index`, and it and each instance above it are active, else 0
int game_live_active(const GameLiveCfg *args);
// the lens of the view of the game at the last frame, between two steps, into `lens_out`
void game_live_lens(const GameLiveCfg *args);
// The value `value` put into the variable `variable` (reddo2d.h) of the instance of the placement `index`. 1, or 0
// where the game does not play, the instance is no more or the value does not fit
int game_live_written(const GameLiveCfg *args);

struct GameLiveCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    Reddo2dPlacement *placement_out;
    Reddo2dTransform *frame_out;
    GameLens *lens_out;
    unsigned int variable;
    double value;
};

#endif
