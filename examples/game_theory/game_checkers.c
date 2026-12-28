// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_checkers.c: the steps and the chains of jumps. A move is the squares of its path
#include "game_checkers.h"

#define CHECKERS_SIDE_BYTE 64u
#define CHECKERS_DIAGONALS 4u
// a step between two squares of a path that is longer than this is a jump
#define CHECKERS_STEP_MOST (CHECKERS_SIDE + 1u)

static const int s_diagonals[CHECKERS_DIAGONALS][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

// The chains of jumps of one piece as they grow: the moves that are whole, and the path of the one in work
typedef struct
{
    GameMove *moves;
    unsigned int count;
    GameMove path;
} CheckersChains;

static int checkers_piece(const GameState *state, unsigned int square)
{
    // Explicit cast of a byte from a value from -2 to 2
    return (int)(signed char)state->bytes[square];
}

static void checkers_piece_set(GameState *state, unsigned int square, int piece)
{
    state->bytes[square] = (unsigned char)(signed char)piece;
}

static GameMover checkers_to_move(const Game *game, const GameState *state)
{
    (void)game;
    return (state->bytes[CHECKERS_SIDE_BYTE] == 0u) ? GAME_PLAYER_ONE : GAME_PLAYER_TWO;
}

static int checkers_of(int piece, GameMover side)
{
    return (side == GAME_PLAYER_ONE) ? (piece > 0) : (piece < 0);
}

static int checkers_king(int piece)
{
    return (piece == CHECKERS_KING) || (piece == -CHECKERS_KING);
}

// the square `distance` steps along a diagonal, or CHECKERS_SQUARES where it is off the board
static unsigned int checkers_along(unsigned int square, unsigned int diagonal, int distance)
{
    const int row = (int)(square / CHECKERS_SIDE) + (s_diagonals[diagonal][0] * distance);
    const int column = (int)(square % CHECKERS_SIDE) + (s_diagonals[diagonal][1] * distance);
    const int on = (row >= 0) && (row < (int)CHECKERS_SIDE) && (column >= 0) && (column < (int)CHECKERS_SIDE);
    return on ? (unsigned int)((row * (int)CHECKERS_SIDE) + column) : CHECKERS_SQUARES;
}

// 1 where a piece can go along the diagonal: a king along each, and a man along those that go forward
static int checkers_open(int piece, GameMover side, unsigned int diagonal)
{
    return checkers_king(piece) || (s_diagonals[diagonal][0] == ((side == GAME_PLAYER_ONE) ? 1 : -1));
}

// 1 where a man on the square becomes a king
static int checkers_crowned(int piece, GameMover side, unsigned int square)
{
    const unsigned int far = (side == GAME_PLAYER_ONE) ? (CHECKERS_SIDE - 1u) : 0u;
    return !checkers_king(piece) && ((square / CHECKERS_SIDE) == far);
}

// Every jump on from the last square of the path, each as deep as it goes. The pieces that a chain took are off the
// board for the rest of it. A chain is at max as long as a move, and no board with twelve pieces has a longer one
static void checkers_chained(CheckersChains *chains, const GameState *state, int piece, GameMover side)
{
    const unsigned int square = chains->path.bytes[chains->path.count - 1u];
    int grew = 0;
    for (unsigned int diagonal = 0u; diagonal < CHECKERS_DIAGONALS; diagonal += 1u)
    {
        const unsigned int over = checkers_along(square, diagonal, 1);
        const unsigned int to = checkers_along(square, diagonal, 2);
        if (!checkers_open(piece, side, diagonal) || (to == CHECKERS_SQUARES) || (checkers_piece(state, to) != 0) ||
            !checkers_of(checkers_piece(state, over), (side == GAME_PLAYER_ONE) ? GAME_PLAYER_TWO : GAME_PLAYER_ONE) ||
            (chains->path.count == GAME_MOVE_BYTES))
        {
            continue;
        }
        grew = 1;
        // Explicit cast of a square
        chains->path.bytes[chains->path.count] = (unsigned char)to;
        chains->path.count += 1u;
        if (checkers_crowned(piece, side, to))
        {
            chains->moves[chains->count] = chains->path;
            chains->count += 1u;
        }
        else
        {
            GameState jumped = *state;
            checkers_piece_set(&jumped, square, 0);
            checkers_piece_set(&jumped, over, 0);
            checkers_piece_set(&jumped, to, piece);
            checkers_chained(chains, &jumped, piece, side);
        }
        chains->path.count -= 1u;
        chains->path.bytes[chains->path.count] = 0u;
    }
    if (!grew && (chains->path.count > 1u))
    {
        chains->moves[chains->count] = chains->path;
        chains->count += 1u;
    }
}

static unsigned int checkers_moves(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST])
{
    const GameMover side = checkers_to_move(game, state);
    CheckersChains chains = {.moves = moves};
    for (unsigned int square = 0u; square < CHECKERS_SQUARES; square += 1u)
    {
        const int piece = checkers_piece(state, square);
        if (checkers_of(piece, side))
        {
            // Explicit cast of a square
            chains.path = (GameMove){.count = 1u, .bytes = {(unsigned char)square}};
            checkers_chained(&chains, state, piece, side);
        }
    }
    unsigned int count = chains.count;
    for (unsigned int square = 0u; (chains.count == 0u) && (square < CHECKERS_SQUARES); square += 1u)
    {
        const int piece = checkers_piece(state, square);
        for (unsigned int diagonal = 0u; checkers_of(piece, side) && (diagonal < CHECKERS_DIAGONALS); diagonal += 1u)
        {
            const unsigned int to = checkers_along(square, diagonal, 1);
            if (checkers_open(piece, side, diagonal) && (to != CHECKERS_SQUARES) && (checkers_piece(state, to) == 0))
            {
                moves[count] = (GameMove){.count = 2u, .bytes = {(unsigned char)square, (unsigned char)to}};
                count += 1u;
            }
        }
    }
    return count;
}

