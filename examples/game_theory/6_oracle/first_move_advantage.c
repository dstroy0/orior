// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-6-002
//
// The first move as the mass of the paths to each player's win, and why the exact answer needs a table of a whole
// ending.
//
//   Usage:  examples/game_theory/build_game_theory.sh first_move_advantage
//
// Does the side that moves first have an advantage? The tree of the moves is the wrong place to look. It has no end,
// and a search with a bound puts that bound into the number. Here the question is about a size.
//
// Each player has one number, the windicator. It is the chance that play from this position comes to a win of that
// player, an exact fraction from 0 to 1. It goes to 1 where a win is sure, and it is 0 where no path to a win stays.
//
// The size alone cannot answer. The sum of the two numbers is the same with the players exchanged, and the advantage
// of the first move turns its sign there. What turns under a symmetry does not show in what stays. Thus the advantage
// is in the signed difference between the side to move and the same position with the other side to move.
//
// The tree ends with no bound of ours. The rules of a tournament end a line with no progress. They have a third
// repetition, fifty moves with no pawn and no capture, and too little material for a mate. Those rules belong to chess,
// and they are the same for every position.
//
// The number of a position whose lines all end is exact, and so are the draws of bare kings and of a repetition. The
// number of a whole ending with a pawn or a rook is not here. It needs a solution over every position of the ending,
// as a value can depend on the path once a repetition counts.
#include "compute/instrument/exact_rational/exact_rational.h"
#include "platform/platform.h"

#include "../game_chess.h"

#define FIRST_WIDTH 78u
#define FIRST_DEPTH_MOST 8u
// the plies with no pawn and no capture after which a game is a draw, and the times that a position can come
#define FIRST_IDLE_MOST 100u
#define FIRST_REPEATS 3u
#define FIRST_TRIALS 40000u
#define FIRST_SEED 0x5E7u
#define FIRST_CYCLE 4u

static const char *const s_rook[CHESS_SIDE] = {"....k...", "........", "....K...", "........",
                                               "........", "........", "........", "R......."};
static const char *const s_bare[CHESS_SIDE] = {"....k...", "........", "........", "........",
                                               "........", "........", "........", "....K..."};
// A knight and a king that go out and back. The rules of a move let that go on for ever, and the third repetition is a
// draw
static const char *const s_repeat[CHESS_SIDE] = {"......k.", "........", "........", "........",
                                                 "........", "........", "........", "N....K.."};
static const char *const s_cycle[FIRST_CYCLE] = {"a1b3", "g8f8", "b3a1", "f8g8"};

// the positions of a line of play, each with the one before it
typedef struct FirstPath
{
    const GameState *state;
    const struct FirstPath *before;
} FirstPath;

// each position is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

static int first_state_same(const GameState *one, const GameState *other)
{
    int same = 1;
    for (unsigned int at = 0u; same && (at < GAME_STATE_BYTES); at += 1u)
    {
        same = one->bytes[at] == other->bytes[at];
    }
    return same;
}

static unsigned int first_seen(const GameState *state, const FirstPath *path)
{
    unsigned int seen = 0u;
    for (; path != EMBED_NULL; path = path->before)
    {
        seen += first_state_same(state, path->state) ? 1u : 0u;
    }
    return seen;
}

// 1 where no mate is possible: bare kings, or one bishop or knight with them
static int first_too_little(const GameState *state)
{
    unsigned int minors = 0u;
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        const int piece = chess_piece(state, square);
        const int kind = (piece < 0) ? -piece : piece;
        if ((kind == CHESS_PAWN) || (kind == CHESS_ROOK) || (kind == CHESS_QUEEN))
        {
            return 0;
        }
        minors += ((kind == CHESS_KNIGHT) || (kind == CHESS_BISHOP)) ? 1u : 0u;
    }
    return minors <= 1u;
}

