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
    size_t room;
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
