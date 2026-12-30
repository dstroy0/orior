// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-4-001
//
// H(Y|X): how much of the result is still open after the choice of a move.
//
//   Usage:  examples/game_theory/build_game_theory.sh entropy_of_the_outcome_given_the_move
//
// X is the move out of a position. Y is the outcome that the game comes to: a win, a draw or a loss. H(Y|X) is what
// stays open after the move, as a mean over the moves.
//
// This stage has no answer to compare with. It reports what the measurement says and what it cost, and stage six does
// the checks. A measurement that also checks itself is two instruments in one file, and no one can trust either.
//
// There are three numbers. H(Y) is how open the result is before the move, and H(Y|X) how open it is after. Their
// difference I(X;Y) is how many bits the choice is worth. A search for the best move wants that number. A
// position where one move wins and the rest lose has a large one. Where every move leads to one distribution it is
// zero, and there is no best move to find.
//
// Open mass does not go into an outcome. The program prints the entropy over the three outcomes and over all four
// parts. The first is about the position, and the second has the bound of the search in it. Neither is right alone.
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_chess.h"
#include "../game_poker.h"
#include "../game_search.h"

#define ENTROPY_PLACE platform_place_g_program_owner
#define ENTROPY_WIDTH 78u
#define ENTROPY_NODES 4000000u
#define ENTROPY_SHOWN 8u

// a move by what stays open after it, and its place in the table
typedef struct
{
    double bits;
    GameMove move;
    unsigned int at;
} EntropyRow;

// the levels of the widest search here, some thousands of positions with five exact integers each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the most open move first, and the later move where two are as open
static int entropy_row_order(const void *left, const void *right)
{
    const EntropyRow *const one = (const EntropyRow *)left;
    const EntropyRow *const other = (const EntropyRow *)right;
    if (one->bits != other->bits)
    {
        return (one->bits > other->bits) ? -1 : 1;
    }
    return -game_move_order(&one->move, &other->move);
}

static void entropy_bits_put(VerbaLinea *line, const char *label, double bits, int exists)
{
    mmgr_line_put(line, label);
    if (!exists)
    {
        mmgr_line_put(line, "  n/a ");
        return;
    }
    mmgr_line_fixed(line, bits, 4u, 0u, EMBED_FALSE);
}

// The three numbers over the first `over` outcomes, and the share of the moves with any of that mass. 1, or 0 where a
// number passes the width
static int entropy_numbers_put(VerbaLinea *line, const char *label, const GameTableRow *rows, unsigned int count,
                               unsigned int over)
{
    GameDistribution mixed;
    unsigned int covered = 0u;
    double conditional = 0.0;
    int ok = 1;
    game_distribution_begun(&mixed);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const double bits = game_distribution_entropy(&rows[at].distribution, over);
        ok = game_distribution_added(&mixed, &rows[at].distribution, 1u);
        conditional += (bits != GAME_NO_ENTROPY) ? (bits / (double)count) : 0.0;
        covered += (bits != GAME_NO_ENTROPY) ? 1u : 0u;
    }
    ok = ok && game_distribution_ended(&mixed, count);
    const double marginal = ok ? game_distribution_entropy(&mixed, over) : GAME_NO_ENTROPY;
    const int exists = marginal != GAME_NO_ENTROPY;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, label, 14u);
    entropy_bits_put(line, " H(Y)=", marginal, exists);
    entropy_bits_put(line, "  H(Y|X)=", conditional, exists);
    entropy_bits_put(line, "  I(X;Y)=", marginal - conditional, exists);
    // the share of the moves in lowest terms
    unsigned int whole = count;
    unsigned int rest = covered;
    while (rest != 0u)
    {
        const unsigned int next = whole % rest;
        whole = rest;
        rest = next;
    }
    whole = (whole != 0u) ? whole : 1u;

    mmgr_line_put(line, "   over ");
    mmgr_line_decimal(line, covered / whole, 1u);
    if ((count / whole) != 1u)
    {
        mmgr_line_ch(line, '/');
        mmgr_line_decimal(line, count / whole, 1u);
    }
    mmgr_line_put(line, " of the move set\n");
    return ok;
}

// every move with its reading, the most open one first
static int entropy_moves_put(VerbaLinea *line, const Game *game, const GameTableRow *rows, unsigned int count)
{
    EntropyRow order[GAME_MOVES_MOST];
    EntropyRow spare[GAME_MOVES_MOST];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double bits = game_distribution_entropy(&rows[at].distribution, GAME_RESOLVED);
        order[at] = (EntropyRow){.bits = (bits != GAME_NO_ENTROPY) ? bits : 0.0, .move = rows[at].move, .at = at};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = order, .bytes = EMBED_SIZEOF(EntropyRow), .scratch = spare,
                     .count = (embed_word)count, .order = entropy_row_order);
    mmgr_line_put(line, "\n  per move, worst first by how much is left open:\n");
    for (unsigned int at = 0u; (at < count) && (at < ENTROPY_SHOWN); at += 1u)
    {
        char label[64];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        game->move_put(game, &order[at].move, &words);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "    ");
        game_distribution_put(line, label, &rows[order[at].at].distribution);
        mmgr_line_ch(line, '\n');
    }
    if (count > ENTROPY_SHOWN)
    {
        mmgr_line_put(line, "    ... ");
        mmgr_line_decimal(line, count - ENTROPY_SHOWN, 1u);
        mmgr_line_put(line, " more\n");
    }
    return 1;
}

