// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy_block.h: the block of a copy, inside the game editor alone (game_copy.h). A block has the lines of an
// instance and of each instance below it. It does not change where the text changes (game_copy_block.c)
#ifndef R2D_GAME_COPY_BLOCK_H
#define R2D_GAME_COPY_BLOCK_H
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/transform.h"

typedef struct GameCopyBlockCfg GameCopyBlockCfg;

// the bytes of the lines of a block, each with its line end
#define GAME_COPY_BYTES (1u << 20u)

// A line of a block: the place of its first byte, and the line of its parent in the block, REDDO2D_NONE for a top.
// `name` is empty for an instance with no name. `frame` is the Transform of a top in the room, and `local` has the
// values of its line
typedef struct
{
    unsigned int at;
    unsigned int up;
    char name[REDDO2D_CHAIN_BYTES];
    Reddo2dTransform frame;
    Reddo2dTransform local;
} GameCopyLine;

// A block: its lines and their count, their text and its bytes. The first line is that of a top, and a parent stands
// before its children
typedef struct
{
    GameCopyLine lines[REDDO2D_INSTANCES];
    unsigned int count;
    char text[GAME_COPY_BYTES];
    unsigned int length;
} GameCopyBlock;

// The tops for the instance `index` of `game` (r2d_game_picks_tops) and each instance below them in the text of the
// view `key` read into `block_out`. 1, or 0 where the lines pass the room of a block or the text has other lines there.
// The block is then empty
int game_copy_block_read(const GameCopyBlockCfg *args);
// A name for each line of `block` into `names_out`, REDDO2D_CHAIN_BYTES each, empty where the line has none. A name
// that no instance of `game` has stays. Another gets the number past the greatest one of its name, after a `_`.
//
// `taken` is a name that the same write gives to an instance of `game`, or NULL. It counts as a name of the game. 1, or
// 0 where a name passes its bound or the pool has no cell
int game_copy_block_named(const GameCopyBlockCfg *args);

struct GameCopyBlockCfg
{
    const Reddo2dGame *game;
    const char *key;
    unsigned int index;
    GameCopyBlock *block_out;
    const GameCopyBlock *block;
    char (*names_out)[REDDO2D_CHAIN_BYTES];
    const char *taken;
};

#endif
