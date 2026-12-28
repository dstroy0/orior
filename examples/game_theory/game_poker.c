// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_poker.c: the hands and the deck of a position, and the strength of a hand by its groups
#include "game_poker.h"

// The parts of a position. They are the turn, the cards still to draw, the count of each hand, and the two hands in
// order. A byte for each card of the deck comes last, and it is 1 while the card is in the deck
#define POKER_TURN 0u
#define POKER_DRAWS 1u
#define POKER_COUNTS 2u
#define POKER_HANDS 4u
#define POKER_DECK (POKER_HANDS + (2u * POKER_HAND_MOST))
#define POKER_CARDS_MOST (GAME_STATE_BYTES - POKER_DECK)
#define POKER_SUIT_BITS 4u
#define POKER_SUIT_MASK 15u

typedef enum
{
    POKER_DISCARD_ONE = 0,
    POKER_DRAW_ONE,
    POKER_DISCARD_TWO,
    POKER_DRAW_TWO,
    POKER_SHOWDOWN
} PokerTurn;

const PokerDeck poker_small_deck = {.ranks = 6u, .suits = 2u, .hand = 3u};

static const PokerDeck *poker_deck(const Game *game)
{
    return (const PokerDeck *)game->rules;
}

// the place of a card among the bytes of the deck
static unsigned int poker_place(const Game *game, unsigned int card)
{
    return POKER_DECK + ((card >> POKER_SUIT_BITS) * poker_deck(game)->suits) + (card & POKER_SUIT_MASK);
}

static unsigned char *poker_hand(GameState *state, unsigned int player)
{
    return &state->bytes[POKER_HANDS + (player * POKER_HAND_MOST)];
}

// a card into a hand that stays in order
static void poker_card_added(GameState *state, unsigned int player, unsigned char card)
{
    unsigned char *const hand = poker_hand(state, player);
    unsigned int at = state->bytes[POKER_COUNTS + player];
    // six cards at most, and each goes before the larger ones
    while ((at > 0u) && (hand[at - 1u] > card))
    {
        hand[at] = hand[at - 1u];
        at -= 1u;
    }
    hand[at] = card;
    state->bytes[POKER_COUNTS + player] += 1u;
}

static GameMover poker_to_move(const Game *game, const GameState *state)
{
    (void)game;
    switch (state->bytes[POKER_TURN])
    {
    case POKER_DRAW_ONE:
    case POKER_DRAW_TWO:
        return GAME_CHANCE;
    case POKER_DISCARD_ONE:
        return GAME_PLAYER_ONE;
    default:
        return GAME_PLAYER_TWO;
    }
}

// Every set of cards of a hand, the smallest sets first, and the sets of one size in the order of their first cards
static unsigned int poker_discards(const unsigned char *hand, unsigned int count, GameMove moves[GAME_MOVES_MOST])
{
    unsigned int held = 0u;
    for (unsigned int size = 0u; size <= count; size += 1u)
    {
        // bit `count` - 1 is the first card, and a larger number then has an earlier card in it
        for (unsigned int set = 1u << count; set > 0u; set -= 1u)
        {
            GameMove move = {.count = 0u};
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                if ((((set - 1u) >> (count - 1u - at)) & 1u) != 0u)
                {
                    move.bytes[move.count] = hand[at];
                    move.count += 1u;
                }
            }
            if (move.count == size)
            {
                moves[held] = move;
                held += 1u;
            }
        }
    }
    return held;
}

static unsigned int poker_moves(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST])
{
    const PokerDeck *const deck = poker_deck(game);
    const unsigned int turn = state->bytes[POKER_TURN];
    unsigned int count = 0u;
    if (turn == POKER_SHOWDOWN)
    {
        return 0u;
    }
    if ((turn == POKER_DISCARD_ONE) || (turn == POKER_DISCARD_TWO))
    {
        const unsigned int player = (turn == POKER_DISCARD_ONE) ? 0u : 1u;
        return poker_discards(&state->bytes[POKER_HANDS + (player * POKER_HAND_MOST)],
                              state->bytes[POKER_COUNTS + player], moves);
    }
    for (unsigned int rank = 0u; rank < deck->ranks; rank += 1u)
    {
        for (unsigned int suit = 0u; suit < deck->suits; suit += 1u)
        {
            const unsigned char card = POKER_CARD(rank, suit);
            moves[count] = (GameMove){.count = 1u, .bytes = {card}};
            count += state->bytes[poker_place(game, card)];
        }
    }
    return count;
}

static unsigned int poker_weight(const Game *game, const GameState *state, const GameMove *move)
{
    (void)game;
    (void)state;
    (void)move;
    return 1u;
}

