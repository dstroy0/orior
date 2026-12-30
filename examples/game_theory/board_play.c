// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// board_play.c: the moves of Reversi, the three players, and the null of a board
#include "board_play.h"
#include "memoria_operor/memoria_operor.h"

#include "../0_experimental/exact_zeta/zeta_shuffle.h"

#define BOARD_DIRECTIONS 8u

static const int s_directions[BOARD_DIRECTIONS][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
                                                      {0, 1},   {1, -1}, {1, 0},  {1, 1}};
static const char *const s_arms[BOARD_ARMS] = {"random", "greedy", "corner"};

// a square to play on, and the pieces that it turns over
typedef struct
{
    unsigned int square;
    unsigned int turned;
} BoardMove;

const char *board_arm_name(BoardArm arm)
{
    return s_arms[arm];
}

Board board_opening(void)
{
    Board board = {{0u}};
    const unsigned int half = BOARD_SIDE / 2u;
    board.squares[((half - 1u) * BOARD_SIDE) + (half - 1u)] = BOARD_WHITE;
    board.squares[((half - 1u) * BOARD_SIDE) + half] = BOARD_BLACK;
    board.squares[(half * BOARD_SIDE) + (half - 1u)] = BOARD_BLACK;
    board.squares[(half * BOARD_SIDE) + half] = BOARD_WHITE;
    return board;
}

static unsigned char board_other(unsigned char color)
{
    return (color == BOARD_BLACK) ? BOARD_WHITE : BOARD_BLACK;
}

// How many pieces a move turns over, 0 where it is no move. With 1 in `apply` it turns them on the board
static unsigned int board_turned(Board *board, unsigned int square, unsigned char color, int apply)
{
    unsigned int turned = 0u;
    if (board->squares[square] != BOARD_EMPTY)
    {
        return 0u;
    }
    for (unsigned int direction = 0u; direction < BOARD_DIRECTIONS; direction += 1u)
    {
        int row = (int)(square / BOARD_SIDE);
        int column = (int)(square % BOARD_SIDE);
        unsigned int run = 0u;
        unsigned char here = board_other(color);
        while (here == board_other(color))
        {
            row += s_directions[direction][0];
            column += s_directions[direction][1];
            const int on = (row >= 0) && (row < (int)BOARD_SIDE) && (column >= 0) && (column < (int)BOARD_SIDE);
            here = on ? board->squares[(row * (int)BOARD_SIDE) + column] : (unsigned char)BOARD_EMPTY;
            run += (here == board_other(color)) ? 1u : 0u;
        }
        // a run turns over only between two pieces of the player
        run = (here == color) ? run : 0u;
        turned += run;
        for (unsigned int back = 0u; apply && (back < run); back += 1u)
        {
            row -= s_directions[direction][0];
            column -= s_directions[direction][1];
            board->squares[(row * (int)BOARD_SIDE) + column] = color;
        }
    }
    if (apply && (turned != 0u))
    {
        board->squares[square] = color;
    }
    return turned;
}

static unsigned int board_moves(Board *board, unsigned char color, BoardMove moves[BOARD_SQUARES])
{
    unsigned int count = 0u;
    for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
    {
        const unsigned int turned = board_turned(board, square, color, 0);
        moves[count] = (BoardMove){.square = square, .turned = turned};
        count += (turned != 0u) ? 1u : 0u;
    }
    return count;
}

static int board_corner(unsigned int square)
{
    return (square == 0u) || (square == (BOARD_SIDE - 1u)) || (square == (BOARD_SQUARES - BOARD_SIDE)) ||
           (square == (BOARD_SQUARES - 1u));
}

// the square that a player takes, with a draw between the moves that are as good
static unsigned int board_chosen(const BoardMove *moves, unsigned int count, BoardArm arm, ZetaTwister *twister)
{
    unsigned int target = moves[0].turned;
    unsigned int tied = 0u;
    if (arm == BOARD_RANDOM)
    {
        return moves[twister_below(twister, count)].square;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((arm == BOARD_CORNER) && board_corner(moves[at].square))
        {
            return moves[at].square;
        }
        const int better = (arm == BOARD_GREEDY) ? (moves[at].turned > target) : (moves[at].turned < target);
        target = better ? moves[at].turned : target;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        tied += (moves[at].turned == target) ? 1u : 0u;
    }
    unsigned int left = twister_below(twister, tied) + 1u;
    unsigned int at = 0u;
    for (; (left > 0u) && (at < count); at += 1u)
    {
        left -= (moves[at].turned == target) ? 1u : 0u;
    }
    // a side with a move has a tie of one at least, and the walk ends one past its move
    return moves[(at != 0u) ? (at - 1u) : 0u].square;
}

unsigned int board_played(BoardArm black, BoardArm white, unsigned int seed, Board *last)
{
    ZetaTwister twister;
    unsigned int positions = 1u;
    unsigned int passes = 0u;
    unsigned char color = BOARD_BLACK;
    twister_seed(&twister, seed);
    *last = board_opening();
    while (passes < 2u)
    {
        BoardMove moves[BOARD_SQUARES];
        const unsigned int count = board_moves(last, color, moves);
        passes = (count == 0u) ? (passes + 1u) : 0u;
        if (count != 0u)
        {
            const unsigned int square = board_chosen(moves, count, (color == BOARD_BLACK) ? black : white, &twister);
            (void)board_turned(last, square, color, 1);
            positions += 1u;
        }
        color = board_other(color);
    }
    return positions;
}

unsigned int board_count(const Board *board, unsigned char piece)
{
    unsigned int count = 0u;
    for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
    {
        count += (board->squares[square] == piece) ? 1u : 0u;
    }
    return count;
}

Board board_scattered(const Board *board, unsigned int seed)
{
    unsigned char pieces[BOARD_SQUARES];
    unsigned int count = 0u;
    ZetaTwister twister;
    Board out = *board;
    for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
    {
        pieces[count] = board->squares[square];
        count += (board->squares[square] != BOARD_EMPTY) ? 1u : 0u;
    }
    twister_seed(&twister, seed);
    twister_shuffle(&twister, pieces, count);
    count = 0u;
    for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
    {
        if (board->squares[square] != BOARD_EMPTY)
        {
            out.squares[square] = pieces[count];
            count += 1u;
        }
    }
    return out;
}

double board_clumping(const Board *board)
{
    double sum = 0.0;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const unsigned int step = (axis == 0u) ? BOARD_SIDE : 1u;
        unsigned int tried = 0u;
        unsigned int same = 0u;
        for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
        {
            const int inside =
                (axis == 0u) ? (square < (BOARD_SQUARES - BOARD_SIDE)) : ((square % BOARD_SIDE) != (BOARD_SIDE - 1u));
            if (inside && (board->squares[square] != BOARD_EMPTY))
            {
                tried += 1u;
                same += (board->squares[square + step] == board->squares[square]) ? 1u : 0u;
            }
        }
        sum += (tried != 0u) ? ((double)same / (double)tried) : 0.0;
    }
    return sum / 2.0;
}

double board_null(const Board *board, unsigned int draws)
{
    double sum = 0.0;
    for (unsigned int draw = 0u; draw < draws; draw += 1u)
    {
        const Board drawn = board_scattered(board, draw);
        sum += board_clumping(&drawn);
    }
    return sum / (double)draws;
}
