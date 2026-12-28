// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-6-001
//
// The positive control: other people published every number here first.
//
//   Usage:  examples/game_theory/build_game_theory.sh against_published_values
//
// This subject is in the tree because a game has its own answers. These checks do not compare the code with
// itself or with what it gave before. Each number was there before this file, from other people and for other reasons.
//
// - perft counts: the usual oracle of a chess generator, public for decades.
// - Kiwipete perft: a position made to catch faults in castling, en passant and promotion.
// - checkers opening: seven moves, a fact of the rules.
// - dealer bust rate: how often a dealer with a ten goes over 21.
// - basic strategy: what to do with sixteen against a ten.
// - the hand order: a flush beats a straight, and nothing here decided that.
//
// A negative control is at the end. An instrument that passes every check and cannot fail has no check. The same code
// goes to a generator with a fault in it, and it must refuse it.
#include "base/arith/arith.h"
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_chess.h"
#include "../game_poker.h"
#include "../game_search.h"

#define ORACLE_PLACE platform_place_g_program_owner
#define ORACLE_RULE 74u
#define ORACLE_NODES 400000u
#define ORACLE_PLIES 24u
#define ORACLE_HANDS 9u
#define ORACLE_HAND 5u
#define ORACLE_OPENING_DEPTHS 4u
#define ORACLE_KIWIPETE_DEPTHS 2u
// The published rate of a dealer who shows a ten, and how far this one deck can be from it. The published one is for a
// deck with no end, and here three cards are out of 52
#define ORACLE_BUST 0.2120
#define ORACLE_BUST_WINDOW 0.0100

typedef struct
{
    VerbaLinea *line;
    unsigned int checks;
    unsigned int passed;
} OracleCheck;

static const unsigned int s_opening[ORACLE_OPENING_DEPTHS] = {20u, 400u, 8902u, 197281u};
static const unsigned int s_kiwipete[ORACLE_KIWIPETE_DEPTHS] = {48u, 2039u};
static const char *const s_kiwipete_rows[CHESS_SIDE] = {"r...k..r", "p.ppqpb.", "bn..pnp.", "...PN...",
                                                        ".p..P...", "..N..Q.p", "PPPBBPPP", "R...K..R"};

// a hand of each category, the weakest first
static const unsigned char s_ladder[ORACLE_HANDS][ORACLE_HAND] = {
    {POKER_CARD(12u, 0u), POKER_CARD(10u, 1u), POKER_CARD(8u, 2u), POKER_CARD(6u, 3u), POKER_CARD(3u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(12u, 1u), POKER_CARD(8u, 2u), POKER_CARD(6u, 3u), POKER_CARD(3u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(12u, 1u), POKER_CARD(8u, 2u), POKER_CARD(8u, 3u), POKER_CARD(3u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(12u, 1u), POKER_CARD(12u, 2u), POKER_CARD(8u, 3u), POKER_CARD(3u, 0u)},
    {POKER_CARD(4u, 0u), POKER_CARD(5u, 1u), POKER_CARD(6u, 2u), POKER_CARD(7u, 3u), POKER_CARD(8u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(10u, 0u), POKER_CARD(8u, 0u), POKER_CARD(6u, 0u), POKER_CARD(3u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(12u, 1u), POKER_CARD(12u, 2u), POKER_CARD(8u, 3u), POKER_CARD(8u, 0u)},
    {POKER_CARD(12u, 0u), POKER_CARD(12u, 1u), POKER_CARD(12u, 2u), POKER_CARD(12u, 3u), POKER_CARD(8u, 0u)},
    {POKER_CARD(4u, 0u), POKER_CARD(5u, 0u), POKER_CARD(6u, 0u), POKER_CARD(7u, 0u), POKER_CARD(8u, 0u)}};
static const unsigned char s_wheel[ORACLE_HAND] = {POKER_CARD(12u, 0u), POKER_CARD(0u, 1u), POKER_CARD(1u, 2u),
                                                   POKER_CARD(2u, 3u), POKER_CARD(3u, 0u)};

// the levels of the search of one hand of blackjack
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// the row of a check, with a note where there is one
static void oracle_row_put(OracleCheck *check, const char *label, const char *got, const char *wanted, int passed,
                           const char *note)
{
    VerbaLinea *const line = check->line;
    check->checks += 1u;
    check->passed += passed ? 1u : 0u;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, label, 46u);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_columns(line, got, 12u);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_columns(line, wanted, 12u);
    mmgr_line_put(line, passed ? " OK" : " FAIL");
    if (note != EMBED_NULL)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, note);
    }
    mmgr_line_ch(line, '\n');
}

static void oracle_count_put(OracleCheck *check, const char *label, unsigned long long got, unsigned long long wanted,
                             const char *note)
{
    char cells[2][32];
    const unsigned long long values[2] = {got, wanted};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        VerbaLinea words = mmgr_line_over(cells[at], EMBED_SIZEOF(cells[at]));
        mmgr_line_decimal(&words, values[at], 1u);
        (void)mmgr_line_finish(&words);
    }
    oracle_row_put(check, label, cells[0], cells[1], got == wanted, note);
}

// the counts of the lines of a position at each depth
static void oracle_lines(OracleCheck *check, const char *name, const GameState *state, const unsigned int *wanted,
                         unsigned int depths, const char *note)
{
    for (unsigned int depth = 1u; depth <= depths; depth += 1u)
    {
        char label[64];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&words, "chess perft(");
        mmgr_line_decimal(&words, depth, 1u);
        mmgr_line_put(&words, ") from ");
        mmgr_line_put(&words, name);
        (void)mmgr_line_finish(&words);
        oracle_count_put(check, label, game_lines(&game_chess, state, depth), wanted[depth - 1u], note);
    }
}

