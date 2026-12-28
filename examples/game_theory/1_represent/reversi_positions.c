// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-1-002
//
// A played board as points with values, beside the same pieces in a drawn order.
//
//   Usage:  examples/game_theory/build_game_theory.sh reversi_positions [seed] [arm] [arm]
//
// The first choice of the representation is about an empty square. A board in the middle of a game is mostly empty. A
// symbol for emptiness puts the clock of the game into the histogram, and a measurement of counts then says how far
// the game was. Thus every measurement of values here drops the empty squares. The one of the shape of the grid keeps
// them, as a hole in a row is part of the shape.
//
// The second choice is the line. A board has two dimensions and a sequence has one. The rows one after another spend
// the second axis, and the stage of the partition pays for that.
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#include "../board_play.h"

// each board is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// the player of a name, or BOARD_ARMS where no player has it
static BoardArm reversi_arm(const char *name)
{
    unsigned int arm = 0u;
    while ((arm < (unsigned int)BOARD_ARMS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = board_arm_name((BoardArm)arm), .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
    {
        arm += 1u;
    }
    // Explicit cast of a number at most the count of the players
    return (BoardArm)arm;
}

static void reversi_row_put(VerbaLinea *line, const Board *board, unsigned int row)
{
    mmgr_line_put(line, "  ");
    for (unsigned int column = 0u; column < BOARD_SIDE; column += 1u)
    {
        mmgr_line_ch(line, ".BW"[board->squares[(row * BOARD_SIDE) + column]]);
    }
    mmgr_line_put(line, "  ");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int seed = (argc > 1) ? 0u : 1u;
    const BoardArm black = reversi_arm((argc > 2) ? argv[2] : "random");
    const BoardArm white = reversi_arm((argc > 3) ? argv[3] : "random");
    int number = 1;
    for (unsigned int at = 0u; (argc > 1) && (argv[1][at] != '\0'); at += 1u)
    {
        number = number && (argv[1][at] >= '0') && (argv[1][at] <= '9') && (at < 9u);
        seed = (seed * 10u) + (unsigned int)(argv[1][at] - '0');
    }
    if (!number || (black == BOARD_ARMS) || (white == BOARD_ARMS))
    {
        mmgr_line_put(line, "usage: reversi_positions [seed] [random|greedy|corner] [random|greedy|corner]\n");
        return 1;
    }
    Board last;
    const unsigned int positions = board_played(black, white, seed, &last);
    const Board drawn = board_scattered(&last, seed);
    mmgr_line_put(line, board_arm_name(black));
    mmgr_line_put(line, " as black, ");
    mmgr_line_put(line, board_arm_name(white));
    mmgr_line_put(line, " as white, seed ");
    mmgr_line_decimal(line, seed, 1u);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, positions, 1u);
    mmgr_line_put(line, " positions, final ");
    mmgr_line_decimal(line, board_count(&last, BOARD_BLACK), 1u);
    mmgr_line_put(line, " to ");
    mmgr_line_decimal(line, board_count(&last, BOARD_WHITE), 1u);
    mmgr_line_put(line, "\n\n  played       same pieces drawn\n");
    for (unsigned int row = 0u; row < BOARD_SIDE; row += 1u)
    {
        reversi_row_put(line, &last, row);
        mmgr_line_ch(line, ' ');
        reversi_row_put(line, &drawn, row);
        mmgr_line_ch(line, '\n');
    }
    const int same = (board_count(&last, BOARD_BLACK) == board_count(&drawn, BOARD_BLACK)) &&
                     (board_count(&last, BOARD_WHITE) == board_count(&drawn, BOARD_WHITE));
    mmgr_line_put(line, "\noccupied squares: ");
    mmgr_line_decimal(line, BOARD_SQUARES - board_count(&last, BOARD_EMPTY), 1u);
    mmgr_line_put(line, ", and the two boards hold the same count of each color: ");
    mmgr_line_put(line, same ? "True\n" : "False\n");
    mmgr_line_put(line, "Everything the rules did is in the difference between those two columns, and nothing\n"
                        "that survives into the histogram is.\n");
    return 0;
}
