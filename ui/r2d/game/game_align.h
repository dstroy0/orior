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
#include "game_frames.h"
#include "game_nest_line.h"

// The commands of the menu GameObject that place the selected instance, inside the game editor alone
// (game_editor.h). They are those of the Unity editor:
// - `move-to-view` puts the instance at the middle of the Scene.
// - `align-with-view` does this too, and gives the instance the turn of the Scene, which is 0.
// - `align-view-to-selected` puts the middle of the Scene at the instance. The zoom stays, and the text stays.
// - `center-on-children` puts the instance at the mean place of its children. Each child keeps its place in the room.
// - `toggle-active-state` turns the state `active_self` of the instance round.
//
// While the game plays, they change the world and not the text. A play has no `center-on-children` (game_editor.c)

typedef struct GameAlignCfg GameAlignCfg;

struct GameAlignCfg
{
    const Reddo2dRunner *runner;
    const char *key;
    const char *name;
    unsigned int index;
};

// the place of the command `name` among the commands, GAME_ALIGN_COMMANDS where it is none of them
unsigned int game_align_command(const char *name);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_align_named(const GameAlignCfg *args);

// a parent that goes to the middle of its children, with its new Transform in the room and the frames of the instances
typedef struct
{
    const Reddo2dGame *game;
    unsigned int index;
    Reddo2dTransform frame;
    GameFrames frames;
} GameAlignCenter;

// The Transform in the room of the parent `index` at the mean place of its children, into `center`, from the frames
// `frames`. 1, or 0 where it has no child
int game_align_centered(const GameAlignCfg *args, const GameFrames *frames, GameAlignCenter *center);

// The new place of the instance `at` inside its parent. The instance is the parent that moves or one of its children.
// 1, or 0 where a parent with no area gives no way back
int game_align_center_edited(const void *context, unsigned int at, GameNestEdit *edit_out);

#endif
