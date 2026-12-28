// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_checkers.h: checkers, a game with no chance whose last positions a search can finish.
//
// Play is on the dark squares of eight by eight. A man goes one square forward on a diagonal, and takes a piece by a
// jump over it to the empty square past it. A player who can take must take, and a jump that can go on must go on. One
// move is a whole chain of jumps.
//
// A man that comes to the far row becomes a king, and the move ends there. A king goes
// in all four directions. A player with no piece or no move loses.
//
// There is no draw for a repetition or for a game with no progress. A game that does not end in the depth stays open
#ifndef GAME_CHECKERS_H
#define GAME_CHECKERS_H
#include "game_rules.h"

#define CHECKERS_SIDE 8u
#define CHECKERS_SQUARES 64u
#define CHECKERS_MAN 1
#define CHECKERS_KING 2

extern const Game game_checkers;

GameState checkers_opening(void);

// A piece on a row from the back of the first player and a column. `piece` is CHECKERS_MAN or CHECKERS_KING, and below
// 0 for the second player
typedef struct
{
    unsigned int row;
    unsigned int column;
    int piece;
} CheckersPlaced;

// a position of the pieces, with the first player to move
GameState checkers_placed(const CheckersPlaced *pieces, unsigned int count);

// The ending that the examples share: a king and a man against two men
GameState checkers_ending(void);

#endif