static GameState poker_applied(const Game *game, const GameState *state, const GameMove *move)
{
    GameState out = *state;
    const unsigned int turn = state->bytes[POKER_TURN];
    const unsigned int player = ((turn == POKER_DISCARD_ONE) || (turn == POKER_DRAW_ONE)) ? 0u : 1u;
    unsigned char *const next = &out.bytes[POKER_TURN];
    if ((turn == POKER_DISCARD_ONE) || (turn == POKER_DISCARD_TWO))
    {
        const unsigned char *const hand = &state->bytes[POKER_HANDS + (player * POKER_HAND_MOST)];
        unsigned int kept = 0u;
        unsigned int down = 0u;
        for (unsigned int at = 0u; at < state->bytes[POKER_COUNTS + player]; at += 1u)
        {
            // both the hand and the move are in order
            const int put = (down < move->count) && (move->bytes[down] == hand[at]);
            down += put ? 1u : 0u;
            poker_hand(&out, player)[kept] = hand[at];
            kept += put ? 0u : 1u;
        }
        for (unsigned int at = kept; at < POKER_HAND_MOST; at += 1u)
        {
            poker_hand(&out, player)[at] = 0u;
        }
        // Explicit cast of a count of cards
        out.bytes[POKER_COUNTS + player] = (unsigned char)kept;
        out.bytes[POKER_DRAWS] = move->count;
        *next = (player == 0u) ? POKER_DRAW_ONE : POKER_DRAW_TWO;
        return out;
    }
    out.bytes[poker_place(game, move->bytes[0])] = 0u;
    poker_card_added(&out, player, move->bytes[0]);
    // a player who put no card down draws one all the same, as the turn of the draw has one card at the least
    out.bytes[POKER_DRAWS] = (state->bytes[POKER_DRAWS] > 1u) ? (unsigned char)(state->bytes[POKER_DRAWS] - 1u) : 0u;
    if (out.bytes[POKER_DRAWS] == 0u)
    {
        *next = (player == 0u) ? POKER_DISCARD_TWO : POKER_SHOWDOWN;
    }
    return out;
}

// 1 where every rank below the top one is one less than the rank before it, down to rank 0. The top one is then an ace
// that counts below the lowest card
static int poker_wheel(const unsigned int *ranks, unsigned int count)
{
    return (count > 1u) && ((ranks[1] - ranks[count - 1u]) == (count - 2u)) && (ranks[count - 1u] == 0u);
}

PokerStrength poker_strength(const unsigned char *hand, unsigned int count)
{
    // the ranks from the highest down, and the same ranks by the size of their group and then by the rank
    unsigned int ranks[POKER_HAND_MOST] = {0u};
    unsigned int sizes[POKER_HAND_MOST] = {0u};
    unsigned int groups[POKER_HAND_MOST] = {0u};
    unsigned int group_count = 0u;
    int flush = 1;
    PokerStrength out = {.category = POKER_HIGH_CARD};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int rank = (unsigned int)hand[at] >> POKER_SUIT_BITS;
        unsigned int to = at;
        flush = flush && ((hand[at] & POKER_SUIT_MASK) == (hand[0] & POKER_SUIT_MASK));
        while ((to > 0u) && (ranks[to - 1u] < rank))
        {
            ranks[to] = ranks[to - 1u];
            to -= 1u;
        }
        ranks[to] = rank;
    }
    for (unsigned int at = 0u; at < count;)
    {
        unsigned int size = 1u;
        while (((at + size) < count) && (ranks[at + size] == ranks[at]))
        {
            size += 1u;
        }
        // the ranks come from the highest down. Thus a group goes before the smaller ones alone
        unsigned int to = group_count;
        while ((to > 0u) && (sizes[to - 1u] < size))
        {
            sizes[to] = sizes[to - 1u];
            groups[to] = groups[to - 1u];
            to -= 1u;
        }
        sizes[to] = size;
        groups[to] = ranks[at];
        group_count += 1u;
        at += size;
    }
    const int distinct = group_count == count;
    const int run = distinct && ((ranks[0] - ranks[count - 1u]) == (count - 1u));
    const int wheel = distinct && !run && poker_wheel(ranks, count);
    if (run || wheel)
    {
        out.category = flush ? POKER_STRAIGHT_FLUSH : POKER_STRAIGHT;
        out.ranks[0] = (run ? ranks[0] : ranks[1]) + 1u;
        return out;
    }
    if (sizes[0] == 4u)
    {
        out.category = POKER_QUADS;
    }
    else if ((sizes[0] == 3u) && (sizes[1] == 2u))
    {
        out.category = POKER_FULL_HOUSE;
    }
    else if (flush)
    {
        out.category = POKER_FLUSH;
    }
    else if (sizes[0] == 3u)
    {
        out.category = POKER_TRIPS;
    }
    else if (sizes[0] == 2u)
    {
        out.category = (sizes[1] == 2u) ? POKER_TWO_PAIR : POKER_PAIR;
    }
    // A flush and a hand of high cards have every rank to break a tie, and the others have one for each group
    const int whole = (out.category == POKER_FLUSH) || (out.category == POKER_HIGH_CARD);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        out.ranks[at] = (whole || (at < group_count)) ? ((whole ? ranks[at] : groups[at]) + 1u) : 0u;
    }
    return out;
}

