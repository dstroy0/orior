// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts.h: the calls of the game editor for texts that keep no state. Each call
// reads its values from its arguments alone. The state machine is in game_editor.c
#ifndef R2D_GAME_TEXTS_H
#define R2D_GAME_TEXTS_H
#include "game_editor.h"

// The texts of the files of a game that the game editor gives to its play, inside the editor alone
// (game_editor.h). A file with an open view reads from the text of the view, and any other file reads from its disk.
// The editor keeps the serial of the view of each file that the play read. A change of one of them reads the game
// again (game_editor.c)

typedef struct GameTextsCfg GameTextsCfg;

// the bytes of the key of a view: the head of a key and a path from the top of the tree
#define GAME_TEXTS_KEY_BYTES (PATH_MAX_LEN + 16u)

// the rows and the columns of a view that the editor opens, before the window gives it the size of its pane
#define GAME_TEXTS_VIEW_ROWS 48u
#define GAME_TEXTS_VIEW_COLUMNS 160u

struct GameTextsCfg
{
    const char *key;
    const char *path;
    const char *root;
    const char *refused;
    const Reddo2dPlay *play_read;
    char *key_out;
};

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
