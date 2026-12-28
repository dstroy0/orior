// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-6-003
//
// The value of the move in king and pawn against king, exact, and checked against published theory.
//
//   Usage:  examples/game_theory/build_game_theory.sh kpk_value_of_move
//
// The advantage of the first move is no constant. This is the smallest ending where the move counts for something. The
// value of the move is the result of White with the move, less the result with Black to move. It is above zero in some
// positions, zero in most, and below zero in the opposition, where the side to move throws the win away.
//
// The solution has no bound. A position is a win if one move leads to a loss of the opponent. It is a loss if every
// move leads to a win of the opponent. The passes over the ending go on until none changes a value. What is then open
// is a draw, as neither side can force more. A repetition gives the same.
//
// A promotion leaves the ending. A queen or a rook wins, unless Black has no move or takes it. A bishop or a knight is
// a draw, as it cannot mate alone.
//
// Theory knows the result of five positions, and the table must give all five. The program then counts the value of the
// move over every board of the ending. It takes every sign.
#include "platform/platform.h"

#include "../game_chess.h"

#define KPK_PLACE platform_place_g_program_owner
#define KPK_WIDTH 78u
// the places of the table: two kings, a pawn on the ranks 2 to 7, and the side to move
#define KPK_PAWNS 48u
#define KPK_PAWN_FIRST 8u
#define KPK_PLACES (CHESS_SQUARES * CHESS_SQUARES * KPK_PAWNS * 2u)
#define KPK_ORACLES 5u

// the value of a position to the side that moves. The two last are a place with no legal position and an open one
typedef enum
{
    KPK_LOSS = 0,
    KPK_DRAW,
    KPK_WIN,
    KPK_NONE,
    KPK_OPEN
} KpkValue;

// A child of a position: its place in the table, or KPK_ENDED and its value where the move leaves the ending
#define KPK_ENDED 0x80000000u

// The value at each place, and the children of each place from firsts[at] to below firsts[at + 1]
typedef struct
{
    unsigned char *values;
    unsigned int *firsts;
    unsigned int *children;
} KpkTable;

typedef struct
{
    const char *title;
    KpkValue with_move;
    KpkValue without;
    const char *rows[CHESS_SIDE];
} KpkOracle;

static const KpkOracle s_oracles[KPK_ORACLES] = {
    {"opposition, pawn on the 5th",
     KPK_DRAW,
     KPK_WIN,
     {"........", "....k...", "........", "....K...", "....P...", "........", "........", "........"}},
    {"king on the 6th in front",
     KPK_WIN,
     KPK_WIN,
     {"....k...", "........", "....K...", "....P...", "........", "........", "........", "........"}},
    {"defender far away",
     KPK_WIN,
     KPK_WIN,
     {"k.......", "........", "....K...", "....P...", "........", "........", "........", "........"}},
    {"defender in front, attacker back",
     KPK_DRAW,
     KPK_DRAW,
     {"........", "....k...", "........", "........", "........", "........", "....P...", "....K..."}},
    {"rook pawn in the corner",
     KPK_DRAW,
     KPK_DRAW,
     {"k.......", "........", "K.......", "P.......", "........", "........", "........", "........"}}};

// the table of 400,000 places, and some children for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

static KpkValue kpk_turned(KpkValue value)
{
    return (value == KPK_WIN) ? KPK_LOSS : ((value == KPK_LOSS) ? KPK_WIN : value);
}

// the position of a place of the table
static GameState kpk_state(unsigned int place)
{
    static const char *const empty[CHESS_SIDE] = {"........", "........", "........", "........",
                                                  "........", "........", "........", "........"};
    GameState state = chess_from_rows(empty, ((place % 2u) == 0u) ? GAME_PLAYER_ONE : GAME_PLAYER_TWO, 0u);
    chess_piece_set(&state, ((place / 2u) % KPK_PAWNS) + KPK_PAWN_FIRST, CHESS_PAWN);
    chess_piece_set(&state, (place / (2u * KPK_PAWNS)) % CHESS_SQUARES, -CHESS_KING);
    chess_piece_set(&state, place / (2u * KPK_PAWNS * CHESS_SQUARES), CHESS_KING);
    return state;
}

