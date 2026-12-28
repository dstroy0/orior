// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// board_play.h: a played board of Reversi as points with values. A square is a point, and its piece is its value.
//
// A board has two parts that every other corpus of this work holds together. The rules are public and do not change,
// and the play is a choice. Two players on one set of rules give two corpora that differ in the play alone. Both differ
// from a drawn order of the same pieces by the rules
#ifndef BOARD_PLAY_H
#define BOARD_PLAY_H
#include "platform/platform.h"

#define BOARD_SIDE 8u
#define BOARD_SQUARES 64u

#define BOARD_EMPTY 0u
#define BOARD_BLACK 1u
#define BOARD_WHITE 2u

typedef struct
{
    unsigned char squares[BOARD_SQUARES];
} Board;

// How a player chooses. The first knows the rules and no plan. The second turns over the most pieces, which is weak.
// The third takes a corner, which no one can turn back, and else turns over the fewest
typedef enum
{
    BOARD_RANDOM = 0,
    BOARD_GREEDY,
    BOARD_CORNER,
    BOARD_ARMS
} BoardArm;

const char *board_arm_name(BoardArm arm);

// The four pieces that a game starts from
Board board_opening(void);

// One game to its end, with random.Random(seed) of Python as the dice of both players. The last board goes into
// `last`. The answer is how many positions the game had
unsigned int board_played(BoardArm black, BoardArm white, unsigned int seed, Board *last);

unsigned int board_count(const Board *board, unsigned char piece);

// the same pieces on the same squares, in the order that random.Random(seed).shuffle draws
Board board_scattered(const Board *board, unsigned int seed);

// The share of the pieces whose neighbor one square on has their color, as the mean of both axes. An empty square is no
// piece
double board_clumping(const Board *board);

// the mean of board_clumping over the first `draws` drawn orders of a board
double board_null(const Board *board, unsigned int draws);

#endif
