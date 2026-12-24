// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts.h: the calls of the game editor for texts that keep no state. Each call
// reads its values from its arguments alone. The state machine is in game_editor.c
#ifndef R2D_GAME_TEXTS_H
#define R2D_GAME_TEXTS_H
#include "game_editor.h"

// The serial of the view of each text file of a play. These are each atlas, each map, each tileset of each map, and
// the file of a refusal
typedef struct
{
    unsigned long long atlases[REDDO2D_MAPS];
    unsigned long long maps[REDDO2D_MAPS];
    unsigned long long tilesets[REDDO2D_MAPS][REDDO2D_MAP_TILESETS];
    unsigned long long refused;
} GameTextsSerials;

// The key of the view of the file at the whole path `path` under the top `root` into `key_out`, sized for
// GAME_TEXTS_KEY_BYTES. 1, or 0 where the tree holds no such path or `root` is NULL
int game_texts_key(const GameTextsCfg *args);

// The view of the file at the whole path `path` opened where none is open, and its key into `key_out`, sized for
// GAME_TEXTS_KEY_BYTES. The view on display before the open stays on display. 1, or 0 where the tree holds no such
// path or the window refuses the file
int game_texts_opened(const GameTextsCfg *args);

// The serials of the views of the files of the play `play_read` under the top `root` into `serials`, in the order
// that the play reads them. A kept refusal `refused` gives the serial of the file of the refusal alone
void game_texts_serials(const GameTextsCfg *args, GameTextsSerials *serials);

#endif