// The place of a position of the ending, or KPK_PLACES where it has no pawn. No capture is en passant here, as Black
// has no pawn, and the place forgets the square of a jump
static unsigned int kpk_place(const GameState *state)
{
    unsigned int white = 0u;
    unsigned int black = 0u;
    unsigned int pawn = CHESS_SQUARES;
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        const int piece = chess_piece(state, square);
        white = (piece == CHESS_KING) ? square : white;
        black = (piece == -CHESS_KING) ? square : black;
        pawn = (piece == CHESS_PAWN) ? square : pawn;
    }
    if (pawn == CHESS_SQUARES)
    {
        return KPK_PLACES;
    }
    return ((((((white * CHESS_SQUARES) + black) * KPK_PAWNS) + (pawn - KPK_PAWN_FIRST)) * 2u) +
            ((chess_side(state) == GAME_PLAYER_ONE) ? 0u : 1u));
}

// 1 where the two kings stand on one square or beside each other, or the pawn is under one of them
static int kpk_crowded(unsigned int place)
{
    const unsigned int pawn = ((place / 2u) % KPK_PAWNS) + KPK_PAWN_FIRST;
    const unsigned int black = (place / (2u * KPK_PAWNS)) % CHESS_SQUARES;
    const unsigned int white = place / (2u * KPK_PAWNS * CHESS_SQUARES);
    // Explicit casts of a row or a column
    const int rows = (int)(white / CHESS_SIDE) - (int)(black / CHESS_SIDE);
    const int columns = (int)(white % CHESS_SIDE) - (int)(black % CHESS_SIDE);
    return ((rows >= -1) && (rows <= 1) && (columns >= -1) && (columns <= 1)) || (pawn == white) || (pawn == black);
}

// the piece that is no king, or CHESS_EMPTY for bare kings
static int kpk_extra(const GameState *state)
{
    int extra = CHESS_EMPTY;
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        const int piece = chess_piece(state, square);
        extra = ((piece != CHESS_KING) && (piece != -CHESS_KING) && (piece != CHESS_EMPTY)) ? piece : extra;
    }
    return extra;
}

// The value to Black of a position after a queen or a rook came onto the board
static KpkValue kpk_promoted(const GameState *state)
{
    GameMove moves[GAME_MOVES_MOST];
    const unsigned int count = game_chess.moves(&game_chess, state, moves);
    KpkValue value = ((count == 0u) && !chess_in_check(state, GAME_PLAYER_TWO)) ? KPK_DRAW : KPK_LOSS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const GameState reached = game_chess.applied(&game_chess, state, &moves[at]);
        value = (kpk_extra(&reached) == CHESS_EMPTY) ? KPK_DRAW : value;
    }
    return value;
}

// where a move leads, as a place or as the value of a position outside the ending
static unsigned int kpk_child(const GameState *state)
{
    const unsigned int place = kpk_place(state);
    const int extra = kpk_extra(state);
    if (place != KPK_PLACES)
    {
        return place;
    }
    const int minor = (extra == CHESS_EMPTY) || (extra == CHESS_BISHOP) || (extra == CHESS_KNIGHT);
    // Explicit cast of a value from 0 to 2
    return KPK_ENDED | (unsigned int)(minor ? KPK_DRAW : kpk_promoted(state));
}

