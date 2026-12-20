// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts.h: the texts of the files of a game that the game editor gives to its play, inside the editor alone
// (game_editor.h). A file with an open view reads from the text of the view, and any other file reads from its disk.
// The editor keeps the serial of the view of each file that the play read. A change of one of them reads the game
// again (game_texts.c)
#ifndef CLI_GAME_TEXTS_H
#define CLI_GAME_TEXTS_H
#include "../../../../includes/reddo/reddo2d/play.h"

typedef struct GameTextsCfg GameTextsCfg;

// the bytes of the key of a view: the head of a key and a path from the top of the tree
#define GAME_TEXTS_KEY_BYTES (PATH_MAX_LEN + 16u)

// the rows and the columns of a view that the editor opens, before the window gives it the size of its pane
#define GAME_TEXTS_VIEW_ROWS 48u
#define GAME_TEXTS_VIEW_COLUMNS 160u

// The top of the tree found from the view `key` of the game and the whole path `path` of the game. The serials kept
// before go. Where the key does not end the path, no file reads from a view
void game_texts_begun(const GameTextsCfg *args);
// The text of the view of the file at the whole path `path` given to `each` with `context`, as Reddo2dOpenTexts gives
// it. The answer is 1, or 0 where no view of the file is open
int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context);
// The serial of the view of each text file that `play_read` read kept. Where `path` is not NULL, the play refused the
// file at `path`. Then the call keeps that path and the serial of its view alone
void game_texts_kept(const GameTextsCfg *args);
// 1 where the view of a file of the kept read is open with another serial, or closed since. Else 0. The call reads the
// files of `play_read`, or the file of the kept refusal
int game_texts_changed(const GameTextsCfg *args);
// The key of the view of the file at the whole path `path` into `key_out`, sized for GAME_TEXTS_KEY_BYTES. 1, or 0
// where the tree holds no such path
int game_texts_key(const GameTextsCfg *args);
// The view of the file at the whole path `path` opened where none is open, and its key into `key_out`, sized for
// GAME_TEXTS_KEY_BYTES. The view on display before the open stays on display. 1, or 0 where the tree holds no such
// path or the window refuses the file
int game_texts_opened(const GameTextsCfg *args);

struct GameTextsCfg
{
    const char *key;
    const char *path;
    const Reddo2dPlay *play_read;
    char *key_out;
};

#endif
