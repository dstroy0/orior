// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_play.h: the play of the game, inside the game editor alone
#ifndef R2D_GAME_PLAY_H
#define R2D_GAME_PLAY_H
#include "game_editor.h"

// The play of the game editor, inside the editor alone (game_editor.h). It has the Play, the Pause and
// the Step of the Unity editor. While the game plays, its world takes the steps that its clock owes, and its sounds
// play. The view gives it the keys (../view/gameview_play.h). A pause stops the clock and the sounds, and a step then
// moves the world by one step. Mute Audio of the Unity editor gives silence through each play (game_editor.c)

typedef struct GamePlayCfg GamePlayCfg;

struct GamePlayCfg
{
    Reddo2dRunner *runner;
    int on;
};

#endif
