// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.h: a new name of an instance, inside the game editor alone (game_editor.h). Each child of the instance
// has that name as its `parent`, and thus the line of each child changes with the line of the instance (game_rename.c).
// Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_RENAME_H
#define R2D_GAME_RENAME_H
#include "game_editor.h"

// A new name of an instance, inside the game editor alone (game_editor.h). Each child of the instance
// has that name as its `parent`, and thus the line of each child changes with the line of the instance (game_editor.c)

typedef struct GameRenameCfg GameRenameCfg;

struct GameRenameCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    int every;
};

// The number after the new name and a `_` in the name `own`, 0 where it has none. `letters` is the length of the new
// name. A number past `most` does not count
unsigned long long game_rename_number(const char *own, const char *name, embed_word letters, unsigned int most);

#endif
