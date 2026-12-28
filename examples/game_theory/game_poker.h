// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_poker.h: draw poker, with chance, a hidden hand, and an order of the hands that no one here chose.
//
// The size of the deck is a parameter. The same rules and the same order of hands work on twelve cards, which a search
// can finish, and on fifty-two, which it cannot. The two routes to a number must agree on the small deck.
//
// Each player has a hand. The first one puts down some of its cards and draws as many, then the second one does, and
// the better hand wins. A move is the cards to put down. A bet changes what a hand pays and not who wins, and there is
// none here
#ifndef GAME_POKER_H
#define GAME_POKER_H
#include "game_rules.h"

// A player who keeps every card draws one more, and a hand then has a card above its size
#define POKER_HAND_MOST 6u

// the ranks and the suits of a deck, and the cards of a hand
typedef struct
{
    unsigned int ranks;
    unsigned int suits;
    unsigned int hand;
} PokerDeck;

// a card as one number, whose order is the rank first
#define POKER_CARD(rank_, suit_) ((unsigned char)(((rank_) * 16u) + (suit_)))

// the categories of a hand, the lowest first
typedef enum
{
    POKER_HIGH_CARD = 0,
    POKER_PAIR,
    POKER_TWO_PAIR,
    POKER_TRIPS,
    POKER_STRAIGHT,
    POKER_FLUSH,
    POKER_FULL_HOUSE,
    POKER_QUADS,
    POKER_STRAIGHT_FLUSH
} PokerCategory;

// The strength of a hand: its category, and then the ranks that break a tie, in their order. Each is one more than its
// rank, and 0 is a place with none. Of two hands with the same ranks the one with more of them is then the stronger
typedef struct
{
    PokerCategory category;
    unsigned int ranks[POKER_HAND_MOST];
} PokerStrength;

PokerStrength poker_strength(const unsigned char *hand, unsigned int count);

// the order of two strengths: -1, 0 or 1
int poker_strength_order(const PokerStrength *left, const PokerStrength *right);

// the game over a deck, whose rules the caller keeps
Game poker_game(const PokerDeck *deck);

// the turn of the first player to put cards down, with both hands dealt
GameState poker_dealt(const Game *game, const unsigned char *one, const unsigned char *two);

// The deck of six ranks and two suits with hands of three, and a pair of sevens on it, which the examples share
extern const PokerDeck poker_small_deck;
GameState poker_sevens(const Game *game);

#endif