// The verdict of the rules of a move, and then that of the rules of a tournament. `idle` counts the plies since a pawn
// moved or a piece went, and `path` has the positions before this one
static GameOutcome first_verdict(const GameState *state, unsigned int idle, const FirstPath *path)
{
    const GameOutcome verdict = game_chess.verdict(&game_chess, state);
    if (verdict != GAME_RUNNING)
    {
        return verdict;
    }
    const int drawn =
        first_too_little(state) || (idle >= FIRST_IDLE_MOST) || (first_seen(state, path) >= (FIRST_REPEATS - 1u));
    return drawn ? GAME_DRAW : GAME_RUNNING;
}

static unsigned int first_idle(const GameState *state, const GameMove *move, unsigned int idle)
{
    const int piece = chess_piece(state, CHESS_FROM(move));
    const int progress =
        (piece == CHESS_PAWN) || (piece == -CHESS_PAWN) || (chess_piece(state, CHESS_TO(move)) != CHESS_EMPTY);
    return progress ? 0u : (idle + 1u);
}

// The mass of the paths from the position to the outcome `target` in `depth` plies, each move with one chance, added
// to `total`. `weight` is the chance of the path so far. A path that comes to the bound is no win. 1, or 0 where a
// number passes the width of the exact integer
static int first_mass_added(const GameState *state, GameOutcome target, unsigned int depth, unsigned int idle,
                            const FirstPath *before, const ExactRational *weight, ExactRational *total)
{
    GameMove moves[GAME_MOVES_MOST];
    const GameOutcome verdict = first_verdict(state, idle, before);
    if (verdict != GAME_RUNNING)
    {
        return (verdict != target) || exact_rational_sum(total, weight, total);
    }
    if (depth == 0u)
    {
        return 1;
    }
    const FirstPath path = {.state = state, .before = before};
    const unsigned int count = game_chess.moves(&game_chess, state, moves);
    const ExactRational each = exact_rational(1LL, (long long)count);
    ExactRational share;
    int ok = exact_rational_product(weight, &each, &share);
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const GameState reached = game_chess.applied(&game_chess, state, &moves[at]);
        ok = first_mass_added(&reached, target, depth - 1u, first_idle(state, &moves[at], idle), &path, &share, total);
    }
    return ok;
}

// The words of a linear congruential generator with the constants of MMIX. The upper bits go out, as the lower ones of
// such a generator repeat soon
static unsigned long long first_drawn(unsigned long long *state)
{
    *state = (*state * 6364136223846793005ULL) + 1442695040888963407ULL;
    return *state >> 33u;
}

// The same mass by the second route: games with drawn moves under the same rules, and the share that comes to `target`
static ExactRational first_sampled(const GameState *start, GameOutcome target, unsigned int depth)
{
    unsigned long long draw = FIRST_SEED;
    long long wins = 0LL;
    for (unsigned int trial = 0u; trial < FIRST_TRIALS; trial += 1u)
    {
        GameState states[FIRST_DEPTH_MOST + 1u];
        FirstPath path[FIRST_DEPTH_MOST + 1u];
        unsigned int idle = 0u;
        states[0] = *start;
        // The bound itself has a verdict too, as the other route counts a win on the last move
        for (unsigned int ply = 0u; ply <= depth; ply += 1u)
        {
            GameMove moves[GAME_MOVES_MOST];
            const FirstPath *const before = (ply == 0u) ? EMBED_NULL : &path[ply - 1u];
            const GameOutcome verdict = first_verdict(&states[ply], idle, before);
            if ((verdict != GAME_RUNNING) || (ply == depth))
            {
                wins += (verdict == target) ? 1LL : 0LL;
                break;
            }
            const unsigned int count = game_chess.moves(&game_chess, &states[ply], moves);
            const GameMove *const move = &moves[first_drawn(&draw) % count];
            path[ply] = (FirstPath){.state = &states[ply], .before = before};
            idle = first_idle(&states[ply], move, idle);
            states[ply + 1u] = game_chess.applied(&game_chess, &states[ply], move);
        }
    }
    return exact_rational(wins, (long long)FIRST_TRIALS);
}

