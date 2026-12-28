// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-2-001
//
// What a position divides into, and where a search over all of it stops.
//
//   Usage:  examples/game_theory/build_game_theory.sh what_the_branching_costs [plies]
//
// A move divides the futures of a position into blocks. After this move the game is in this block, and no two blocks
// share a future. This stage measures that partition. The number to follow is how fast the blocks divide again. It
// decides if the shares of the outcomes under a move come from a sum or only from an estimate.
//
// The depth stops as a detail of the code here. Every later number of this subject has a count of plies with it, and
// the reason is in this table. The count of positions is a power of a base that the game sets. Two values of one
// position compare only where each report has its bound beside it.
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_chess.h"
#include "../game_poker.h"

#define BRANCHING_WIDTH 78u
#define BRANCHING_PLIES 4u
#define BRANCHING_PLIES_MOST 9u
// the seconds of a depth after which the next one takes too long to wait for
#define BRANCHING_SECONDS_MOST 20.0

// each position is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void branching_cell_put(VerbaLinea *line, const char *text, unsigned int columns)
{
    mmgr_line_put_columns(line, text, columns);
    mmgr_line_ch(line, ' ');
}

static void branching_swept(VerbaLinea *line, const char *title, const Game *game, const GameState *state,
                            unsigned int plies)
{
    unsigned long long before = 0ULL;
    mmgr_line_ch(line, '\n');
    mmgr_line_put(line, title);
    mmgr_line_put(line, "\n  plies  positions      seconds      growth\n");
    for (unsigned int depth = 1u; depth <= plies; depth += 1u)
    {
        char cell[32];
        const unsigned long long started = platform_clock_ns();
        const unsigned long long total = game_lines(game, state, depth);
        const double seconds = (double)(platform_clock_ns() - started) / 1e9;
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, depth, 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        branching_cell_put(line, cell, 6u);
        words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, total, 1u);
        (void)mmgr_line_finish(&words);
        branching_cell_put(line, cell, 14u);
        words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_fixed(&words, seconds, 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        branching_cell_put(line, cell, 12u);
        if (before != 0ULL)
        {
            mmgr_line_fixed(line, (double)total / (double)before, 1u, 0u, EMBED_FALSE);
            mmgr_line_ch(line, 'x');
        }
        mmgr_line_ch(line, '\n');
        before = total;
        if (seconds > BRANCHING_SECONDS_MOST)
        {
            mmgr_line_put(line, "  stopped: one more ply would not finish in a readable time\n");
            return;
        }
    }
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int plies = BRANCHING_PLIES;
    if (argc > 1)
    {
        // Explicit cast of a digit
        plies = (unsigned int)(argv[1][0] - '0');
        if ((argv[1][0] < '1') || (plies > BRANCHING_PLIES_MOST) || (argv[1][1] != '\0'))
        {
            mmgr_line_put(line, "usage: what_the_branching_costs [plies from 1 to 9]\n");
            return 1;
        }
    }
    const Game poker = poker_game(&poker_small_deck);
    const GameState chess = chess_from_rows(chess_opening, GAME_PLAYER_ONE, CHESS_RIGHTS_ALL);
    const GameState checkers = checkers_opening();
    const GameState ending = checkers_ending();
    const GameState sixteen = blackjack_sixteen();
    const GameState sevens = poker_sevens(&poker);
    mmgr_line_put(line, "How fast a position subdivides. The base is the game's, not the search's.\n");
    branching_swept(line, "CHESS from the opening", &game_chess, &chess, plies);
    branching_swept(line, "CHECKERS from the opening", &game_checkers, &checkers, plies);
    branching_swept(line, "CHECKERS from a four piece ending", &game_checkers, &ending, plies + 2u);
    branching_swept(line, "BLACKJACK from sixteen against a ten", &game_blackjack, &sixteen, plies + 2u);
    branching_swept(line, "POKER on a twelve card deck, both passes dealt", &poker, &sevens, plies + 2u);
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', BRANCHING_WIDTH);
    mmgr_line_put(line, "What this decides\n");
    game_rule_put(line, '=', BRANCHING_WIDTH);
    mmgr_line_put(line, "The three small games bottom out: the walk reaches terminal positions and stops. The\n"
                        "outcome distribution under a move is a sum over a finite set and can be computed exactly.\n"
                        "Chess does not bottom out at any depth this will run. Its distribution has to be\n"
                        "estimated, and the estimate has nothing local to check it against.\n"
                        "\n"
                        "That asymmetry is the subject. Stage six checks the estimator where the answer is known.\n"
                        "Nothing checks it on chess. The chess numbers therefore carry their budget in the same\n"
                        "line as the result and not in a footnote.\n");
    return 0;
}
