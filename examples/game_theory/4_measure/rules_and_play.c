// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-4-003
//
// Is the departure of a board the rules or the play? The program changes one and holds the other.
//
//   Usage:  examples/game_theory/build_game_theory.sh rules_and_play [games for each pair]
//
// Every corpus of this work holds two things together. A text has its grammar and its author at once. No measurement
// takes them apart, as no one can have the same author under another grammar. A board takes them apart for nothing.
// Three players of different strength on one set of rules give nine corpora that differ in the play alone.
//
// The three players are those of the textbooks. One draws a move and knows only the rules. One turns over the most
// pieces, the usual weak plan, and it is weak here too. The third takes a corner where it can, and else turns over the
// fewest. No one can turn a corner back, and few pieces turned leave the opponent few replies.
//
// The games give the strength of each player, and no one states it. The share of wins in the last column comes from the
// count of the pieces, apart from the departure that it stands against.
//
// The result is a negative one, and the program is here for it. The departure tells the rules from a scatter by 21
// percent and 25 floors. It does not order the three players. Its correlation with the wins over the nine pairs is
// 0.07.
#include "base/arith/arith.h"
#include "platform/platform.h"

#include "../board_play.h"

#define RULES_DRAWS 4u
#define RULES_GAMES 200u
#define RULES_PAIRS ((unsigned int)BOARD_ARMS * (unsigned int)BOARD_ARMS)

// each board is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// The row of one pair of players. The departure goes into `ratio`, and the wins of black into `wins`
static void rules_pair_put(VerbaLinea *line, BoardArm black, BoardArm white, unsigned int games, double *ratio,
                           double *wins)
{
    char label[32];
    double live = 0.0;
    double null = 0.0;
    *wins = 0.0;
    for (unsigned int seed = 0u; seed < games; seed += 1u)
    {
        Board last;
        (void)board_played(black, white, seed, &last);
        const unsigned int one = board_count(&last, BOARD_BLACK);
        const unsigned int other = board_count(&last, BOARD_WHITE);
        live += board_clumping(&last);
        null += board_null(&last, RULES_DRAWS);
        *wins += (one > other) ? 1.0 : ((one == other) ? 0.5 : 0.0);
    }
    live /= (double)games;
    null /= (double)games;
    *wins /= (double)games;
    *ratio = live / null;
    VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
    mmgr_line_put(&words, board_arm_name(black));
    mmgr_line_put(&words, " v ");
    mmgr_line_put(&words, board_arm_name(white));
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, label, 18u);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, live, 4u, 8u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, null, 4u, 8u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, *ratio, 3u, 8u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, *wins, 3u, 10u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
}

static double rules_mean(const double values[RULES_PAIRS])
{
    double sum = 0.0;
    for (unsigned int at = 0u; at < RULES_PAIRS; at += 1u)
    {
        sum += values[at];
    }
    return sum / (double)RULES_PAIRS;
}

static double rules_correlation(const double left[RULES_PAIRS], const double right[RULES_PAIRS])
{
    const double left_mean = rules_mean(left);
    const double right_mean = rules_mean(right);
    double products = 0.0;
    double left_squares = 0.0;
    double right_squares = 0.0;
    for (unsigned int at = 0u; at < RULES_PAIRS; at += 1u)
    {
        products += (left[at] - left_mean) * (right[at] - right_mean);
        left_squares += (left[at] - left_mean) * (left[at] - left_mean);
        right_squares += (right[at] - right_mean) * (right[at] - right_mean);
    }
    return products / (arith_root(left_squares) * arith_root(right_squares));
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    double ratios[RULES_PAIRS];
    double wins[RULES_PAIRS];
    unsigned int games = (argc > 1) ? 0u : RULES_GAMES;
    for (unsigned int at = 0u; (argc > 1) && (argv[1][at] >= '0') && (argv[1][at] <= '9') && (at < 6u); at += 1u)
    {
        games = (games * 10u) + (unsigned int)(argv[1][at] - '0');
    }
    if (games == 0u)
    {
        mmgr_line_put(line, "usage: rules_and_play [games for each pair]\n");
        return 1;
    }
    mmgr_line_decimal(line, games, 1u);
    mmgr_line_put(line, " games per pairing, Reversi on ");
    mmgr_line_decimal(line, BOARD_SQUARES, 1u);
    mmgr_line_put(line, " squares\n\nblack v white          live     null    ratio black wins\n");
    double least = 0.0;
    double most = 0.0;
    for (unsigned int pair = 0u; pair < RULES_PAIRS; pair += 1u)
    {
        // Explicit casts of two numbers below the count of the players
        rules_pair_put(line, (BoardArm)(pair / (unsigned int)BOARD_ARMS), (BoardArm)(pair % (unsigned int)BOARD_ARMS),
                       games, &ratios[pair], &wins[pair]);
        least = (pair == 0u) ? ratios[pair] : arith_min(least, ratios[pair]);
        most = (pair == 0u) ? ratios[pair] : arith_max(most, ratios[pair]);
    }
    mmgr_line_put(line, "\ndeparture from the null, over all nine: ");
    mmgr_line_fixed(line, least, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " to ");
    mmgr_line_fixed(line, most, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", mean ");
    mmgr_line_fixed(line, rules_mean(ratios), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\ncorrelation between the departure and the win share: ");
    mmgr_line_fixed(line, rules_correlation(ratios, wins), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n\nThe rules are in every row and the play is in none of them. The flip rule turns over\n"
                        "a bracketed run whoever picked the move. A strong player and a weak one leave the\n"
                        "same type of trace and differ in where they put it. This measure reads what was done\n"
                        "to the board and not who chose it.\n");
    return 0;
}
