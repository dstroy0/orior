// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_blackjack.h: one player against a dealer with no choice, over one deck that runs down.
//
// A search finishes this game, and so it is the control. An estimate that cannot give its numbers has nothing to say
// about chess. The dealer is the second player with one move at every turn, and nothing here has an opponent to prune.
//
// The dealer draws the second card in its own turn. No one sees that card before, and it comes from the same deck. Thus
// the shares are the same. A double, a split and insurance change what a hand pays and not who wins, and they are not
// here
#ifndef GAME_BLACKJACK_H
#define GAME_BLACKJACK_H
#include "game_rules.h"

// the ranks of a card: 1 is an ace, and 10 is a ten, a jack, a queen or a king
#define BLACKJACK_RANKS 10u

#define BLACKJACK_HIT 0u
#define BLACKJACK_STAND 1u

extern const Game game_blackjack;

// The turn of a player with these cards against a card of the dealer, over the rest of one deck
GameState blackjack_dealt(const unsigned char *cards, unsigned int count, unsigned int dealer);

// a ten and a six against a ten, the hand that the examples share
GameState blackjack_sixteen(void);

#endif
