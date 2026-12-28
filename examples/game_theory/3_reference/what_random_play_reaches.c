// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-3-001
//
// The background: what a position gives when no one tries.
//
//   Usage:  examples/game_theory/build_game_theory.sh what_random_play_reaches [trials]
//
// Every result of the later stages is a departure from this one. A move that wins 60 percent of the time says nothing
// until a drawn move has a number too. A good position wins under drawn play. The null here is both players with one
// chance for each move, and it follows nothing of the position.
//
// This stage has the check by two routes. One sums over every line of play in exact fractions. The other plays games
// out with a seed and counts. They answer one question, and they must agree where both can run. A disagreement is a
// result, and the program prints it.
//
// The sample comes near to the sum and never equals it. That gap is the error of a sample, and it goes down with the
// count of the games. A gap that stays would say that one of the two routes is wrong.
//
// The sample asks for the end of a game before each move and not after the last one. A game that ends on its last ply
// is thus open there and closed in the sum. The checkers table has that gap at every count
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_poker.h"
#include "../game_search.h"

#define RANDOM_PLACE platform_place_g_program_owner
#define RANDOM_WIDTH 78u
#define RANDOM_TRIALS 20000u
#define RANDOM_SEED 20260916u
#define RANDOM_NODES 4000000u
#define RANDOM_COUNTS 3u

// the levels of the widest search here, some thousands of positions with five exact integers each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static void random_title_put(VerbaLinea *line, const char *title)
{
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', RANDOM_WIDTH);
    mmgr_line_put(line, title);
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', RANDOM_WIDTH);
}

// both routes on one position, and the distance between them. 1, or 0 where a route did not finish
static int random_compared(VerbaLinea *line, const char *title, const Game *game, const GameState *state,
                           unsigned int plies, unsigned int trials)
{
    const unsigned int counts[RANDOM_COUNTS] = {trials / 20u, trials / 4u, trials};
    GameDistribution exact;
    unsigned int visited = 0u;
    if (!game_searched(&(GameSearchCfg){.game = game,
                                        .conditioning = game_conditioning(GAME_NULL),
                                        .starts = state,
                                        .start_count = 1u,
                                        .plies = plies,
                                        .most = RANDOM_NODES,
                                        .place = RANDOM_PLACE,
                                        .distributions = &exact,
                                        .visited = &visited}))
    {
        return 0;
    }
    random_title_put(line, title);
    mmgr_line_put(line, "  enumerated  : plies=");
    mmgr_line_decimal(line, plies, 1u);
    mmgr_line_put(line, " nodes=");
    mmgr_line_decimal(line, RANDOM_NODES, 1u);
    mmgr_line_put(line, " visited=");
    mmgr_line_decimal(line, visited, 1u);
    mmgr_line_put(line, "\n  ");
    game_distribution_put(line, "exact", &exact);
    mmgr_line_put(line, "\n\n  sampled, seed ");
    mmgr_line_decimal(line, RANDOM_SEED, 1u);
    mmgr_line_put(line, ", both arms under the same null:\n");
    for (unsigned int at = 0u; at < RANDOM_COUNTS; at += 1u)
    {
        char cell[32];
        GameDistribution sampled;
        if ((counts[at] == 0u) ||
            !game_sampled(
                &(GameSampleCfg){
                    .game = game, .state = state, .plies = plies, .trials = counts[at], .seed = RANDOM_SEED},
                &sampled))
        {
            return 0;
        }
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, counts[at], 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, cell, 8u);
        mmgr_line_ch(line, ' ');
        game_distribution_put(line, "", &sampled);
        mmgr_line_put(line, "  worst gap ");
        mmgr_line_fixed(line, game_distribution_gap(&sampled, &exact), 5u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int trials = (argc > 1) ? 0u : RANDOM_TRIALS;
    for (unsigned int at = 0u; (argc > 1) && (argv[1][at] >= '0') && (argv[1][at] <= '9') && (at < 8u); at += 1u)
    {
        trials = (trials * 10u) + (unsigned int)(argv[1][at] - '0');
    }
    if (trials < 20u)
    {
        mmgr_line_put(line, "usage: what_random_play_reaches [trials, 20 or more]\n");
        return 1;
    }
    const Game poker = poker_game(&poker_small_deck);
    const GameState sixteen = blackjack_sixteen();
    const GameState ending = checkers_ending();
    const GameState sevens = poker_sevens(&poker);
    mmgr_line_put(line, "The null is both sides uniform over their legal moves. It reads nothing about the\n"
                        "position. It is the floor every later number is measured against.\n");
    if (!random_compared(line, "BLACKJACK -- sixteen against a dealer ten", &game_blackjack, &sixteen, 24u, trials) ||
        !random_compared(line, "CHECKERS -- a four piece ending", &game_checkers, &ending, 9u, trials) ||
        !random_compared(line, "POKER -- a pair of sevens on a twelve card deck", &poker, &sevens, 10u, trials))
    {
        mmgr_line_put(line, "  a search did not finish in its bound\n");
        return 1;
    }
    random_title_put(line, "What the background is for");
    mmgr_line_put(line, "Two arms agreeing is a positive control for the estimator, not a result about the games.\n"
                        "It is here because stage four reports a number for chess, where no enumerated arm exists\n"
                        "and nothing can catch the estimator being wrong. An estimator that cannot reproduce\n"
                        "blackjack has nothing to say about chess, and that is checked here.\n");
    return 0;
}
