// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest.h: the parent of an instance by hand, inside the game editor alone (game_editor.h). The order of the
// siblings is that of their lines, and a parent stands before its children. Thus a new parent moves the line of the
// instance, with the lines of each instance below it. A new place among the siblings moves them too (game_nest.c). Each
// call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_NEST_H
#define R2D_GAME_NEST_H
#include "game_editor.h"
#include "game_frames.h"
#include "game_replace.h"

// The parent of an instance by hand, inside the game editor alone (game_editor.h). The order of the
// siblings is that of their lines, and a parent stands before its children. Thus a new parent moves the line of the
// instance, with the lines of each instance below it. A new place among the siblings moves them too (game_editor.c)

typedef struct GameNestCfg GameNestCfg;

// where each top goes: to the place of `parent` and `before`, before its own siblings, or after them
#define GAME_NEST_OWN_NONE 0u
#define GAME_NEST_OWN_FIRST 1u
#define GAME_NEST_OWN_LAST 2u

struct GameNestCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int parent;
    unsigned int before;
    unsigned int own;
    unsigned int nested;
    unsigned int heads;
    unsigned int *index_out;
};

// The lines that a write of a place moves, and where each of them goes (game_editor.c). A top moves
// with each instance below it, and their lines keep their order. Each other line keeps its order too

// The order of a write, by the place of each instance in the text:
// - `top` is 1 for an instance that the write takes, and `below` for each of those and each instance below one.
// - `moves` is 1 for an instance whose line goes to another place.
// - `before` and `after` are the first line that goes before the line of the instance, and after it.
// - `next` is the line that goes after a line that moves, at the same place.
// - `places` is the place of the instance among the instances of the new text.
//
// REDDO2D_NONE is no line
typedef struct
{
    unsigned char top[REDDO2D_INSTANCES];
    unsigned char below[REDDO2D_INSTANCES];
    unsigned char moves[REDDO2D_INSTANCES];
    unsigned int before[REDDO2D_INSTANCES];
    unsigned int after[REDDO2D_INSTANCES];
    unsigned int next[REDDO2D_INSTANCES];
    unsigned int places[REDDO2D_INSTANCES];
} GameNestOrder;

// The write of a place, with its order. `name` is the name of the new parent, and `named` is 1 where its line gets that
// name. Then come the span of the text, and its cell with the bytes of it
typedef struct
{
    const GameNestCfg *args;
    const GameNestOrder *order;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int from;
    unsigned int to;
    char *put;
    embed_word room;
    GameReplace replace;
    GameFrames frames;
} GameNestEntry;

// The span of the text at `text` that changes, and the room of the text that goes in for it. Inside the call that reads
// the text
void game_nest_measured(const EachTextLengthCfg *args);

// the place `at` of the text as a line and a column of the view, from the line of the instance `near`
Position game_nest_position(const Reddo2dGame *game, const char *text, unsigned int near, unsigned int at);

// the place of the command `name` among the commands, GAME_NEST_COMMANDS where it is none of them
unsigned int game_nest_command(const char *name);

// The places that the command of `args` gives. Make Parent takes each other selected instance, and each other command
// takes the tops with a parent
GameNestCfg game_nest_command_run(const GameNestCfg *args);

// 1 where `name` is a command of a parent or of the siblings, whether it has a use now or not. Else 0
int game_nest_named(const GameNestCfg *args);

// The text of the span built into the cell of the write, inside the call that reads the text
void game_nest_built(const EachTextLengthCfg *args);

#endif
