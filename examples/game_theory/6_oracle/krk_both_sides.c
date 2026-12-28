// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-6-004
//
// The exact solution plays both sides of king and rook against king to a real win and a real loss.
//
//   Usage:  examples/game_theory/build_game_theory.sh krk_both_sides
//
// The table of the example before this one gives a value for each position. This one makes the table move. It solves
// the ending for the result and for the distance to mate. It then plays a game out for both sides. The winner takes the
// move with the least distance, and the loser the one with the most.
//
// The length of that game must equal the distance of
// the solution. The value of a position and a game from it are two routes to one number, and that is the check.
//
// This ending closes. It is a win for the rook's side, it has no pawn and no promotion, and every line stays in it
// until the mate. The moves come from the game itself. This tree has no corpus of games that people played, and a
// comparison with people would need one.
//
// Every number is a whole one. The result is 2, 1 or 0, and a distance is a count of plies. With no pawn on it a board
// has eight symmetries, and the table holds one position for each eight.
#include "platform/platform.h"

#include "../game_chess.h"

#define KRK_PLACE platform_place_g_program_owner
#define KRK_WIDTH 78u
#define KRK_SYMMETRIES 8u
#define KRK_PIECES 3u
// the places of the table: the white king, the rook, the black king, and the side to move
#define KRK_PLACES (CHESS_SQUARES * CHESS_SQUARES * CHESS_SQUARES * 2u)
#define KRK_MOVES_MOST 200u
// a child with bare kings, which is a draw
#define KRK_BARE 0xFFFFFFFFu

// the value of a position to the side that moves. The two last are a place with no position and an open one
typedef enum
{
    KRK_LOSS = 0,
    KRK_DRAW,
    KRK_WIN,
    KRK_NONE,
    KRK_OPEN
} KrkValue;

// The value and the distance of each place, and the children of each place from firsts[at] to below firsts[at + 1]
typedef struct
{
    unsigned char *values;
    unsigned char *distances;
    unsigned int *firsts;
    unsigned int *children;
} KrkTable;

static const char *const s_shape[CHESS_SIDE] = {"....k...", "........", "........", "........",
                                                "........", "........", "........", "R...K..."};

// the table of 500,000 places, and some children for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

static KrkValue krk_turned(KrkValue value)
{
    return (value == KRK_WIN) ? KRK_LOSS : ((value == KRK_LOSS) ? KRK_WIN : value);
}

// a square under one of the eight symmetries: four turns, and the same with the board turned over
static unsigned int krk_mapped(unsigned int square, unsigned int symmetry)
{
    const unsigned int last = CHESS_SIDE - 1u;
    const unsigned int row = square / CHESS_SIDE;
    const unsigned int column = square % CHESS_SIDE;
    const unsigned int rows[KRK_SYMMETRIES] = {row, column,     last - row, last - column,
                                               row, last - row, column,     last - column};
    const unsigned int columns[KRK_SYMMETRIES] = {column,        last - row, last - column, row,
                                                  last - column, column,     row,           last - row};
    return (rows[symmetry] * CHESS_SIDE) + columns[symmetry];
}

// The place of the least of the eight positions, which stands for all of them. A symmetry does not change the side
static unsigned int krk_least(const unsigned int squares[KRK_PIECES], GameMover side)
{
    unsigned int least = KRK_PLACES;
    for (unsigned int symmetry = 0u; symmetry < KRK_SYMMETRIES; symmetry += 1u)
    {
        unsigned int place = 0u;
        for (unsigned int piece = 0u; piece < KRK_PIECES; piece += 1u)
        {
            place = (place * CHESS_SQUARES) + krk_mapped(squares[piece], symmetry);
        }
        place = (place * 2u) + ((side == GAME_PLAYER_ONE) ? 0u : 1u);
        least = (place < least) ? place : least;
    }
    return least;
}

// the place of a position, or KRK_BARE where it has no rook
static unsigned int krk_place(const GameState *state)
{
    unsigned int squares[KRK_PIECES] = {0u, CHESS_SQUARES, 0u};
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        const int piece = chess_piece(state, square);
        squares[0] = (piece == CHESS_KING) ? square : squares[0];
        squares[1] = (piece == CHESS_ROOK) ? square : squares[1];
        squares[2] = (piece == -CHESS_KING) ? square : squares[2];
    }
    return (squares[1] == CHESS_SQUARES) ? KRK_BARE : krk_least(squares, chess_side(state));
}

