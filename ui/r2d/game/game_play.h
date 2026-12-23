// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_play.h: the play of the game editor, inside the editor alone (game_editor.h). It has the Play, the Pause and
// the Step of the Unity editor. While the game plays, its world takes the steps that its clock owes, and its sounds
// play. The view gives it the keys (../view/gameview_play.h). A pause stops the clock and the sounds, and a step then
// moves the world by one step. Mute Audio of the Unity editor gives silence through each play (game_play.c)
#ifndef R2D_GAME_PLAY_H
#define R2D_GAME_PLAY_H
#include "../../../includes/reddo/reddo2d/runner.h"

typedef struct GamePlayCfg GamePlayCfg;

// The 2D profiler opened where `on` is 1, and else closed. The open starts a play where the game does not play. The
// close ends the play that the open started, and no other
void game_play_profiled(const GamePlayCfg *args);
// 1 where the game plays and can owe a step: no pause is on, or the world owes a step. Else 0
int game_play_moving(const GamePlayCfg *args);
// The count of the steps that the world of `runner` owes now. The time of a pause owes no step
unsigned int game_play_due(const GamePlayCfg *args);
// 1 where a play started or ended since the last call, and the world must begin again. Else 0
int game_play_again(const GamePlayCfg *args);
// the state of the sounds of a play now, as audio.h names the states: a pause comes before Mute Audio
unsigned int game_play_sound(const GamePlayCfg *args);

struct GamePlayCfg
{
    Reddo2dRunner *runner;
    int on;
};

#endif
