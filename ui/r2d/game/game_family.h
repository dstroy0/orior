// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_family.h: one change of the lines of some instances, inside the game editor alone (game_editor.h). They are an
// instance and its children, or those with a mark. The view takes all of the lines as one step of the undo
// (game_family.c). Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_FAMILY_H
#define R2D_GAME_FAMILY_H
#include "game_editor.h"
#include "game_nest_line.h"

// One change of the lines of some instances, inside the game editor alone (game_editor.h). They are an
// instance and its children, or those with a mark. The view takes all of the lines as one step of the undo
// (game_editor.c)

typedef struct GameFamilyCfg GameFamilyCfg;

// The changes of the line of the instance `at` into `edit_out`, which comes with none. 1, or 0 where they do not go,
// and then no line changes
typedef int (*GameFamilyEdit)(const void *context, unsigned int at, GameNestEdit *edit_out);

struct GameFamilyCfg
{
    const Reddo2dGame *game;
    const char *key;
    unsigned int index;
    GameFamilyEdit edited;
    const void *context;
    const unsigned char *marks;
    unsigned int drag;
};

// The lines of the instance `index` of `game` and of each of its children written with the changes that `edited` gives,
// in the text of the view `key`. With `marks`, the lines are those of each instance whose byte there is not 0. `drag`
// is the drag of view.h that the write is part of.
//
// The answer is REDDO2D_READ, or REDDO2D_NO_CELL with no room for the lines. It is
// REDDO2D_UNKNOWN where the text stays, as for lines that do not change
unsigned int game_family_written(const GameFamilyCfg *args);

#endif
