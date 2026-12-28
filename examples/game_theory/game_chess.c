// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_chess.c: the moves of each piece, and the test that the king of the mover lives through them
#include "game_chess.h"

// The bytes of a position past its squares: the side, the rights, and one more than the square that a pawn jumped over
#define CHESS_SIDE_BYTE 64u
#define CHESS_RIGHTS_BYTE 65u
#define CHESS_PASSING_BYTE 66u
// the columns of the king and of the rook after they castle, and of the rooks before
#define CHESS_KING_COLUMN 4u
#define CHESS_RAYS 4u
#define CHESS_STEPS 8u

typedef struct
{
    int row;
    int column;
} ChessStep;

// the moves that go out, in the order of the generator
typedef struct
{
    GameMove *moves;
    unsigned int count;
} ChessMoves;

static const ChessStep s_knight[CHESS_STEPS] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
static const ChessStep s_king[CHESS_STEPS] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
// the rays of a bishop and then those of a rook. A queen has both
static const ChessStep s_rays[2u * CHESS_RAYS] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static const ChessPiece s_promotions[4] = {CHESS_QUEEN, CHESS_ROOK, CHESS_BISHOP, CHESS_KNIGHT};
static const char s_letters[] = ".PNBRQK";

const char *const chess_opening[CHESS_SIDE] = {"rnbqkbnr", "pppppppp", "........", "........",
                                               "........", "........", "PPPPPPPP", "RNBQKBNR"};

int chess_piece(const GameState *state, unsigned int square)
{
    // Explicit cast of a byte that chess_piece_set wrote from a value from -6 to 6
    return (int)(signed char)state->bytes[square];
}

void chess_piece_set(GameState *state, unsigned int square, int piece)
{
    state->bytes[square] = (unsigned char)(signed char)piece;
}

GameMover chess_side(const GameState *state)
{
    return (state->bytes[CHESS_SIDE_BYTE] == 0u) ? GAME_PLAYER_ONE : GAME_PLAYER_TWO;
}

static GameMover chess_other(GameMover side)
{
    return (side == GAME_PLAYER_ONE) ? GAME_PLAYER_TWO : GAME_PLAYER_ONE;
}

static int chess_abs(int value)
{
    return (value < 0) ? -value : value;
}

// 1 where the piece is of the player
static int chess_of(int piece, GameMover side)
{
    return (side == GAME_PLAYER_ONE) ? (piece > 0) : (piece < 0);
}

// the square at a row and a column, or CHESS_SQUARES where they are off the board
static unsigned int chess_square(int row, int column)
{
    const int on = (row >= 0) && (row < (int)CHESS_SIDE) && (column >= 0) && (column < (int)CHESS_SIDE);
    return on ? (unsigned int)((row * (int)CHESS_SIDE) + column) : CHESS_SQUARES;
}

GameMove chess_move(unsigned int from, unsigned int to, ChessPiece promotion)
{
    // Explicit casts of two squares and a piece
    return (GameMove){.count = 3u, .bytes = {(unsigned char)from, (unsigned char)to, (unsigned char)promotion}};
}

GameState chess_from_rows(const char *const rows[CHESS_SIDE], GameMover side, unsigned int rights)
{
    GameState state = {{0u}};
    for (unsigned int at = 0u; at < CHESS_SQUARES; at += 1u)
    {
        const char letter = rows[CHESS_SIDE - 1u - (at / CHESS_SIDE)][at % CHESS_SIDE];
        for (int kind = CHESS_PAWN; kind <= CHESS_KING; kind += 1)
        {
            // a small letter has one bit more than its capital
            const int same = (letter | 0x20) == (s_letters[kind] | 0x20);
            if (same)
            {
                chess_piece_set(&state, at, (letter == s_letters[kind]) ? kind : -kind);
            }
        }
    }
    state.bytes[CHESS_SIDE_BYTE] = (side == GAME_PLAYER_ONE) ? 0u : 1u;
    state.bytes[CHESS_RIGHTS_BYTE] = (unsigned char)rights;
    return state;
}