static void first_fraction_put(VerbaLinea *line, const ExactRational *value, unsigned int columns)
{
    char cell[128];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    exact_rational_put(&words, value);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

// how many moves of the first player keep a path to a win, and the ones that make it sure
static int first_moves_put(VerbaLinea *line, const GameState *state, unsigned int depth)
{
    GameMove moves[GAME_MOVES_MOST];
    int forced[GAME_MOVES_MOST] = {0};
    const ExactRational one = exact_rational(1LL, 1LL);
    const FirstPath path = {.state = state};
    const unsigned int count = game_chess.moves(&game_chess, state, moves);
    unsigned int kept = 0u;
    const char *between = "  moves that force the win outright (mass = 1): ";
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const GameState reached = game_chess.applied(&game_chess, state, &moves[at]);
        ExactRational mass = exact_rational(0LL, 1LL);
        ok = first_mass_added(&reached, GAME_WIN, depth - 1u, first_idle(state, &moves[at], 0u), &path, &one, &mass);
        kept += (mass.part.sign > 0) ? 1u : 0u;
        forced[at] = exact_rational_order(&mass, &one) == 0;
    }
    mmgr_line_put(line, "  P1 moves that retain a branch-to-win (truthy): ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, "; the rest prune every one (falsy)\n");
    int any = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (forced[at])
        {
            mmgr_line_put(line, between);
            game_chess.move_put(&game_chess, &moves[at], line);
            between = ", ";
            any = 1;
        }
    }
    mmgr_line_put(line, any ? "\n" : "");
    return ok;
}

// Both numbers of a position, and with `sampled` the second route on the first of them
static int first_position_put(VerbaLinea *line, const char *title, const GameState *state, unsigned int depth,
                              int sampled)
{
    const ExactRational one = exact_rational(1LL, 1LL);
    ExactRational first = exact_rational(0LL, 1LL);
    ExactRational second = exact_rational(0LL, 1LL);
    ExactRational apart;
    int ok = first_mass_added(state, GAME_WIN, depth, 0u, EMBED_NULL, &one, &first) &&
             first_mass_added(state, GAME_LOSS, depth, 0u, EMBED_NULL, &one, &second) &&
             exact_rational_difference(&first, &second, &apart);
    if (!ok)
    {
        return 0;
    }
    mmgr_line_ch(line, '\n');
    mmgr_line_put(line, title);
    mmgr_line_put(line, "   (depth=");
    mmgr_line_decimal(line, depth, 1u);
    mmgr_line_put(line, " plies)\n  windicator W(P1) = ");
    first_fraction_put(line, &first, 12u);
    mmgr_line_put(line, " W(P2) = ");
    first_fraction_put(line, &second, 12u);
    mmgr_line_put(line, "   signed W(P1)-W(P2) = ");
    exact_rational_put(line, &apart);
    mmgr_line_ch(line, '\n');
    if (sampled)
    {
        const ExactRational drawn = first_sampled(state, GAME_WIN, depth);
        ok = exact_rational_difference(&first, &drawn, &apart);
        mmgr_line_put(line, "  two routes on W(P1): enumerated = ");
        exact_rational_cut_put(line, &first, 6u);
        mmgr_line_put(line, ", sampled = ");
        exact_rational_cut_put(line, &drawn, 6u);
        mmgr_line_put(line, ", difference = ");
        exact_rational_cut_put(line, &apart, 6u);
        mmgr_line_put(line, "  (trials=");
        mmgr_line_decimal(line, FIRST_TRIALS, 1u);
        mmgr_line_put(line, " seed=0x");
        mmgr_line_hex(line, FIRST_SEED, 1u);
        mmgr_line_put(line, ")\n");
    }
    return ok && first_moves_put(line, state, depth);
}