static GameState checkers_applied(const Game *game, const GameState *state, const GameMove *move)
{
    const GameMover side = checkers_to_move(game, state);
    GameState out = *state;
    int piece = checkers_piece(state, move->bytes[0]);
    checkers_piece_set(&out, move->bytes[0], 0);
    for (unsigned int at = 1u; at < move->count; at += 1u)
    {
        const unsigned int from = move->bytes[at - 1u];
        const unsigned int to = move->bytes[at];
        if (((to > from) ? (to - from) : (from - to)) > CHECKERS_STEP_MOST)
        {
            checkers_piece_set(&out, (from + to) / 2u, 0);
        }
    }
    const unsigned int last = move->bytes[move->count - 1u];
    piece = checkers_crowned(piece, side, last) ? (piece * CHECKERS_KING) : piece;
    checkers_piece_set(&out, last, piece);
    out.bytes[CHECKERS_SIDE_BYTE] = (side == GAME_PLAYER_ONE) ? 1u : 0u;
    return out;
}

static GameOutcome checkers_verdict(const Game *game, const GameState *state)
{
    GameMove moves[GAME_MOVES_MOST];
    int one = 0;
    int two = 0;
    for (unsigned int square = 0u; square < CHECKERS_SQUARES; square += 1u)
    {
        one = one || (checkers_piece(state, square) > 0);
        two = two || (checkers_piece(state, square) < 0);
    }
    if (!one || !two)
    {
        return one ? GAME_WIN : GAME_LOSS;
    }
    if (checkers_moves(game, state, moves) != 0u)
    {
        return GAME_RUNNING;
    }
    return (checkers_to_move(game, state) == GAME_PLAYER_ONE) ? GAME_LOSS : GAME_WIN;
}

static void checkers_described(const Game *game, const GameState *state, VerbaLinea *line)
{
    for (unsigned int row = CHECKERS_SIDE; row > 0u; row -= 1u)
    {
        for (unsigned int column = 0u; column < CHECKERS_SIDE; column += 1u)
        {
            const int piece = checkers_piece(state, ((row - 1u) * CHECKERS_SIDE) + column);
            // from two kings below 0 to two above it
            mmgr_line_ch(line, "Xx.oO"[piece + CHECKERS_KING]);
        }
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, (checkers_to_move(game, state) == GAME_PLAYER_ONE) ? "to move: one" : "to move: two");
}

static void checkers_move_put(const Game *game, const GameMove *move, VerbaLinea *line)
{
    (void)game;
    for (unsigned int at = 0u; at < move->count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "(" : ", ");
        mmgr_line_decimal(line, move->bytes[at], 1u);
    }
    mmgr_line_ch(line, ')');
}

const Game game_checkers = {.name = "checkers",
                            .fields = 2u,
                            .to_move = checkers_to_move,
                            .moves = checkers_moves,
                            .applied = checkers_applied,
                            .verdict = checkers_verdict,
                            .described = checkers_described,
                            .move_put = checkers_move_put};

GameState checkers_opening(void)
{
    GameState state = {{0u}};
    for (unsigned int square = 0u; square < CHECKERS_SQUARES; square += 1u)
    {
        const unsigned int row = square / CHECKERS_SIDE;
        const int dark = ((row + (square % CHECKERS_SIDE)) % 2u) == 1u;
        const int piece = (row < 3u) ? CHECKERS_MAN : ((row >= (CHECKERS_SIDE - 3u)) ? -CHECKERS_MAN : 0);
        checkers_piece_set(&state, square, dark ? piece : 0);
    }
    return state;
}

GameState checkers_placed(const CheckersPlaced *pieces, unsigned int count)
{
    GameState state = {{0u}};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        checkers_piece_set(&state, (pieces[at].row * CHECKERS_SIDE) + pieces[at].column, pieces[at].piece);
    }
    return state;
}

GameState checkers_ending(void)
{
    static const CheckersPlaced pieces[] = {
        {5u, 2u, CHECKERS_KING}, {2u, 3u, CHECKERS_MAN}, {6u, 5u, -CHECKERS_MAN}, {4u, 7u, -CHECKERS_MAN}};
    return checkers_placed(pieces, 4u);
}