GameState chess_mate_in_one(void)
{
    static const char *const rows[CHESS_SIDE] = {"......k.", ".....ppp", "........", "........",
                                                 "........", "........", ".....PPP", "....R.K."};
    return chess_from_rows(rows, GAME_PLAYER_ONE, 0u);
}

// 1 where a piece of `side` and of the kind `kind` stands one of the steps from the square
static int chess_stepped(const GameState *state, unsigned int square, GameMover side, const ChessStep *steps, int kind)
{
    int found = 0;
    for (unsigned int at = 0u; at < CHESS_STEPS; at += 1u)
    {
        const unsigned int there =
            chess_square((int)(square / CHESS_SIDE) + steps[at].row, (int)(square % CHESS_SIDE) + steps[at].column);
        const int piece = (there != CHESS_SQUARES) ? chess_piece(state, there) : 0;
        found = found || (chess_of(piece, side) && (chess_abs(piece) == kind));
    }
    return found;
}

// 1 where `side` attacks the square, by a look out from the square itself
static int chess_attacked(const GameState *state, unsigned int square, GameMover side)
{
    const int row = (int)(square / CHESS_SIDE);
    const int column = (int)(square % CHESS_SIDE);
    // a pawn attacks forward, and from the square it stands behind
    const int behind = (side == GAME_PLAYER_ONE) ? -1 : 1;
    for (int aside = -1; aside <= 1; aside += 2)
    {
        const unsigned int there = chess_square(row + behind, column + aside);
        const int piece = (there != CHESS_SQUARES) ? chess_piece(state, there) : 0;
        if (chess_of(piece, side) && (chess_abs(piece) == CHESS_PAWN))
        {
            return 1;
        }
    }
    if (chess_stepped(state, square, side, s_knight, CHESS_KNIGHT) ||
        chess_stepped(state, square, side, s_king, CHESS_KING))
    {
        return 1;
    }
    for (unsigned int ray = 0u; ray < (2u * CHESS_RAYS); ray += 1u)
    {
        const int slider = (ray < CHESS_RAYS) ? CHESS_BISHOP : CHESS_ROOK;
        int piece = 0;
        for (int distance = 1; piece == 0; distance += 1)
        {
            const unsigned int there =
                chess_square(row + (s_rays[ray].row * distance), column + (s_rays[ray].column * distance));
            if (there == CHESS_SQUARES)
            {
                break;
            }
            piece = chess_piece(state, there);
        }
        if (chess_of(piece, side) && ((chess_abs(piece) == slider) || (chess_abs(piece) == CHESS_QUEEN)))
        {
            return 1;
        }
    }
    return 0;
}

int chess_in_check(const GameState *state, GameMover side)
{
    const int king = (side == GAME_PLAYER_ONE) ? CHESS_KING : -CHESS_KING;
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        if (chess_piece(state, square) == king)
        {
            return chess_attacked(state, square, chess_other(side));
        }
    }
    return 0;
}

static void chess_added(ChessMoves *out, unsigned int from, unsigned int to, ChessPiece promotion)
{
    out->moves[out->count] = chess_move(from, to, promotion);
    out->count += 1u;
}

// a move of a pawn, or four of them where it comes to the last row
static void chess_pawn_added(ChessMoves *out, unsigned int from, unsigned int to)
{
    const unsigned int row = to / CHESS_SIDE;
    if ((row != 0u) && (row != (CHESS_SIDE - 1u)))
    {
        chess_added(out, from, to, CHESS_EMPTY);
        return;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        chess_added(out, from, to, s_promotions[at]);
    }
}

