// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live.h: the instances of a game that plays, inside the game editor alone
#ifndef R2D_GAME_LIVE_H
#define R2D_GAME_LIVE_H
#include "game_editor.h"

// The instances of a game that plays, inside the game editor alone (game_editor.h). While the game plays,
// a placement of the game has the values of its instance in the world. The handles, the tools, the bodies and the
// Inspector read them here. A write then changes the world alone, and the end of the play takes it back, as in the
// Unity editor (game_editor.c)

typedef struct GameLiveCfg GameLiveCfg;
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
