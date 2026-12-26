// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_replace.h: one replace of a span of the text of a game, inside the game editor alone (game_editor.h). The caller
// lays its span against the text inside the call that reads the text. The replace then goes to the view
// (game_replace.c). Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_REPLACE_H
#define R2D_GAME_REPLACE_H
#include "game_editor.h"

// One replace of a span of the text of a game, inside the game editor alone (game_editor.h). The caller
// lays its span against the text inside the call that reads the text. The replace then goes to the view
// (game_editor.c)

typedef struct GameReplaceCfg GameReplaceCfg;

// The span that a text replaces, in lines from 0 and UTF-16 units. First the text that goes in and its bytes. Last,
// whether the caller laid the span
typedef struct
{
    const char *put;
    unsigned long long length;
    unsigned long long from_line;
    unsigned long long from_column;
    unsigned long long to_line;
    unsigned long long to_column;
    int ready;
} GameReplace;

struct GameReplaceCfg
{
    const char *key;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
    const GameReplace *replace;
    unsigned int drag;
};

// `each` run with `context` over the text of the view `key`, which lays `replace`. Then the replace sent to that view
// with the drag `drag` of view.h. 1 where the view took a change
int game_replace_sent(const GameReplaceCfg *args);

#endif