static void chess_pawn_moves(ChessMoves *out, const GameState *state, unsigned int square, GameMover side)
{
    const int row = (int)(square / CHESS_SIDE);
    const int column = (int)(square % CHESS_SIDE);
    const int forward = (side == GAME_PLAYER_ONE) ? 1 : -1;
    const int start = (side == GAME_PLAYER_ONE) ? 1 : 6;
    const unsigned int ahead = chess_square(row + forward, column);
    if ((ahead != CHESS_SQUARES) && (chess_piece(state, ahead) == 0))
    {
        chess_pawn_added(out, square, ahead);
        const unsigned int jump = chess_square(row + (2 * forward), column);
        if ((row == start) && (chess_piece(state, jump) == 0))
        {
            chess_added(out, square, jump, CHESS_EMPTY);
        }
    }
    for (int aside = -1; aside <= 1; aside += 2)
    {
        const unsigned int to = chess_square(row + forward, column + aside);
        if (to == CHESS_SQUARES)
        {
            continue;
        }
        if (chess_of(chess_piece(state, to), chess_other(side)))
        {
            chess_pawn_added(out, square, to);
        }
        else if ((to + 1u) == state->bytes[CHESS_PASSING_BYTE])
        {
            chess_added(out, square, to, CHESS_EMPTY);
        }
    }
}

static void chess_step_moves(ChessMoves *out, const GameState *state, unsigned int square, GameMover side,
                             const ChessStep *steps)
{
    for (unsigned int at = 0u; at < CHESS_STEPS; at += 1u)
    {
        const unsigned int to =
            chess_square((int)(square / CHESS_SIDE) + steps[at].row, (int)(square % CHESS_SIDE) + steps[at].column);
        if ((to != CHESS_SQUARES) && !chess_of(chess_piece(state, to), side))
        {
            chess_added(out, square, to, CHESS_EMPTY);
        }
    }
}

static void chess_ray_moves(ChessMoves *out, const GameState *state, unsigned int square, GameMover side, int kind)
{
    const unsigned int first = (kind == CHESS_ROOK) ? CHESS_RAYS : 0u;
    const unsigned int end = (kind == CHESS_BISHOP) ? CHESS_RAYS : (2u * CHESS_RAYS);
    for (unsigned int ray = first; ray < end; ray += 1u)
    {
        int open = 1;
        for (int distance = 1; open; distance += 1)
        {
            const unsigned int to = chess_square((int)(square / CHESS_SIDE) + (s_rays[ray].row * distance),
                                                 (int)(square % CHESS_SIDE) + (s_rays[ray].column * distance));
            const int piece = (to != CHESS_SQUARES) ? chess_piece(state, to) : 0;
            open = (to != CHESS_SQUARES) && !chess_of(piece, side);
            if (open)
            {
                chess_added(out, square, to, CHESS_EMPTY);
            }
            open = open && (piece == 0);
        }
    }
}

// 1 where the squares of a row from `first` to `last` are empty
static int chess_empty(const GameState *state, unsigned int row, unsigned int first, unsigned int last)
{
    int empty = 1;
    for (unsigned int column = first; column <= last; column += 1u)
    {
        empty = empty && (chess_piece(state, (row * CHESS_SIDE) + column) == 0);
    }
    return empty;
}

// The two moves of a king with its rook. The king and the rook never moved, and the squares between them are empty. No
// piece attacks the king or the square that it goes over. The test of the king covers the square where it stops
static void chess_castle_moves(ChessMoves *out, const GameState *state, unsigned int square, GameMover side)
{
    const unsigned int row = (side == GAME_PLAYER_ONE) ? 0u : (CHESS_SIDE - 1u);
    const unsigned int short_right = (side == GAME_PLAYER_ONE) ? CHESS_ONE_SHORT : CHESS_TWO_SHORT;
    const unsigned int long_right = (side == GAME_PLAYER_ONE) ? CHESS_ONE_LONG : CHESS_TWO_LONG;
    const unsigned int rights = state->bytes[CHESS_RIGHTS_BYTE];
    const unsigned int home = row * CHESS_SIDE;
    if ((square != (home + CHESS_KING_COLUMN)) || ((rights & (short_right | long_right)) == 0u) ||
        chess_in_check(state, side))
    {
        return;
    }
    if (((rights & short_right) != 0u) && chess_empty(state, row, 5u, 6u) &&
        !chess_attacked(state, home + 5u, chess_other(side)))
    {
        chess_added(out, square, home + 6u, CHESS_EMPTY);
    }
    if (((rights & long_right) != 0u) && chess_empty(state, row, 1u, 3u) &&
        !chess_attacked(state, home + 3u, chess_other(side)))
    {
        chess_added(out, square, home + 2u, CHESS_EMPTY);
    }
}

