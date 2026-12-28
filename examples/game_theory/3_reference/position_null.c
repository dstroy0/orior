// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-3-002
//
// The null of a board, and the control that says what a departure from it follows.
//
//   Usage:  examples/game_theory/build_game_theory.sh position_null [games]
//
// The null of this work on a grid keeps the count of each color and the squares with a piece. It draws which color goes
// where. It is the arrangement of the most entropy for those counts. A departure from it is arrangement, and cannot be
// the counts.
//
// The departure does not say which part of the game made it. A board has two parts, and the measurement has their sum:
// the rules, and the play. Only a control that takes one away and keeps the other can tell, and a board gives one for
// free.
//
// The control is a game on the same board, with as many squares filled and the same two colors in turn. A move puts a
// piece down and turns nothing over. It has rules and play, and no flip. If the departure stays, it is the board. If it
// goes, it is the flip rule.
#include "base/arith/arith.h"
#include "platform/platform.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../board_play.h"

// the drawn orders for each board, and the batches of games for the floor
#define NULL_DRAWS 4u
#define NULL_BATCHES 6u
#define NULL_GAMES 200u

// the mean share of like neighbors over some boards, and over their nulls
typedef struct
{
    double live;
    double null;
} NullMeans;

// each board is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void null_board_added(NullMeans *means, const Board *board, unsigned int boards)
{
    means->live += board_clumping(board) / (double)boards;
    means->null += board_null(board, NULL_DRAWS) / (double)boards;
}

// the last boards of `games` games from the seed `first` on, both players with no plan
static NullMeans null_played(unsigned int first, unsigned int games)
{
    NullMeans means = {0.0, 0.0};
    for (unsigned int at = 0u; at < games; at += 1u)
    {
        Board last;
        (void)board_played(BOARD_RANDOM, BOARD_RANDOM, first + at, &last);
        null_board_added(&means, &last, games);
    }
    return means;
}

// A full board with a piece of each color in turn on a drawn square, and nothing turned over.
//
// With `opening` it keeps the four pieces that Reversi starts from. Those stand as black and white over white and
// black, and each of their four pairs disagrees where a draw has half of them agree. They take the control from 0.997
// to 0.971. The boards of Reversi have the same four, and thus their departure is a little too small and never too
// large
static Board null_placed(unsigned int seed, int opening)
{
    Board board = {{0u}};
    unsigned char empty[BOARD_SQUARES];
    unsigned int count = 0u;
    ZetaTwister twister;
    board = opening ? board_opening() : board;
    for (unsigned int square = 0u; square < BOARD_SQUARES; square += 1u)
    {
        // Explicit cast of a square
        empty[count] = (unsigned char)square;
        count += (board.squares[square] == BOARD_EMPTY) ? 1u : 0u;
    }
    twister_seed(&twister, seed);
    twister_shuffle(&twister, empty, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        board.squares[empty[at]] = ((at % 2u) == 0u) ? BOARD_BLACK : BOARD_WHITE;
    }
    return board;
}

static void null_means_put(VerbaLinea *line, NullMeans means)
{
    mmgr_line_put(line, "  live ");
    mmgr_line_fixed(line, means.live, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "  null ");
    mmgr_line_fixed(line, means.null, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "  ratio ");
    mmgr_line_fixed(line, means.live / means.null, 3u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
}

// a ratio to four digits, with no zero at its end but the first digit after the point
static void null_ratio_put(VerbaLinea *line, double ratio)
{
    const double rounded = arith_round_even(ratio * 10000.0) / 10000.0;
    unsigned int digits = 4u;
    while ((digits > 1u) &&
           (arith_round_even(rounded * arith_pow(10.0, (double)digits - 1.0)) * arith_pow(10.0, 5.0 - (double)digits) ==
            arith_round_even(rounded * 10000.0)))
    {
        digits -= 1u;
    }
    mmgr_line_fixed(line, rounded, digits, 0u, EMBED_FALSE);
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int games = (argc > 1) ? 0u : NULL_GAMES;
    for (unsigned int at = 0u; (argc > 1) && (argv[1][at] >= '0') && (argv[1][at] <= '9') && (at < 6u); at += 1u)
    {
        games = (games * 10u) + (unsigned int)(argv[1][at] - '0');
    }
    if (games == 0u)
    {
        mmgr_line_put(line, "usage: position_null [games]\n");
        return 1;
    }
    double ratios[NULL_BATCHES];
    double mean = 0.0;
    double least = 0.0;
    double most = 0.0;
    mmgr_line_put(line, "Reversi, ");
    mmgr_line_decimal(line, games, 1u);
    mmgr_line_put(line, " games, both sides drawing uniformly from the legal moves\n");
    null_means_put(line, null_played(0u, games));
    for (int opening = 1; opening >= 0; opening -= 1)
    {
        NullMeans means = {0.0, 0.0};
        for (unsigned int seed = 0u; seed < (2u * games); seed += 1u)
        {
            const Board board = null_placed(seed, opening);
            null_board_added(&means, &board, 2u * games);
        }
        mmgr_line_put(line, "\nplace-only control, ");
        mmgr_line_decimal(line, 2u * games, 1u);
        mmgr_line_put(line, " boards, no flip rule, ");
        mmgr_line_put(line, opening ? "retention Reversi's four center pieces\n" : "from an empty board\n");
        null_means_put(line, means);
    }
    mmgr_line_put(line, "\nfloor, six disjoint batches of ");
    mmgr_line_decimal(line, games, 1u);
    mmgr_line_put(line, " games: [");
    for (unsigned int batch = 0u; batch < NULL_BATCHES; batch += 1u)
    {
        const NullMeans means = null_played(batch * games, games);
        ratios[batch] = means.live / means.null;
        mean += ratios[batch] / (double)NULL_BATCHES;
        least = (batch == 0u) ? ratios[batch] : arith_min(least, ratios[batch]);
        most = (batch == 0u) ? ratios[batch] : arith_max(most, ratios[batch]);
        mmgr_line_put(line, (batch == 0u) ? "" : ", ");
        null_ratio_put(line, ratios[batch]);
    }
    mmgr_line_put(line, "]\n  spread ");
    mmgr_line_fixed(line, most - least, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "; the departure above is ");
    mmgr_line_fixed(line, (mean - 1.0) / (most - least), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " floors and the control is inside one\n");
    return 0;
}