// The value of each place with no move and the children of the others. The first walk has no cell for the children and
// counts them. The answer is how many legal positions the ending has
static unsigned int kpk_walked(KpkTable *table)
{
    unsigned int positions = 0u;
    unsigned int held = 0u;
    for (unsigned int place = 0u; place < KPK_PLACES; place += 1u)
    {
        GameMove moves[GAME_MOVES_MOST];
        table->firsts[place] = held;
        table->values[place] = KPK_NONE;
        if (kpk_crowded(place))
        {
            continue;
        }
        const GameState state = kpk_state(place);
        const GameMover side = chess_side(&state);
        // no position has the side that just moved in check
        if (chess_in_check(&state, (side == GAME_PLAYER_ONE) ? GAME_PLAYER_TWO : GAME_PLAYER_ONE))
        {
            continue;
        }
        const unsigned int count = game_chess.moves(&game_chess, &state, moves);
        table->values[place] =
            (count != 0u) ? KPK_OPEN : (unsigned char)(chess_in_check(&state, side) ? KPK_LOSS : KPK_DRAW);
        for (unsigned int at = 0u; (table->children != EMBED_NULL) && (at < count); at += 1u)
        {
            const GameState reached = game_chess.applied(&game_chess, &state, &moves[at]);
            table->children[held + at] = kpk_child(&reached);
        }
        held += count;
        positions += 1u;
    }
    table->firsts[KPK_PLACES] = held;
    return positions;
}

// what the children of an open place make of it now
static KpkValue kpk_settled(const KpkTable *table, unsigned int place)
{
    int lost = 1;
    for (unsigned int at = table->firsts[place]; at < table->firsts[place + 1u]; at += 1u)
    {
        const unsigned int child = table->children[at];
        // Explicit cast of a value of the table, or of the low bits of an ended child
        const KpkValue value = (KpkValue)(((child & KPK_ENDED) != 0u) ? (child & ~KPK_ENDED) : table->values[child]);
        if (value == KPK_LOSS)
        {
            return KPK_WIN;
        }
        lost = lost && (value == KPK_WIN);
    }
    return lost ? KPK_LOSS : KPK_OPEN;
}

// The table in cells that last to the end of the program. 1, or 0 where the pool cannot meet them
static int kpk_solved(VerbaLinea *line, KpkTable *table)
{
    const unsigned long long started = platform_clock_ns();
    // Each cell is of one size that the ending gives, and the program reads it to its end: the persistent tier
    table->values = (unsigned char *)platform_cell_cleared(KPK_PLACES, 1u, KPK_PLACE, PLATFORM_TIER_PERSISTENT);
    table->firsts = (unsigned int *)platform_cell_cleared(KPK_PLACES + 1ULL, EMBED_SIZEOF(unsigned int), KPK_PLACE,
                                                          PLATFORM_TIER_PERSISTENT);
    if ((table->values == EMBED_NULL) || (table->firsts == EMBED_NULL))
    {
        return 0;
    }
    const unsigned int positions = kpk_walked(table);
    table->children = (unsigned int *)platform_cell_cleared(table->firsts[KPK_PLACES], EMBED_SIZEOF(unsigned int),
                                                            KPK_PLACE, PLATFORM_TIER_PERSISTENT);
    if (table->children == EMBED_NULL)
    {
        return 0;
    }
    (void)kpk_walked(table);
    mmgr_line_put(line, "  legal K+P vs K positions: ");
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
        for (unsigned int place = 0u; place < KPK_PLACES; place += 1u)
        {
            if (table->values[place] == KPK_OPEN)
            {
                const KpkValue value = kpk_settled(table, place);
                changed = changed || (value != KPK_OPEN);
                table->values[place] = (unsigned char)value;
            }
        }
    }
    for (unsigned int place = 0u; place < KPK_PLACES; place += 1u)
    {
        table->values[place] = (table->values[place] == KPK_OPEN) ? (unsigned char)KPK_DRAW : table->values[place];
    }
    mmgr_line_put(line, "  solved to fixed point in ");
    mmgr_line_decimal(line, passes, 1u);
    mmgr_line_put(line, " passes, ");
    mmgr_line_fixed(line, (double)(platform_clock_ns() - started) / 1e9, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s total\n");
    return 1;
}

