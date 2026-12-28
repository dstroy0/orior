// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_blackjack.c: the turns of a hand, with the count of each rank that stays in the deck
#include "game_blackjack.h"

// The parts of a position: the turn, the points and the aces of the player and of the dealer, and the deck. An ace
// counts one point there
#define BLACKJACK_TURN 0u
#define BLACKJACK_PLAYER 1u
#define BLACKJACK_DEALER 3u
#define BLACKJACK_DECK 5u
#define BLACKJACK_MOST 21u
// The dealer draws below this and stands from it on, with an ace as eleven or not. That is the common rule of a house
#define BLACKJACK_STANDS 17u

typedef enum
{
    BLACKJACK_CHOICE = 0, // the player takes a card or stands
    BLACKJACK_DRAW,       // a card comes to the player
    BLACKJACK_DEALER_TURN,
    BLACKJACK_DEALER_DRAW,
    BLACKJACK_SETTLED
} BlackjackTurn;

// the points of a hand at `hand`, with one ace as eleven where that is not too much
static unsigned int blackjack_points(const GameState *state, unsigned int hand)
{
    const unsigned int points = state->bytes[hand];
    return ((state->bytes[hand + 1u] != 0u) && ((points + 10u) <= BLACKJACK_MOST)) ? (points + 10u) : points;
}

static GameMover blackjack_to_move(const Game *game, const GameState *state)
{
    (void)game;
    switch (state->bytes[BLACKJACK_TURN])
    {
    case BLACKJACK_DRAW:
    case BLACKJACK_DEALER_DRAW:
        return GAME_CHANCE;
    case BLACKJACK_CHOICE:
        return GAME_PLAYER_ONE;
    default:
        return GAME_PLAYER_TWO;
    }
}

static unsigned int blackjack_moves(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST])
{
    unsigned int count = 0u;
    if (blackjack_to_move(game, state) == GAME_CHANCE)
    {
        for (unsigned int rank = 1u; rank <= BLACKJACK_RANKS; rank += 1u)
        {
            // Explicit cast of a rank
            moves[count] = (GameMove){.count = 1u, .bytes = {(unsigned char)rank}};
            count += (state->bytes[(BLACKJACK_DECK + rank) - 1u] != 0u) ? 1u : 0u;
        }
        return count;
    }
    moves[0] = (GameMove){.count = 1u, .bytes = {BLACKJACK_HIT}};
    moves[1] = (GameMove){.count = 1u, .bytes = {BLACKJACK_STAND}};
    switch (state->bytes[BLACKJACK_TURN])
    {
    case BLACKJACK_CHOICE:
        return 2u;
    case BLACKJACK_DEALER_TURN:
        return 1u;
    default:
        return 0u;
    }
}

static unsigned int blackjack_weight(const Game *game, const GameState *state, const GameMove *move)
{
    (void)game;
    return state->bytes[(BLACKJACK_DECK + move->bytes[0]) - 1u];
}

static GameState blackjack_applied(const Game *game, const GameState *state, const GameMove *move)
{
    (void)game;
    GameState out = *state;
    unsigned char *const turn = &out.bytes[BLACKJACK_TURN];
    if (*turn == BLACKJACK_CHOICE)
    {
        *turn = (move->bytes[0] == BLACKJACK_HIT) ? BLACKJACK_DRAW : BLACKJACK_DEALER_TURN;
        return out;
    }
    if (*turn == BLACKJACK_DEALER_TURN)
    {
        *turn =
            (blackjack_points(state, BLACKJACK_DEALER) < BLACKJACK_STANDS) ? BLACKJACK_DEALER_DRAW : BLACKJACK_SETTLED;
        return out;
    }
    const int player = *turn == BLACKJACK_DRAW;
    const unsigned int hand = player ? BLACKJACK_PLAYER : BLACKJACK_DEALER;
    const unsigned char rank = move->bytes[0];
    out.bytes[(BLACKJACK_DECK + rank) - 1u] -= 1u;
    out.bytes[hand] += rank;
    out.bytes[hand + 1u] += (rank == 1u) ? 1u : 0u;
    *turn = player ? BLACKJACK_CHOICE : BLACKJACK_DEALER_TURN;
    *turn = (out.bytes[hand] > BLACKJACK_MOST) ? BLACKJACK_SETTLED : *turn;
    return out;
}

static GameOutcome blackjack_verdict(const Game *game, const GameState *state)
{
    (void)game;
    const unsigned int player = blackjack_points(state, BLACKJACK_PLAYER);
    const unsigned int dealer = blackjack_points(state, BLACKJACK_DEALER);
    if (state->bytes[BLACKJACK_TURN] != BLACKJACK_SETTLED)
    {
        return GAME_RUNNING;
    }
    if (player > BLACKJACK_MOST)
    {
        return GAME_LOSS;
    }
    if ((dealer > BLACKJACK_MOST) || (player > dealer))
    {
        return GAME_WIN;
    }
    return (player < dealer) ? GAME_LOSS : GAME_DRAW;
}

static void blackjack_described(const Game *game, const GameState *state, VerbaLinea *line)
{
    unsigned int left = 0u;
    (void)game;
    for (unsigned int rank = 0u; rank < BLACKJACK_RANKS; rank += 1u)
    {
        left += state->bytes[BLACKJACK_DECK + rank];
    }
    mmgr_line_put(line, "player ");
    mmgr_line_decimal(line, blackjack_points(state, BLACKJACK_PLAYER), 1u);
    mmgr_line_put(line, (blackjack_points(state, BLACKJACK_PLAYER) != state->bytes[BLACKJACK_PLAYER]) ? " soft" : "");
    mmgr_line_put(line, ", dealer showing ");
    mmgr_line_decimal(line, blackjack_points(state, BLACKJACK_DEALER), 1u);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, left, 1u);
    mmgr_line_put(line, " cards left");
}

static void blackjack_move_put(const Game *game, const GameMove *move, VerbaLinea *line)
{
    (void)game;
    mmgr_line_put(line, (move->bytes[0] == BLACKJACK_HIT) ? "hit" : "stand");
}

const Game game_blackjack = {.name = "blackjack",
                             .fields = 6u,
                             .to_move = blackjack_to_move,
                             .moves = blackjack_moves,
                             .weight = blackjack_weight,
                             .applied = blackjack_applied,
                             .verdict = blackjack_verdict,
                             .described = blackjack_described,
                             .move_put = blackjack_move_put};

GameState blackjack_dealt(const unsigned char *cards, unsigned int count, unsigned int dealer)
{
    GameState state = {{0u}};
    for (unsigned int rank = 1u; rank <= BLACKJACK_RANKS; rank += 1u)
    {
        // four ranks of the deck count ten
        state.bytes[(BLACKJACK_DECK + rank) - 1u] = (rank == BLACKJACK_RANKS) ? 16u : 4u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        state.bytes[(BLACKJACK_DECK + cards[at]) - 1u] -= 1u;
        state.bytes[BLACKJACK_PLAYER] += cards[at];
        state.bytes[BLACKJACK_PLAYER + 1u] += (cards[at] == 1u) ? 1u : 0u;
    }
    state.bytes[(BLACKJACK_DECK + dealer) - 1u] -= 1u;
    // Explicit cast of a rank
    state.bytes[BLACKJACK_DEALER] = (unsigned char)dealer;
    state.bytes[BLACKJACK_DEALER + 1u] = (dealer == 1u) ? 1u : 0u;
    return state;
}

GameState blackjack_sixteen(void)
{
    static const unsigned char cards[] = {10u, 6u};
    return blackjack_dealt(cards, 2u, 10u);
}