// Sixteen against a ten: how often the dealer goes over, and what the best move is. A player who stands on sixteen
// wins only where the dealer goes over. 1, or 0 where a search did not finish
static int oracle_blackjack(OracleCheck *check)
{
    const GameState sixteen = blackjack_sixteen();
    const GameMove stand = {.count = 1u, .bytes = {BLACKJACK_STAND}};
    const GameState stood = game_blackjack.applied(&game_blackjack, &sixteen, &stand);
    GameDistribution distribution;
    GameTableRow *rows = EMBED_NULL;
    unsigned int count = 0u;
    unsigned int visited = 0u;
    char cells[2][32];
    const int ok = game_searched(&(GameSearchCfg){.game = &game_blackjack,
                                                  .conditioning = game_conditioning(GAME_ADVERSARY),
                                                  .starts = &stood,
                                                  .start_count = 1u,
                                                  .plies = ORACLE_PLIES,
                                                  .most = ORACLE_NODES,
                                                  .place = ORACLE_PLACE,
                                                  .distributions = &distribution,
                                                  .visited = &visited}) &&
                   game_table_made(&(GameTableCfg){.game = &game_blackjack,
                                                   .conditioning = game_conditioning(GAME_ADVERSARY),
                                                   .state = &sixteen,
                                                   .plies = ORACLE_PLIES,
                                                   .most = ORACLE_NODES,
                                                   .place = ORACLE_PLACE,
                                                   .rows = &rows,
                                                   .row_count = &count,
                                                   .visited = &visited});
    if (ok)
    {
        const double bust = game_distribution_share(&distribution, GAME_WIN);
        const double drawn = game_distribution_share(&distribution, GAME_DRAW);
        VerbaLinea words = mmgr_line_over(cells[0], EMBED_SIZEOF(cells[0]));
        mmgr_line_fixed(&words, bust, 4u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        words = mmgr_line_over(cells[1], EMBED_SIZEOF(cells[1]));
        mmgr_line_fixed(&words, ORACLE_BUST, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(&words, " +-");
        mmgr_line_fixed(&words, ORACLE_BUST_WINDOW, 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        oracle_row_put(check, "blackjack dealer bust rate, ten showing", cells[0], cells[1],
                       arith_abs(bust - ORACLE_BUST) <= ORACLE_BUST_WINDOW, "single deck, three cards removed");
        words = mmgr_line_over(cells[0], EMBED_SIZEOF(cells[0]));
        mmgr_line_fixed(&words, drawn, 1u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&words);
        oracle_row_put(check, "blackjack: located on 16 can never draw", cells[0], "0.0", drawn == 0.0,
                       "a dealer located on 17 or more cannot tie 16");
        words = mmgr_line_over(cells[0], EMBED_SIZEOF(cells[0]));
        const char *between = "[";
        int hit = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            hit += rows[at].chosen ? ((rows[at].move.bytes[0] == BLACKJACK_HIT) ? 1 : 2) : 0;
            if (rows[at].chosen)
            {
                mmgr_line_put(&words, between);
                mmgr_line_ch(&words, '\'');
                game_blackjack.move_put(&game_blackjack, &rows[at].move, &words);
                mmgr_line_ch(&words, '\'');
                between = ", ";
            }
        }
        mmgr_line_ch(&words, ']');
        (void)mmgr_line_finish(&words);
        oracle_row_put(check, "blackjack basic strategy: 16 against a ten", cells[0], "['hit']", hit == 1,
                       "the published decision is hit");
    }
    platform_cell_released(rows, ORACLE_PLACE);
    return ok;
}

static void oracle_poker(OracleCheck *check)
{
    int ordered = 1;
    for (unsigned int at = 0u; (at + 1u) < ORACLE_HANDS; at += 1u)
    {
        const PokerStrength one = poker_strength(s_ladder[at], ORACLE_HAND);
        const PokerStrength other = poker_strength(s_ladder[at + 1u], ORACLE_HAND);
        ordered = ordered && (poker_strength_order(&one, &other) < 0);
    }
    oracle_row_put(check, "poker: the published hand ranking, all nine in order", ordered ? "True" : "False", "True",
                   ordered, "high card < pair < two pair ...");
    // Explicit casts of two categories, which are not below 0
    oracle_count_put(check, "poker: ace low straight is a straight",
                     (unsigned long long)poker_strength(s_wheel, ORACLE_HAND).category,
                     (unsigned long long)POKER_STRAIGHT, EMBED_NULL);
}

// The moves of chess with no double step of a pawn. That is a fault that no single move shows. The generator plays a
// whole game by it, and only a count of the lines sees that the game is another one
static unsigned int oracle_lame_moves(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST])
{
    const unsigned int count = game_chess.moves(game, state, moves);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int piece = chess_piece(state, CHESS_FROM(&moves[at]));
        const unsigned int from = CHESS_FROM(&moves[at]) / CHESS_SIDE;
        const unsigned int to = CHESS_TO(&moves[at]) / CHESS_SIDE;
        const int jumped =
            ((piece == CHESS_PAWN) || (piece == -CHESS_PAWN)) && (((from + 2u) == to) || ((to + 2u) == from));
        moves[kept] = moves[at];
        kept += jumped ? 0u : 1u;
    }
    return kept;
}

