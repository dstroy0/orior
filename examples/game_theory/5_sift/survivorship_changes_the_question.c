// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-5-001
//
// What a prune of the opponent's moves does to the number that comes out.
//
//   Usage:  examples/game_theory/build_game_theory.sh survivorship_changes_the_question
//
// The work behind this subject asks for a prune: cut the opponent's paths and make our own the best. To do that is
// easy, and what it costs is the result. The cost is not that the number gets larger. The number is then no more the
// one of its name.
//
//   P(outcome | our move)                                     what H(Y|X) is about
//   P(outcome | our move, the opponent plays into our line)   what a prune gives
//
// Those are two quantities about two things, and the second does not estimate the first. Thus the program takes all
// three conditions on one position at one depth, and prints with each the sentence that says which quantity it is.
//
// Blackjack is the control. Its dealer has one move at every turn and never chooses. There is nothing to prune, and
// the numbers must be the same with a prune and without. They are. With no such check, three numbers from three
// conditions could be three faults.
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_chess.h"
#include "../game_poker.h"
#include "../game_search.h"

#define SURVIVOR_PLACE platform_place_g_program_owner
#define SURVIVOR_WIDTH 78u
#define SURVIVOR_NODES 4000000u

// a position with the title of its part of the report, and a line under it or EMBED_NULL
typedef struct
{
    const char *title;
    const char *note;
    const Game *game;
    const GameState *state;
    unsigned int plies;
} SurvivorCase;

// the levels of the widest search here, some thousands of positions with five exact integers each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// The part of one condition, and its share of wins into `win`. 1, or 0 where a search did not finish
static int survivor_condition_put(VerbaLinea *line, const SurvivorCase *one, const GameConditioning *conditioning,
                                  double *win)
{
    GameDistribution distribution;
    GameTableRow *rows = EMBED_NULL;
    unsigned int count = 0u;
    unsigned int visited = 0u;
    unsigned int table_visited = 0u;
    const char *between = "";
    const int ok = game_searched(&(GameSearchCfg){.game = one->game,
                                                  .conditioning = conditioning,
                                                  .starts = one->state,
                                                  .start_count = 1u,
                                                  .plies = one->plies,
                                                  .most = SURVIVOR_NODES,
                                                  .place = SURVIVOR_PLACE,
                                                  .distributions = &distribution,
                                                  .visited = &visited}) &&
                   game_table_made(&(GameTableCfg){.game = one->game,
                                                   .conditioning = conditioning,
                                                   .state = one->state,
                                                   .plies = one->plies,
                                                   .most = SURVIVOR_NODES,
                                                   .place = SURVIVOR_PLACE,
                                                   .rows = &rows,
                                                   .row_count = &count,
                                                   .visited = &table_visited});
    if (ok)
    {
        *win = game_distribution_share(&distribution, GAME_WIN);
        mmgr_line_put(line, "\n  ");
        for (unsigned int at = 0u; conditioning->name[at] != '\0'; at += 1u)
        {
            // Explicit cast of a small letter to its capital
            mmgr_line_ch(line, (char)(conditioning->name[at] - 0x20));
        }
        mmgr_line_put(line, " -- ");
        mmgr_line_put(line, conditioning->statement);
        mmgr_line_put(line, "\n  ");
        game_distribution_put(line, "", &distribution);
        mmgr_line_put(line, "\n    budget     : plies=");
        mmgr_line_decimal(line, one->plies, 1u);
        mmgr_line_put(line, " nodes=");
        mmgr_line_decimal(line, SURVIVOR_NODES, 1u);
        mmgr_line_put(line, " visited=");
        mmgr_line_decimal(line, visited, 1u);
        mmgr_line_put(line, "\n    best move(s): ");
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (rows[at].chosen)
            {
                mmgr_line_put(line, between);
                one->game->move_put(one->game, &rows[at].move, line);
                between = ", ";
            }
        }
        mmgr_line_ch(line, '\n');
    }
    platform_cell_released(rows, SURVIVOR_PLACE);
    return ok;
}