static void first_bare_put(VerbaLinea *line)
{
    const GameState state = chess_from_rows(s_bare, GAME_PLAYER_ONE, 0u);
    mmgr_line_put(line, "\nBare kings: exact draw by insufficient material -- a game with NO first-move advantage\n"
                        "  tournament verdict = ");
    mmgr_line_put(line, game_outcome_name(first_verdict(&state, 0u, EMBED_NULL)));
    mmgr_line_put(line, ". Both windicators are 0 and the signed difference is 0\n");
}

// two times through a cycle of four plies, which brings the first position back the third time
static void first_repetition_put(VerbaLinea *line)
{
    GameState states[(2u * FIRST_CYCLE) + 1u];
    FirstPath path[(2u * FIRST_CYCLE) + 1u];
    states[0] = chess_from_rows(s_repeat, GAME_PLAYER_ONE, 0u);
    path[0] = (FirstPath){.state = &states[0]};
    for (unsigned int ply = 0u; ply < (2u * FIRST_CYCLE); ply += 1u)
    {
        const char *const text = s_cycle[ply % FIRST_CYCLE];
        // Explicit casts of a letter from a to h and a digit from 1 to 8
        const unsigned int from = ((unsigned int)(text[1] - '1') * CHESS_SIDE) + (unsigned int)(text[0] - 'a');
        const unsigned int to = ((unsigned int)(text[3] - '1') * CHESS_SIDE) + (unsigned int)(text[2] - 'a');
        const GameMove move = chess_move(from, to, CHESS_EMPTY);
        states[ply + 1u] = game_chess.applied(&game_chess, &states[ply], &move);
        path[ply + 1u] = (FirstPath){.state = &states[ply + 1u], .before = &path[ply]};
    }
    const GameState *const last = &states[2u * FIRST_CYCLE];
    mmgr_line_put(line, "\nThreefold repetition: the field's own rule makes a cyclic line finite\n"
                        "  start position seen ");
    mmgr_line_decimal(line, first_seen(&states[0], &path[2u * FIRST_CYCLE]), 1u);
    mmgr_line_put(line, " times after two cycles\n  engine verdict on the line: ");
    mmgr_line_put(line, game_outcome_name(game_chess.verdict(&game_chess, last)));
    mmgr_line_put(line, "\n  tournament verdict on the line: ");
    mmgr_line_put(line, game_outcome_name(first_verdict(last, 2u * FIRST_CYCLE, &path[2u * FIRST_CYCLE])));
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const GameState mate = chess_mate_in_one();
    const GameState rook = chess_from_rows(s_rook, GAME_PLAYER_ONE, 0u);
    game_rule_put(line, '=', FIRST_WIDTH);
    mmgr_line_put(line, "THE FIRST MOVE AS A WINNING-PATH WINDICATOR\n");
    game_rule_put(line, '=', FIRST_WIDTH);
    first_bare_put(line);
    first_repetition_put(line);
    if (!first_position_put(line, "MATE IN ONE -- the mover forces a win, the other side has no winning path", &mate,
                            3u, 1) ||
        !first_position_put(line, "K+R vs K -- max moves prune every branch-to-win", &rook, 4u, 0))
    {
        mmgr_line_put(line, "  a number passed the width of the exact integer\n");
        return 1;
    }
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', FIRST_WIDTH);
    mmgr_line_put(line, "The theorem, and the open work\n");
    game_rule_put(line, '=', FIRST_WIDTH);
    mmgr_line_put(line,
                  "The value of the move is V(side to move) - V(if the other side moved). It is POSITIVE where\n"
                  "a tempo helps and NEGATIVE in zugzwang, where being forced to move loses -- so first-move\n"
                  "advantage is a property measured per position instead of a constant. The windicator is the\n"
                  "instrument. Proving the sign for a whole ending is an exact retrograde solve over the\n"
                  "coalesced position graph -- a repetition-aware tablebase -- which is named in the workbook as\n"
                  "the open work and is not folded into a number here. Bare kings above is the tractable control\n"
                  "where the answer is exact and the advantage is zero.\n");
    return 0;
}
