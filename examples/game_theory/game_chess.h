// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_chess.h: chess, the game here that no search can finish.
//
// The rules are whole: castling with its four conditions, en passant, promotion to all four pieces, check,
// mate and stalemate. A generator that misses a move gives a number that looks like a right one.
//
// Fifty moves with no progress, a third repetition and too little material are not here. Each of them makes a long game
// a draw, and this subject keeps a game that did not end as open
#ifndef GAME_CHESS_H
#define GAME_CHESS_H
#include "game_rules.h"

#define CHESS_SIDE 8u
#define CHESS_SQUARES 64u

// a piece on a square, below 0 for the second player
typedef enum
{
    CHESS_EMPTY = 0,
    CHESS_PAWN,
    CHESS_KNIGHT,
    CHESS_BISHOP,
    CHESS_ROOK,
    CHESS_QUEEN,
    CHESS_KING
} ChessPiece;

// the rights to castle: each player on the short side and on the long one
#define CHESS_ONE_SHORT 1u
#define CHESS_ONE_LONG 2u
#define CHESS_TWO_SHORT 4u
#define CHESS_TWO_LONG 8u
#define CHESS_RIGHTS_ALL 15u

extern const Game game_chess;

// eight rows of a board from the top, a capital letter for the first player and "." for an empty square
extern const char *const chess_opening[CHESS_SIDE];
GameState chess_from_rows(const char *const rows[CHESS_SIDE], GameMover side, unsigned int rights);

// The first player has a rook that gives mate on the last row in one move, and the examples share the position
GameState chess_mate_in_one(void);

// the piece on a square, from 0 at a1 along the rows
int chess_piece(const GameState *state, unsigned int square);
void chess_piece_set(GameState *state, unsigned int square, int piece);
GameMover chess_side(const GameState *state);

// 1 where the king of `side` stands on a square that the other player attacks, and 0 where the board has none
int chess_in_check(const GameState *state, GameMover side);

// a move from `from` to `to`, with the piece that a pawn becomes or CHESS_EMPTY
GameMove chess_move(unsigned int from, unsigned int to, ChessPiece promotion);
#define CHESS_FROM(move_) ((unsigned int)(move_)->bytes[0])
#define CHESS_TO(move_) ((unsigned int)(move_)->bytes[1])

// how many lines of `depth` moves a position has, by the rules of `game`
unsigned long long game_lines(const Game *game, const GameState *state, unsigned int depth);

#endif