static GameState chess_applied(const Game *game, const GameState *state, const GameMove *move)
{
    (void)game;
    GameState out = *state;
    const GameMover side = chess_side(state);
    const unsigned int from = CHESS_FROM(move);
    const unsigned int to = CHESS_TO(move);
    const int piece = chess_piece(state, from);
    const int kind = chess_abs(piece);
    chess_piece_set(&out, from, CHESS_EMPTY);
    if ((kind == CHESS_PAWN) && ((to + 1u) == state->bytes[CHESS_PASSING_BYTE]) && (chess_piece(state, to) == 0))
    {
        // the pawn that jumped stands one row behind the square that it went over
        chess_piece_set(&out, (side == GAME_PLAYER_ONE) ? (to - CHESS_SIDE) : (to + CHESS_SIDE), CHESS_EMPTY);
    }
    if ((kind == CHESS_KING) && (((to + 2u) == from) || ((from + 2u) == to)))
    {
        const unsigned int home = (from / CHESS_SIDE) * CHESS_SIDE;
        const unsigned int rook_from = home + ((to > from) ? 7u : 0u);
        const unsigned int rook_to = home + ((to > from) ? 5u : 3u);
        chess_piece_set(&out, rook_to, chess_piece(&out, rook_from));
        chess_piece_set(&out, rook_from, CHESS_EMPTY);
    }
    const int promoted = (int)move->bytes[2];
    chess_piece_set(&out, to, (promoted == 0) ? piece : ((side == GAME_PLAYER_ONE) ? promoted : -promoted));
    const int jumped =
        (kind == CHESS_PAWN) && (((to + (2u * CHESS_SIDE)) == from) || ((from + (2u * CHESS_SIDE)) == to));
    // Explicit cast of a square and one more
    out.bytes[CHESS_PASSING_BYTE] = jumped ? (unsigned char)(((from + to) / 2u) + 1u) : 0u;
    out.bytes[CHESS_SIDE_BYTE] = (side == GAME_PLAYER_ONE) ? 1u : 0u;
    // a right goes where its king or its rook moves, or where something takes that rook
    unsigned int rights = state->bytes[CHESS_RIGHTS_BYTE];
    const unsigned int touched[2] = {from, to};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        rights &= (touched[at] == 4u) ? ~(CHESS_ONE_SHORT | CHESS_ONE_LONG) : ~0u;
        rights &= (touched[at] == 60u) ? ~(CHESS_TWO_SHORT | CHESS_TWO_LONG) : ~0u;
        rights &= (touched[at] == 7u) ? ~CHESS_ONE_SHORT : ~0u;
        rights &= (touched[at] == 0u) ? ~CHESS_ONE_LONG : ~0u;
        rights &= (touched[at] == 63u) ? ~CHESS_TWO_SHORT : ~0u;
        rights &= (touched[at] == 56u) ? ~CHESS_TWO_LONG : ~0u;
    }
    out.bytes[CHESS_RIGHTS_BYTE] = (unsigned char)rights;
    return out;
}