int poker_strength_order(const PokerStrength *left, const PokerStrength *right)
{
    int order = (left->category < right->category) ? -1 : ((left->category > right->category) ? 1 : 0);
    for (unsigned int at = 0u; (order == 0) && (at < POKER_HAND_MOST); at += 1u)
    {
        order = (left->ranks[at] < right->ranks[at]) ? -1 : ((left->ranks[at] > right->ranks[at]) ? 1 : 0);
    }
    return order;
}

static GameOutcome poker_verdict(const Game *game, const GameState *state)
{
    (void)game;
    if (state->bytes[POKER_TURN] != POKER_SHOWDOWN)
    {
        return GAME_RUNNING;
    }
    const PokerStrength one = poker_strength(&state->bytes[POKER_HANDS], state->bytes[POKER_COUNTS]);
    const PokerStrength two =
        poker_strength(&state->bytes[POKER_HANDS + POKER_HAND_MOST], state->bytes[POKER_COUNTS + 1u]);
    const int order = poker_strength_order(&one, &two);
    return (order > 0) ? GAME_WIN : ((order < 0) ? GAME_LOSS : GAME_DRAW);
}

static void poker_cards_put(VerbaLinea *line, const unsigned char *cards, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : " ");
        mmgr_line_ch(line, "23456789TJQKA"[cards[at] >> POKER_SUIT_BITS]);
        mmgr_line_ch(line, "shdc"[cards[at] & POKER_SUIT_MASK]);
    }
}

static void poker_described(const Game *game, const GameState *state, VerbaLinea *line)
{
    static const char *const turns[] = {"discard_one", "draw_one", "discard_two", "draw_two", "showdown"};
    unsigned int left = 0u;
    (void)game;
    for (unsigned int at = POKER_DECK; at < GAME_STATE_BYTES; at += 1u)
    {
        left += state->bytes[at];
    }
    mmgr_line_put(line, turns[state->bytes[POKER_TURN]]);
    mmgr_line_put(line, "  one=");
    poker_cards_put(line, &state->bytes[POKER_HANDS], state->bytes[POKER_COUNTS]);
    mmgr_line_put(line, "  two=");
    if (state->bytes[POKER_TURN] == POKER_SHOWDOWN)
    {
        poker_cards_put(line, &state->bytes[POKER_HANDS + POKER_HAND_MOST], state->bytes[POKER_COUNTS + 1u]);
    }
    else
    {
        mmgr_line_put(line, "hidden");
    }
    mmgr_line_put(line, "  deck=");
    mmgr_line_decimal(line, left, 1u);
}

static void poker_move_put(const Game *game, const GameMove *move, VerbaLinea *line)
{
    (void)game;
    if (move->count == 0u)
    {
        mmgr_line_put(line, "(retain all)");
        return;
    }
    poker_cards_put(line, move->bytes, move->count);
}

Game poker_game(const PokerDeck *deck)
{
    return (Game){.name = "poker",
                  .fields = 5u,
                  .rules = deck,
                  .to_move = poker_to_move,
                  .moves = poker_moves,
                  .weight = poker_weight,
                  .applied = poker_applied,
                  .verdict = poker_verdict,
                  .described = poker_described,
                  .move_put = poker_move_put};
}

GameState poker_dealt(const Game *game, const unsigned char *one, const unsigned char *two)
{
    const PokerDeck *const deck = poker_deck(game);
    GameState state = {{0u}};
    for (unsigned int at = 0u; at < (deck->ranks * deck->suits); at += 1u)
    {
        state.bytes[POKER_DECK + at] = 1u;
    }
    for (unsigned int at = 0u; at < deck->hand; at += 1u)
    {
        poker_card_added(&state, 0u, one[at]);
        poker_card_added(&state, 1u, two[at]);
        state.bytes[poker_place(game, one[at])] = 0u;
        state.bytes[poker_place(game, two[at])] = 0u;
    }
    return state;
}

GameState poker_sevens(const Game *game)
{
    static const unsigned char one[] = {POKER_CARD(5u, 0u), POKER_CARD(5u, 1u), POKER_CARD(0u, 0u)};
    static const unsigned char two[] = {POKER_CARD(4u, 0u), POKER_CARD(3u, 1u), POKER_CARD(2u, 0u)};
    return poker_dealt(game, one, two);
}
