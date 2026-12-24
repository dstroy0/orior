// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.h: a new name of an instance, inside the game editor alone (game_editor.h). Each child of the instance
// has that name as its `parent`, and thus the line of each child changes with the line of the instance (game_rename.c)
#ifndef R2D_GAME_RENAME_H
#define R2D_GAME_RENAME_H
#include "../../../includes/reddo/reddo2d/game.h"

typedef struct GameRenameCfg GameRenameCfg;

// The instance `index` of `game` renamed to `name` in the text of the view `key`, as one step of the undo. The answer
// is REDDO2D_READ, and an instance that has that name now keeps the text as it is. With `every`, each selected instance
// (game_picks.h) gets the name. No two names are alike, and thus each other one gets a `_` and a number after it, in
// the order of the lines.
//
// The answer is REDDO2D_TWICE where an instance that keeps its name has the new one. It is REDDO2D_TEXT_LONG where the
// number goes past the bound of a name, and REDDO2D_WORD_COUNT for an empty name. It is REDDO2D_NO_CELL where the pool
// has no cell, and REDDO2D_UNKNOWN where the view does not take the text
unsigned int game_rename_written(const GameRenameCfg *args);

struct GameRenameCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    int every;
};

#endif
