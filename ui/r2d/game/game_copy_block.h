// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy_block.h: the block of a copy, inside the game editor alone (game_copy.h). A block has the lines of an
// instance and of each instance below it. It does not change where the text changes (game_copy_block.c). Each call here
// keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_COPY_BLOCK_H
#define R2D_GAME_COPY_BLOCK_H
#include "game_editor.h"

// A name for each line of `block` into `names_out`, REDDO2D_CHAIN_BYTES each, empty where the line has none. A name
// that no instance of `game` has stays. Another gets the number past the greatest one of its name, after a `_`.
//
// `taken` is a name that the same write gives to an instance of `game`, or NULL. It counts as a name of the game. 1, or
// 0 where a name passes its bound or the pool has no cell
int game_copy_block_named(const GameCopyBlockCfg *args);

#endif