static unsigned int chess_moves(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST])
{
    const GameMover side = chess_side(state);
    ChessMoves out = {.moves = moves};
    for (unsigned int square = 0u; square < CHESS_SQUARES; square += 1u)
    {
        const int piece = chess_piece(state, square);
        const int kind = chess_abs(piece);
        if (!chess_of(piece, side))
        {
            continue;
        }
        if (kind == CHESS_PAWN)
        {
            chess_pawn_moves(&out, state, square, side);
        }
        else if ((kind == CHESS_KNIGHT) || (kind == CHESS_KING))
        {
            chess_step_moves(&out, state, square, side, (kind == CHESS_KNIGHT) ? s_knight : s_king);
            if (kind == CHESS_KING)
            {
                chess_castle_moves(&out, state, square, side);
            }
        }
        else
        {
            chess_ray_moves(&out, state, square, side, kind);
        }
    }
    unsigned int legal = 0u;
    for (unsigned int at = 0u; at < out.count; at += 1u)
    {
        const GameState reached = chess_applied(game, state, &moves[at]);
        moves[legal] = moves[at];
        legal += chess_in_check(&reached, side) ? 0u : 1u;
    }
    return legal;
}

static GameMover chess_to_move(const Game *game, const GameState *state)
{
    (void)game;
    return chess_side(state);
}

static GameOutcome chess_verdict(const Game *game, const GameState *state)
{
    GameMove moves[GAME_MOVES_MOST];
    const GameMover side = chess_side(state);
    if (chess_moves(game, state, moves) != 0u)
    {
        return GAME_RUNNING;
    }
    if (!chess_in_check(state, side))
    {
        return GAME_DRAW;
    }
    return (side == GAME_PLAYER_ONE) ? GAME_LOSS : GAME_WIN;
}

static void chess_described(const Game *game, const GameState *state, VerbaLinea *line)
{
    static const char rights[] = "KQkq";
    (void)game;
    for (unsigned int row = CHESS_SIDE; row > 0u; row -= 1u)
    {
        for (unsigned int column = 0u; column < CHESS_SIDE; column += 1u)
        {
            const int piece = chess_piece(state, ((row - 1u) * CHESS_SIDE) + column);
            const char letter = s_letters[chess_abs(piece)];
            mmgr_line_ch(line, (piece < 0) ? (char)(letter | 0x20) : letter);
        }
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, (chess_side(state) == GAME_PLAYER_ONE) ? "to move: one  rights: " : "to move: two  rights: ");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if ((state->bytes[CHESS_RIGHTS_BYTE] & (1u << at)) != 0u)
        {
            mmgr_line_ch(line, rights[at]);
        }
    }
    mmgr_line_put(line, (state->bytes[CHESS_RIGHTS_BYTE] == 0u) ? "-  ep: " : "  ep: ");
    mmgr_line_decimal_signed(line, (long long)state->bytes[CHESS_PASSING_BYTE] - 1LL);
}

static void chess_move_put(const Game *game, const GameMove *move, VerbaLinea *line)
{
    (void)game;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        // Explicit casts of a letter from a to h and a digit from 1 to 8
        mmgr_line_ch(line, (char)('a' + (int)(move->bytes[at] % CHESS_SIDE)));
        mmgr_line_ch(line, (char)('1' + (int)(move->bytes[at] / CHESS_SIDE)));
    }
    if (move->bytes[2] != 0u)
    {
        mmgr_line_ch(line, (char)(s_letters[move->bytes[2]] | 0x20));
    }
}

const Game game_chess = {.name = "chess",
                         .fields = 4u,
                         .to_move = chess_to_move,
                         .moves = chess_moves,
                         .applied = chess_applied,
                         .verdict = chess_verdict,
                         .described = chess_described,
                         .move_put = chess_move_put};

unsigned long long game_lines(const Game *game, const GameState *state, unsigned int depth)
{
    GameMove moves[GAME_MOVES_MOST];
    if (depth == 0u)
    {
        return 1ULL;
    }
    const unsigned int count = game->moves(game, state, moves);
    // a game that ended has the one line that ends there
    unsigned long long lines = (count == 0u) ? 1ULL : 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const GameState reached = game->applied(game, state, &moves[at]);
        lines += game_lines(game, &reached, depth - 1u);
    }
    return lines;
}
