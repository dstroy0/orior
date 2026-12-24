// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_replace.h: one replace of a span of the text of a game, inside the game editor alone (game_editor.h). The caller
// lays its span against the text inside the call that reads the text. The replace then goes to the view
// (game_replace.c). Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_REPLACE_H
#define R2D_GAME_REPLACE_H
#include "game_editor.h"

// `each` run with `context` over the text of the view `key`, which lays `replace`. Then the replace sent to that view
// with the drag `drag` of view.h. 1 where the view took a change
int game_replace_sent(const GameReplaceCfg *args);

#endif