// The report on one position. 1, or 0 where the search did not finish
static int entropy_measured(VerbaLinea *line, const char *title, const Game *game, const GameState *state,
                            unsigned int plies)
{
    const GameConditioning *const conditioning = game_conditioning(GAME_ADVERSARY);
    GameTableRow *rows = EMBED_NULL;
    unsigned int count = 0u;
    unsigned int visited = 0u;
    int ok = game_table_made(&(GameTableCfg){.game = game,
                                             .conditioning = conditioning,
                                             .state = state,
                                             .plies = plies,
                                             .most = ENTROPY_NODES,
                                             .place = ENTROPY_PLACE,
                                             .rows = &rows,
                                             .row_count = &count,
                                             .visited = &visited});
    if (ok)
    {
        const char *between = "";
        mmgr_line_ch(line, '\n');
        game_rule_put(line, '=', ENTROPY_WIDTH);
        mmgr_line_put(line, title);
        mmgr_line_put(line, "   [");
        mmgr_line_put(line, conditioning->name);
        mmgr_line_put(line, "]\n  ");
        mmgr_line_put(line, conditioning->statement);
        mmgr_line_ch(line, '\n');
        game_rule_put(line, '=', ENTROPY_WIDTH);
        mmgr_line_put(line, "  budget      : plies=");
        mmgr_line_decimal(line, plies, 1u);
        mmgr_line_put(line, " nodes=");
        mmgr_line_decimal(line, ENTROPY_NODES, 1u);
        mmgr_line_put(line, " visited=");
        mmgr_line_decimal(line, visited, 1u);
        mmgr_line_put(line, "\n  moves       : ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_ch(line, '\n');
        // A shallow search can put the first set at zero for a reason of its own. Where one move mates and nineteen
        // stay open, the open ones drop out of the first set. In the second one an open end is something that a move
        // says too
        ok = entropy_numbers_put(line, "resolved only", rows, count, GAME_RESOLVED) &&
             entropy_numbers_put(line, "all four", rows, count, (unsigned int)GAME_OUTCOMES);
        mmgr_line_put(line, "  best move(s): ");
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (rows[at].chosen)
            {
                mmgr_line_put(line, between);
                game->move_put(game, &rows[at].move, line);
                between = ", ";
            }
        }
        mmgr_line_ch(line, '\n');
        ok = ok && entropy_moves_put(line, game, rows, count);
    }
    platform_cell_released(rows, ENTROPY_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const Game poker = poker_game(&poker_small_deck);
    const GameState mate = chess_mate_in_one();
    const GameState opening = chess_from_rows(chess_opening, GAME_PLAYER_ONE, CHESS_RIGHTS_ALL);
    const GameState ending = checkers_ending();
    const GameState sixteen = blackjack_sixteen();
    const GameState sevens = poker_sevens(&poker);
    if (!entropy_measured(line, "CHESS -- a back rank mate in one", &game_chess, &mate, 2u) ||
        !entropy_measured(line, "CHESS -- the opening, where four plies resolves nothing", &game_chess, &opening, 4u) ||
        !entropy_measured(line, "CHECKERS -- a four piece ending", &game_checkers, &ending, 9u) ||
        !entropy_measured(line, "BLACKJACK -- sixteen against a dealer ten", &game_blackjack, &sixteen, 24u) ||
        !entropy_measured(line, "POKER -- a pair of sevens on a twelve card deck", &poker, &sevens, 10u))
    {
        mmgr_line_put(line, "  a search did not finish in its bound\n");
        return 1;
    }
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', ENTROPY_WIDTH);
    mmgr_line_put(line, "Reading these\n");
    game_rule_put(line, '=', ENTROPY_WIDTH);
    mmgr_line_put(line, "The mate in one is the case that shows why two category sets are printed and not one.\n"
                        "Read over the resolved outcomes alone it reports I(X;Y) = 0, which is false as a statement\n"
                        "about the position and true as a statement about the reading: nineteen of the twenty moves\n"
                        "resolved nothing at two plies. Every term that carried information was dropped and only\n"
                        "the mate was left, and a single certain outcome has no entropy to lose. Read over all four\n"
                        "categories the same position reports a positive gain, because knowing the move tells you\n"
                        "whether the game ends here, and that is a real thing to know.\n"
                        "\n"
                        "The chess opening at four plies is the honest failure. Almost every branch is unresolved,\n"
                        "both readings are computed over a sliver of the mass, and the number means very little. It\n"
                        "is printed anyway, with its unresolved mass and its covered share beside it, because hiding\n"
                        "a weak reading is worse than showing one.\n");
    return 0;
}
