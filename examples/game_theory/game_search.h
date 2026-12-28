// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_search.h: the distribution of the outcomes from a position, by two routes.
//
// The first route sums over every line of play to a depth, in exact fractions. It goes level by level. Each level holds
// a position one time, however many moves lead to it. The last level then gives its shares to the one before it.
//
// The second route plays games out with a seed and counts. Its distance from the first one is the error of a sample,
// and it goes down as the count goes up. A distance that stays says that one of the two is wrong.
//
// The depth is a bound, and it is an input of the measurement. Two depths are two measurements of one position
#ifndef GAME_SEARCH_H
#define GAME_SEARCH_H
#include "game_distribution.h"

// the most plies of a search
#define GAME_PLIES_MOST 64u

// The positions to start from, the plies that each one can go, and the most positions to visit. `visited` takes how
// many times the search came to a position that it had to go on from
typedef struct
{
    const Game *game;
    const GameConditioning *conditioning;
    const GameState *starts;
    unsigned int start_count;
    unsigned int plies;
    unsigned int most;
    unsigned int place;
    GameDistribution *distributions;
    unsigned int *visited;
} GameSearchCfg;

// The distribution from each start. 1, or 0 where the search passes the most positions, the pool cannot meet a cell, or
// a number passes the width of the exact integer
int game_searched(const GameSearchCfg *args);

// A move out of a position with the distribution that it leads to, and 1 in `chosen` where no move has a better score.
// Several moves can have one score, and the position then does not tell them apart at this depth
typedef struct
{
    GameMove move;
    int chosen;
    GameDistribution distribution;
} GameTableRow;

typedef struct
{
    const Game *game;
    const GameConditioning *conditioning;
    const GameState *state;
    unsigned int plies;
    unsigned int most;
    unsigned int place;
    GameTableRow **rows;
    unsigned int *row_count;
    unsigned int *visited;
} GameTableCfg;

// Every move out of the position, in `*rows`, a cell of the owner at `place` that the caller gives back. 1, or 0 as
// game_searched answers
int game_table_made(const GameTableCfg *args);

// The distribution from `trials` games of at most `plies` moves each, with random.Random(seed) of Python as the dice.
// 1, or 0 where a number passes the width
typedef struct
{
    const Game *game;
    const GameState *state;
    unsigned int plies;
    unsigned int trials;
    unsigned int seed;
} GameSampleCfg;

// both players take each move with one chance
int game_sampled(const GameSampleCfg *args, GameDistribution *distribution);

#endif