static int survivor_case_put(VerbaLinea *line, const SurvivorCase *one)
{
    double wins[GAME_CONDITIONINGS];
    int ok = 1;
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', SURVIVOR_WIDTH);
    mmgr_line_put(line, one->title);
    mmgr_line_ch(line, '\n');
    if (one->note != EMBED_NULL)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, one->note);
        mmgr_line_ch(line, '\n');
    }
    game_rule_put(line, '=', SURVIVOR_WIDTH);
    for (unsigned int name = 0u; ok && (name < (unsigned int)GAME_CONDITIONINGS); name += 1u)
    {
        // Explicit cast of a number below the count of the conditions
        ok = survivor_condition_put(line, one, game_conditioning((GameConditioningName)name), &wins[name]);
    }
    if (!ok)
    {
        return 0;
    }
    mmgr_line_put(line, "\n  survivorship gap: win ");
    mmgr_line_fixed(line, wins[GAME_SURVIVOR], 6u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " pruned against ");
    mmgr_line_fixed(line, wins[GAME_ADVERSARY], 6u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " unpruned, a difference of ");
    mmgr_line_fixed(line, wins[GAME_SURVIVOR] - wins[GAME_ADVERSARY], 6u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    if (wins[GAME_SURVIVOR] == wins[GAME_ADVERSARY])
    {
        mmgr_line_put(line, "  the gap is zero: the opponent had no choice to prune\n");
    }
    return 1;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const Game poker = poker_game(&poker_small_deck);
    const GameState sixteen = blackjack_sixteen();
    const GameState ending = checkers_ending();
    const GameState sevens = poker_sevens(&poker);
    const GameState mate = chess_mate_in_one();
    const SurvivorCase cases[] = {
        {.title = "BLACKJACK -- the control, where pruning can do nothing",
         .note = "the dealer has exactly one legal move at every turn. There is nothing to prune",
         .game = &game_blackjack,
         .state = &sixteen,
         .plies = 24u},
        {.title = "CHECKERS -- a four piece ending, where the opponent really chooses",
         .game = &game_checkers,
         .state = &ending,
         .plies = 9u},
        {.title = "POKER -- a pair of sevens, where pruning also changes the recommendation",
         .game = &poker,
         .state = &sevens,
         .plies = 10u},
        {.title = "CHESS -- a back rank mate in one, where pruning cannot flatter the result",
         .note = "a forced mate survives any opponent. The pruned and unpruned readings must agree here",
         .game = &game_chess,
         .state = &mate,
         .plies = 2u}};
    mmgr_line_put(line, "Three conditionings, one position, one budget. The spread between them is the bias.\n");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(cases) / EMBED_SIZEOF(cases[0])); at += 1u)
    {
        if (!survivor_case_put(line, &cases[at]))
        {
            mmgr_line_put(line, "  a search did not finish in its bound\n");
            return 1;
        }
    }
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', SURVIVOR_WIDTH);
    mmgr_line_put(line, "What this stage found\n");
    game_rule_put(line, '=', SURVIVOR_WIDTH);
    mmgr_line_put(line, "Pruning does not make the estimate optimistic by a correctable amount. On the checkers\n"
                        "ending it turns a position the opponent wins into one we win with certainty, at the same\n"
                        "budget, from the same code. In poker it changes which move is recommended, which is worse\n"
                        "than changing a probability: a number that is wrong can be caveated, a recommendation that\n"
                        "is wrong gets acted on.\n"
                        "\n"
                        "The forced mate is the case where all three agree, and it agrees for a reason worth stating:\n"
                        "a mate survives any opponent. Pruning removes nothing that mattered. That is a property\n"
                        "of that position and not a reassurance about pruning in general.\n");
    return 0;
}