// The position of a place. 1, or 0 where it is not the one that stands for its eight, or not a legal one
static int krk_state(unsigned int place, GameState *state)
{
    static const char *const empty[CHESS_SIDE] = {"........", "........", "........", "........",
                                                  "........", "........", "........", "........"};
    const GameMover side = ((place % 2u) == 0u) ? GAME_PLAYER_ONE : GAME_PLAYER_TWO;
    const unsigned int squares[KRK_PIECES] = {place / (2u * CHESS_SQUARES * CHESS_SQUARES),
                                              (place / (2u * CHESS_SQUARES)) % CHESS_SQUARES,
                                              (place / 2u) % CHESS_SQUARES};
    // Explicit casts of a row or a column
    const int rows = (int)(squares[0] / CHESS_SIDE) - (int)(squares[2] / CHESS_SIDE);
    const int columns = (int)(squares[0] % CHESS_SIDE) - (int)(squares[2] % CHESS_SIDE);
    const int near = (rows >= -1) && (rows <= 1) && (columns >= -1) && (columns <= 1);
    if (near || (squares[1] == squares[0]) || (squares[1] == squares[2]) || (krk_least(squares, side) != place))
    {
        return 0;
    }
    *state = chess_from_rows(empty, side, 0u);
    chess_piece_set(state, squares[0], CHESS_KING);
    chess_piece_set(state, squares[1], CHESS_ROOK);
    chess_piece_set(state, squares[2], -CHESS_KING);
    // no position has the side that just moved in check
    return !chess_in_check(state, (side == GAME_PLAYER_ONE) ? GAME_PLAYER_TWO : GAME_PLAYER_ONE);
}

// The value of each place with no move and the children of the others. The first walk has no cell for the children and
// counts them. The answer is how many positions stand for the ending
static unsigned int krk_walked(KrkTable *table)
{
    unsigned int positions = 0u;
    unsigned int held = 0u;
    for (unsigned int place = 0u; place < KRK_PLACES; place += 1u)
    {
        GameMove moves[GAME_MOVES_MOST];
        GameState state;
        table->firsts[place] = held;
        table->values[place] = KRK_NONE;
        if (!krk_state(place, &state))
        {
            continue;
        }
        const unsigned int count = game_chess.moves(&game_chess, &state, moves);
        table->values[place] = (count != 0u)
                                   ? KRK_OPEN
                                   : (unsigned char)(chess_in_check(&state, chess_side(&state)) ? KRK_LOSS : KRK_DRAW);
        for (unsigned int at = 0u; (table->children != EMBED_NULL) && (at < count); at += 1u)
        {
            const GameState reached = game_chess.applied(&game_chess, &state, &moves[at]);
            table->children[held + at] = krk_place(&reached);
        }
        held += count;
        positions += 1u;
    }
    table->firsts[KRK_PLACES] = held;
    return positions;
}

// The value and the distance of a place from its children as they are now. 1 where that changed one of them. A place
// with an open child and no win waits, and so does one with a draw
static int krk_settled(KrkTable *table, unsigned int place)
{
    unsigned int least = 0u;
    unsigned int most = 0u;
    int won = 0;
    int waits = 0;
    for (unsigned int at = table->firsts[place]; at < table->firsts[place + 1u]; at += 1u)
    {
        const unsigned int child = table->children[at];
        // Explicit cast of a value that the table holds
        const KrkValue value = (child == KRK_BARE) ? KRK_DRAW : (KrkValue)table->values[child];
        const unsigned int distance = (child == KRK_BARE) ? 0u : table->distances[child];
        if (value == KRK_LOSS)
        {
            least = (!won || (distance < least)) ? distance : least;
            won = 1;
        }
        most = ((value == KRK_WIN) && (distance > most)) ? distance : most;
        waits = waits || (value == KRK_OPEN) || (value == KRK_DRAW);
    }
    if (!won && waits)
    {
        return 0;
    }
    // Explicit casts: the longest mate of the ending is 32 plies
    const unsigned char value = (unsigned char)(won ? KRK_WIN : KRK_LOSS);
    const unsigned char distance = (unsigned char)(1u + (won ? least : most));
    const int changed = (table->values[place] != value) || (table->distances[place] != distance);
    table->values[place] = value;
    table->distances[place] = distance;
    return changed;
}

