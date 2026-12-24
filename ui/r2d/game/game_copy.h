// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy.h: Cut, Copy, Paste, Duplicate and Delete of an instance, inside the game editor alone (game_editor.h). An
// instance goes with each instance below it, as a GameObject does in the Unity editor.
//
// Copy keeps the lines of those instances. A paste and a duplicate put them after the last instance of the file, and
// thus they are the last children of their parent. Each command that writes text is one step of the undo (game_copy.c)
#ifndef R2D_GAME_COPY_H
#define R2D_GAME_COPY_H
#include "game_editor.h"

typedef struct GameCopyCfg GameCopyCfg;

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_copy_named(const GameCopyCfg *args);
// 1 where the command `name` has a use for `game` and its active instance `index`, REDDO2D_NONE for none. A paste
// needs a copy, and a paste as a child needs a selection too. 0 where `game` is NULL.
//
// Each command but the pastes takes each top of the selection (r2d_game_picks_tops)
int game_copy_offered(const GameCopyCfg *args);
// The command Copy run for those tops. It writes no text. 1, or 0 where `name` is another command, or where
// the lines pass the room of the clipboard
int game_copy_kept(const GameCopyCfg *args);
// The command `name` written into the text of the view `key`. The kind of the active row after it goes into `kind_out`,
// and its index into `index_out`. The selection is then each top of a paste or of a duplicate. 1 where the view took
// the text
int game_copy_written(const GameCopyCfg *args);

struct GameCopyCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int *kind_out;
    unsigned int *index_out;
};

#endif
