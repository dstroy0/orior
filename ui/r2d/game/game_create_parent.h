// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create_parent.h: Create Empty Parent of the menu GameObject (game_create.h). A new object with nothing on it
// gets an instance, and the tops of the selection (r2d_game_picks_tops) go below it. The new instance stands at the
// mean of their places, below the parent that they had. Each of them stays where it is in the room. Each call here
// keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_CREATE_PARENT_H
#define R2D_GAME_CREATE_PARENT_H
#include "game_editor.h"
#include "game_replace.h"

// Create Empty Parent of the menu GameObject (game_editor.h). A new object with nothing on it
// gets an instance, and the tops of the selection (r2d_game_picks_tops) go below it. The new instance stands at the
// mean of their places, below the parent that they had. Each of them stays where it is in the room

typedef struct GameCreateParentCfg GameCreateParentCfg;

struct GameCreateParentCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *object;
    unsigned int index;
    unsigned int *index_out;
};

// The write: its call, the first top and the last one, and their count. Then the place of the new parent and its name.
// Last, the cell of the text, its size, and the replace
typedef struct
{
    const GameCreateParentCfg *args;
    unsigned int first;
    unsigned int last;
    unsigned int tops;
    long long x;
    long long y;
    char name[REDDO2D_CHAIN_BYTES];
    char *put;
    embed_word room;
    GameReplace replace;
    const unsigned char *marked;
} GameCreateParentEntry;

// the end of the line of the instance `at`
unsigned int game_parent_end(const GameCreateParentEntry *entry, const EachTextLengthCfg *args, unsigned int at);

// 1 where the text has the place of each line
int game_parent_fits(const GameCreateParentEntry *entry, const EachTextLengthCfg *args);

// The room of the lines, inside the call that reads the text
void game_parent_measured(const EachTextLengthCfg *args);

// the line of the new object and that of its instance onto `out`
void game_parent_line_put(const GameCreateParentEntry *entry, VerbaLinea *out);

// The lines built into the cell, inside the call that reads the text
void game_parent_built(const EachTextLengthCfg *args);

// The tops that `tops` marks, with the first of them, the last one, their count and the mean of their places, into
// `entry`. `tops` holds a mark for each instance of `game`. 1, or 0 where there is none or where two of them have
// different parents
int game_parent_ranged(const Reddo2dGame *game, const unsigned char *tops, GameCreateParentEntry *entry);

#endif