// The table in cells that last to the end of the program. 1, or 0 where the pool cannot meet them
static int krk_solved(VerbaLinea *line, KrkTable *table)
{
    const unsigned long long started = platform_clock_ns();
    // Each cell is of one size that the ending gives, and the program reads it to its end: the persistent tier
    table->values = (unsigned char *)platform_cell_cleared(KRK_PLACES, 1u, KRK_PLACE, PLATFORM_TIER_PERSISTENT);
    table->distances = (unsigned char *)platform_cell_cleared(KRK_PLACES, 1u, KRK_PLACE, PLATFORM_TIER_PERSISTENT);
    table->firsts = (unsigned int *)platform_cell_cleared(KRK_PLACES + 1ULL, EMBED_SIZEOF(unsigned int), KRK_PLACE,
                                                          PLATFORM_TIER_PERSISTENT);
    if ((table->values == EMBED_NULL) || (table->distances == EMBED_NULL) || (table->firsts == EMBED_NULL))
    {
        return 0;
    }
    const unsigned int positions = krk_walked(table);
    table->children = (unsigned int *)platform_cell_cleared(table->firsts[KRK_PLACES], EMBED_SIZEOF(unsigned int),
                                                            KRK_PLACE, PLATFORM_TIER_PERSISTENT);
    if (table->children == EMBED_NULL)
    {
        return 0;
    }
    (void)krk_walked(table);
    mmgr_line_put(line, "  K+R vs K symmetry classes: ");
    mmgr_line_decimal(line, positions, 1u);
    mmgr_line_put(line, ", built in ");
    mmgr_line_fixed(line, (double)(platform_clock_ns() - started) / 1e9, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s\n");
    unsigned int passes = 0u;
    int changed = 1;
    while (changed)
    {
        changed = 0;
        passes += 1u;
        for (unsigned int place = 0u; place < KRK_PLACES; place += 1u)
        {
            const int here = (table->firsts[place + 1u] != table->firsts[place]) && krk_settled(table, place);
            changed = changed || here;
        }
    }
    for (unsigned int place = 0u; place < KRK_PLACES; place += 1u)
    {
        table->values[place] = (table->values[place] == KRK_OPEN) ? (unsigned char)KRK_DRAW : table->values[place];
    }
    mmgr_line_put(line, "  solved to fixed point in ");
    mmgr_line_decimal(line, passes, 1u);
    mmgr_line_put(line, " passes, ");
    mmgr_line_fixed(line, (double)(platform_clock_ns() - started) / 1e9, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s total\n");
    return 1;
}

// The move of the solution: the win that comes soonest, else a draw, else the loss that comes last. The first of two
// equal moves stays
static GameMove krk_chosen(const KrkTable *table, const GameState *state)
{
    GameMove moves[GAME_MOVES_MOST];
    const unsigned int count = game_chess.moves(&game_chess, state, moves);
    unsigned int best = 0u;
    unsigned int best_distance = 0u;
    KrkValue best_reply = KRK_LOSS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const GameState reached = game_chess.applied(&game_chess, state, &moves[at]);
        const unsigned int place = krk_place(&reached);
        // Explicit cast of a value that the table holds
        const KrkValue reply = krk_turned((place == KRK_BARE) ? KRK_DRAW : (KrkValue)table->values[place]);
        const unsigned int distance = (place == KRK_BARE) ? 0u : table->distances[place];
        const int sooner = (reply == KRK_WIN) && (distance < best_distance);
        const int later = (reply == KRK_LOSS) && (distance > best_distance);
        if ((at == 0u) || (reply > best_reply) || ((reply == best_reply) && (sooner || later)))
        {
            best = at;
            best_reply = reply;
            best_distance = distance;
        }
    }
    return moves[best];
}

// A game from the shape with the side `side` to move, for both sides by the solution. 1 where its length and its end
// are those of the table
static int krk_game_put(VerbaLinea *line, const KrkTable *table, const char *title, GameMover side)
{
    static const char *const names[] = {"loss", "draw", "win"};
    GameState state = chess_from_rows(s_shape, side, 0u);
    GameMove played[KRK_MOVES_MOST];
    const unsigned int start = krk_place(&state);
    unsigned int count = 0u;
    while ((count < KRK_MOVES_MOST) && (game_chess.verdict(&game_chess, &state) == GAME_RUNNING) &&
           (krk_place(&state) != KRK_BARE))
    {
        played[count] = krk_chosen(table, &state);
        state = game_chess.applied(&game_chess, &state, &played[count]);
        count += 1u;
    }
    const GameOutcome verdict = game_chess.verdict(&game_chess, &state);
    const int decisive = table->values[start] != KRK_DRAW;
    const int passed =
        decisive ? ((count == table->distances[start]) && (verdict != GAME_RUNNING)) : (verdict == GAME_DRAW);
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, title);
    mmgr_line_put(line, ": exact value = ");
    mmgr_line_put(line, names[table->values[start]]);
    mmgr_line_put(line, ", distance to mate = ");
    mmgr_line_decimal(line, table->distances[start], 1u);
    mmgr_line_put(line, " plies\n    played out ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " plies, terminal verdict = ");
    mmgr_line_put(line, game_outcome_name(verdict));
    mmgr_line_put(line, ", played length equals the solve: ");
    mmgr_line_put(line, passed ? "PASS\n    moveset: " : "FAIL\n    moveset: ");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : " ");
        game_chess.move_put(&game_chess, &played[at], line);
    }
    mmgr_line_ch(line, '\n');
    return passed;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    KrkTable table = {0};
    game_rule_put(line, '=', KRK_WIDTH);
    mmgr_line_put(line, "THE EXACT PREDICTOR PLAYS BOTH SIDES OF K+R vs K TO A REAL RESULT\n");
    game_rule_put(line, '=', KRK_WIDTH);
    if (!krk_solved(line, &table))
    {
        mmgr_line_put(line, "  the pool cannot hold the table\n");
        return 1;
    }
    const int won = krk_game_put(line, &table, "rook side to move", GAME_PLAYER_ONE);
    const int lost = krk_game_put(line, &table, "bare-king side to move", GAME_PLAYER_TWO);
    mmgr_line_put(line, (won && lost)
                            ? "\n  check: both played-out games reach the solved result in the solved distance\n"
                            : "\n  check: MISMATCH -- see FAIL\n");
    mmgr_line_put(line,
                  "  The moveset is the game the exact predictor plays as both sides, and it mates in exactly\n"
                  "  the distance the static solve reported -- the value and the played game agreeing is the\n"
                  "  two-route check. A win for the rook's side is a loss for the bare king: one decisive game.\n");
    return 0;
}
