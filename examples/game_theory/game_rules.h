// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rules.h: what every game answers, and nothing of which game it is.
//
// A position holds all that the rules need to say what happens next, and nothing of how it came to be. A search reads
// a position through the calls of a Game alone. Thus one search serves a game of chance and a game of choice.
//
// A search that runs out of depth keeps the open part as an outcome of its own, GAME_UNRESOLVED. It never gives that
// part to a win, a loss or a draw. A score in its stead would make the bound of a search look like a result
#ifndef GAME_RULES_H
#define GAME_RULES_H
#include "platform/platform.h"

// The bytes of a position and of a move, and the most moves out of one position. Chess has at most 218
#define GAME_STATE_BYTES 80u
#define GAME_MOVE_BYTES 15u
#define GAME_MOVES_MOST 256u

// Every byte that a game does not use is 0. The order of the bytes is then an order of the positions
typedef struct
{
    unsigned char bytes[GAME_STATE_BYTES];
} GameState;

typedef struct
{
    unsigned char count;
    unsigned char bytes[GAME_MOVE_BYTES];
} GameMove;

// from the side of the first player. GAME_RUNNING is no outcome: the game goes on
typedef enum
{
    GAME_WIN = 0,
    GAME_DRAW,
    GAME_LOSS,
    GAME_UNRESOLVED,
    GAME_OUTCOMES,
    GAME_RUNNING = GAME_OUTCOMES
} GameOutcome;

typedef enum
{
    GAME_PLAYER_ONE = 0,
    GAME_PLAYER_TWO,
    GAME_CHANCE
} GameMover;

typedef struct Game Game;

// The calls of a game. `fields` is how many parts its position has. `weight` is the count of ways in which chance makes
// a move, and it is EMBED_NULL for a game with no chance. `described` writes a position with no line end after it.
// `rules` is what one game of a type has of its own, as the size of its deck
struct Game
{
    const char *name;
    unsigned int fields;
    const void *rules;
    GameMover (*to_move)(const Game *game, const GameState *state);
    unsigned int (*moves)(const Game *game, const GameState *state, GameMove moves[GAME_MOVES_MOST]);
    unsigned int (*weight)(const Game *game, const GameState *state, const GameMove *move);
    GameState (*applied)(const Game *game, const GameState *state, const GameMove *move);
    GameOutcome (*verdict)(const Game *game, const GameState *state);
    void (*described)(const Game *game, const GameState *state, VerbaLinea *line);
    void (*move_put)(const Game *game, const GameMove *move, VerbaLinea *line);
};

// How a player chooses. GAME_UNIFORM gives each move one chance. The other two give all of it to the moves with the
// best score of the first player, or to those with the worst
typedef enum
{
    GAME_UNIFORM,
    GAME_BEST,
    GAME_WORST
} GamePolicy;

// Which quantity a number is, with the policy of each player. The name goes with the number, as the three are
// different questions. What an opponent does puts the truth between the last two
typedef struct
{
    const char *name;
    const char *statement;
    GamePolicy first;
    GamePolicy second;
} GameConditioning;

typedef enum
{
    GAME_NULL = 0,
    GAME_SURVIVOR,
    GAME_ADVERSARY,
    GAME_CONDITIONINGS
} GameConditioningName;

const GameConditioning *game_conditioning(GameConditioningName name);

// the word for an outcome, as "win"
const char *game_outcome_name(GameOutcome outcome);

// the order of two moves: by their bytes, and the shorter one first where one starts the other
int game_move_order(const GameMove *left, const GameMove *right);

// `count` times the sign `mark` and the end of the line
void game_rule_put(VerbaLinea *line, char mark, unsigned int count);

#endif