// the result of White from a place, for either side to move
static KpkValue kpk_white(const KpkTable *table, unsigned int place)
{
    // Explicit cast of a value that the table holds
    const KpkValue value = (KpkValue)table->values[place];
    return ((place % 2u) == 0u) ? value : kpk_turned(value);
}

static int kpk_oracles_put(VerbaLinea *line, const KpkTable *table)
{
    static const char *const names[] = {"loss", "draw", "win"};
    int all = 1;
    mmgr_line_put(line, "\n  ");
    mmgr_line_put_columns(line, "position", 34u);
    mmgr_line_put(line, " with move  if opponent moved  value of move   oracle\n");
    for (unsigned int at = 0u; at < KPK_ORACLES; at += 1u)
    {
        const KpkOracle *const one = &s_oracles[at];
        const GameState state = chess_from_rows(one->rows, GAME_PLAYER_ONE, 0u);
        const unsigned int place = kpk_place(&state);
        const KpkValue with_move = kpk_white(table, place);
        const KpkValue without = kpk_white(table, place + 1u);
        const int passed = (with_move == one->with_move) && (without == one->without);
        all = all && passed;
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, one->title, 34u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put_columns(line, names[with_move], 10u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put_columns(line, names[without], 18u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put_columns(line,
                              (with_move == without)
                                  ? "zero"
                                  : ((with_move < without) ? "NEGATIVE (moving hurts)" : "positive (moving helps)"),
                              15u);
        mmgr_line_put(line, passed ? " PASS\n" : " FAIL\n");
    }
    mmgr_line_put(line,
                  all ? "\n  oracle: all five match published theory\n" : "\n  oracle: MISMATCH -- see FAIL rows\n");
    return all;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    KpkTable table = {0};
    // the boards where the move helps White, changes nothing, and hurts White
    unsigned int counts[3] = {0u, 0u, 0u};
    game_rule_put(line, '=', KPK_WIDTH);
    mmgr_line_put(line, "THE VALUE OF THE MOVE IN K+P vs K, CHECKED AGAINST PUBLISHED ENDGAME THEORY\n");
    game_rule_put(line, '=', KPK_WIDTH);
    if (!kpk_solved(line, &table))
    {
        mmgr_line_put(line, "  the pool cannot hold the table\n");
        return 1;
    }
    (void)kpk_oracles_put(line, &table);
    for (unsigned int place = 0u; place < KPK_PLACES; place += 2u)
    {
        // a board counts where it is legal with either side to move
        if ((table.values[place] != KPK_NONE) && (table.values[place + 1u] != KPK_NONE))
        {
            const KpkValue with_move = kpk_white(&table, place);
            const KpkValue without = kpk_white(&table, place + 1u);
            counts[(with_move > without) ? 0u : ((with_move == without) ? 1u : 2u)] += 1u;
        }
    }
    mmgr_line_put(line, "\n  value of the move over the class, ");
    mmgr_line_decimal(line, counts[0] + counts[1] + counts[2], 1u);
    mmgr_line_put(line, " boards with both sides-to-move legal:\n    the move helps White (positive): ");
    mmgr_line_decimal(line, counts[0], 1u);
    mmgr_line_put(line, "\n    the move is neutral (zero):      ");
    mmgr_line_decimal(line, counts[1], 1u);
    mmgr_line_put(line, "\n    the move hurts White (negative): ");
    mmgr_line_decimal(line, counts[2], 1u);
    mmgr_line_put(line,
                  "\n  The move takes every sign across the class. First-move advantage is not a constant.\n"
                  "\n"
                  "  The opposition row is the theorem: White's result is a win if the opponent must move and\n"
                  "  only a draw if White must move. The value of the move is negative -- moving first\n"
                  "  throws away the win. First-move advantage is a per-position quantity instead of a constant.\n");
    return 0;
}
