// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_align.h: the commands of the menu GameObject that place the selected instance, inside the game editor alone
// (game_editor.h). They are those of the Unity editor:
// - `move-to-view` puts the instance at the middle of the Scene.
// - `align-with-view` does this too, and gives the instance the turn of the Scene, which is 0.
// - `align-view-to-selected` puts the middle of the Scene at the instance. The zoom stays, and the text stays.
// - `center-on-children` puts the instance at the mean place of its children. Each child keeps its place in the room.
// - `toggle-active-state` turns the state `active_self` of the instance round.
//
// While the game plays, they change the world and not the text. A play has no `center-on-children` (game_align.c)
#ifndef R2D_GAME_ALIGN_H
#define R2D_GAME_ALIGN_H
#include "../../../includes/reddo/reddo2d/runner.h"

typedef struct GameAlignCfg GameAlignCfg;

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_align_named(const GameAlignCfg *args);
// 1 where the command `name` has a use for the instance `index` of the game of `runner`. A runner of NULL has none
int game_align_offered(const GameAlignCfg *args);
// The command `name` run for the instance `index`, in the text of the view `key`. 1 where the text, the world or the
// camera changed
int game_align_commanded(const GameAlignCfg *args);

struct GameAlignCfg
{
    const Reddo2dRunner *runner;
    const char *key;
    const char *name;
    unsigned int index;
};

#endif