static void oracle_negative(OracleCheck *check, const GameState *opening)
{
    char cell[32];
    Game lame = game_chess;
    lame.moves = oracle_lame_moves;
    const unsigned long long got = game_lines(&lame, opening, 1u);
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, got, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(check->line, "\n  negative control -- the same checks must REJECT a broken generator\n  ");
    game_rule_put(check->line, '-', ORACLE_RULE);
    oracle_row_put(check, "chess perft(1) with double steps removed", cell, "not 20", got != s_opening[0], EMBED_NULL);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    OracleCheck check = {.line = line};
    GameMove moves[GAME_MOVES_MOST];
    const GameState opening = chess_from_rows(chess_opening, GAME_PLAYER_ONE, CHESS_RIGHTS_ALL);
    const GameState kiwipete = chess_from_rows(s_kiwipete_rows, GAME_PLAYER_ONE, CHESS_RIGHTS_ALL);
    const GameState checkers = checkers_opening();
    mmgr_line_put(line, "Every expected value below was published before this file existed.\n\n  ");
    mmgr_line_put_columns(line, "check", 46u);
    mmgr_line_put(line, " measured     published    \n  ");
    game_rule_put(line, '-', ORACLE_RULE);
    oracle_lines(&check, "the opening", &opening, s_opening, ORACLE_OPENING_DEPTHS, EMBED_NULL);
    oracle_lines(&check, "Kiwipete", &kiwipete, s_kiwipete, ORACLE_KIWIPETE_DEPTHS, "castling, en passant, promotion");
    oracle_count_put(&check, "checkers legal moves from the opening",
                     game_checkers.moves(&game_checkers, &checkers, moves), 7ULL, EMBED_NULL);
    if (!oracle_blackjack(&check))
    {
        mmgr_line_put(line, "  a search did not finish in its bound\n");
        return 1;
    }
    oracle_poker(&check);
    oracle_negative(&check, &opening);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, check.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, check.passed, 1u);
    mmgr_line_put(line, " passed, ");
    mmgr_line_decimal(line, check.checks - check.passed, 1u);
    mmgr_line_put(line, " failed\n");
    return (check.checks == check.passed) ? 0 : 1;
}
