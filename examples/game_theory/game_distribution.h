// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_distribution.h: the shares of the four outcomes as exact fractions, and their entropy.
//
// Every share is a whole number over one whole number, in the lowest terms of all five. Two distributions from two
// routes are then equal where their numbers are, with no tolerance.
//
// Only the logarithm of the entropy loses anything. There are two entropies, as open mass is no outcome of a
// game. One is over the win, the draw and the loss alone, and it hides how little a search resolved. The other has the
// open mass as a fourth part, and a deeper search then looks like a surer position
#ifndef GAME_DISTRIBUTION_H
#define GAME_DISTRIBUTION_H
#include "exact_integer.h"

#include "game_rules.h"

typedef struct
{
    OriorExactInteger shares[GAME_OUTCOMES];
    OriorExactInteger whole;
} GameDistribution;

// the outcomes of an entropy: the three of a game that ended, or all four
#define GAME_RESOLVED 3u

// all of the mass on one outcome
void game_distribution_certain(GameOutcome outcome, GameDistribution *distribution);

// `distribution` with no mass yet, for game_distribution_added
void game_distribution_begun(GameDistribution *distribution);

// `weight` times `part` added to a sum. 1, or 0 where a number passes the width of the exact integer
int game_distribution_added(GameDistribution *sum, const GameDistribution *part, unsigned int weight);

// The sum over the weights that went into it, in lowest terms. 1, or 0 where a number passes the width
int game_distribution_ended(GameDistribution *sum, unsigned int weights);

// The order of two distributions by the score of the first player: -1, 0 or 1. A win is 1, a draw is a half as games
// score it, and open mass is nothing. A player then takes an end that it can see over one that it cannot
int game_distribution_order(const GameDistribution *left, const GameDistribution *right);

// the share of an outcome as a double
double game_distribution_share(const GameDistribution *distribution, GameOutcome outcome);

// the largest distance between two distributions in the share of an outcome that ends a game
double game_distribution_gap(const GameDistribution *left, const GameDistribution *right);

// The entropy in bits over the first `over` outcomes, each over the mass that they have together. It is
// GAME_NO_ENTROPY where they have none, as no distribution is not a sure one
#define GAME_NO_ENTROPY (-1.0)
double game_distribution_entropy(const GameDistribution *distribution, unsigned int over);

// a label, the four shares and both entropies, with no line end
void game_distribution_put(VerbaLinea *line, const char *label, const GameDistribution *distribution);

#endif
