// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_align.h: the commands of the menu GameObject that place the selected instance, inside the game editor alone
// (game_editor.h). They are those of the Unity editor:
// - `move-to-view` puts the instance at the middle of the Scene.
// - `align-with-view` does this too, and gives the instance the turn of the Scene, which is 0.
// - `align-view-to-selected` puts the middle of the Scene at the instance. The zoom stays, and the text stays.
// - `center-on-children` puts the instance at the mean place of its children. Each child keeps its place in the room.
// - `toggle-active-state` turns the state `active_self` of the instance round.
// Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_ALIGN_H
#define R2D_GAME_ALIGN_H
#include "game_editor.h"

// the place of the command `name` among the commands, GAME_ALIGN_COMMANDS where it is none of them
unsigned int game_align_command(const char *name);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_align_named(const GameAlignCfg *args);

#endif
