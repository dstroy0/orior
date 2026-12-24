// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks.h: the selection of more than one instance in the Hierarchy (game_tree.h), as the Unity editor has it. One
// selected instance is the active one, and that is the selected row of the tree. A command that needs one instance
// takes it.
//
// The room, a layer and a light are a selection of one row alone (game_picks.c)
#ifndef R2D_GAME_PICKS_H
#define R2D_GAME_PICKS_H
#include "game_tree.h"

typedef struct R2dGamePicksCfg R2dGamePicksCfg;

// How a press on a row changes the selection:
// - the row is the selection alone.
// - the row goes in, or it goes out where it is part of the selection. A row that goes in is the active one.
// - each instance on show from the active row to that row is the selection. The active row stays active.
// - a row that is part of the selection changes nothing, and each other row is the selection alone. A drag or a menu
//   can follow this press.
// - the row goes in where it is not part of the selection, and it is the active one.
#define R2D_GAME_PICK_ALONE 0u
#define R2D_GAME_PICK_TURNED 1u
#define R2D_GAME_PICK_THROUGH 2u
#define R2D_GAME_PICK_KEPT 3u
#define R2D_GAME_PICK_ADDED 4u

// The row at the place `at` of those on show joined to the selection by `how`, a R2D_GAME_PICK_* way. Where that row or
// the active row is no instance, the row is the selection alone. 1, or 0 where the tree has no such row
int r2d_game_picks_joined(const R2dGamePicksCfg *args);
// The instance `index` joined to the selection by `how`, on show in the Hierarchy or not. Each closed arrow over the
// active one opens. 1, or 0 where the tree has no such instance
int r2d_game_picks_pressed(const R2dGamePicksCfg *args);
// The marks of the `count` instances into `tops_out`: 1 for a selected one, 2 for one below a selected one, else 0
void r2d_game_picks_marked(const R2dGamePicksCfg *args);
// The instances whose byte in `marks` is not 0, of `count` instances, as the new selection. The active one stays active
// while the selection has it. Else the first selected one is active, or the room where there is none. 1 where that
// changed the selection, else 0
int r2d_game_picks_given(const R2dGamePicksCfg *args);
// The count of the selected instances. Where `tops` is 1, an instance below another selected one does not count
unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args);
// 1 where the instance `index` is in the selection, or 0
int r2d_game_picks_has(const R2dGamePicksCfg *args);
// The instances that a write for the instance `index` takes, into `tops_out`: a byte for each of the `count` instances
// of the game, 1 for one that it takes. Where `index` is one of the selection, those are the selected instances with no
// selected one over them. Else it is that instance alone.
//
// Where `heads` is 1, the instance `index` is the head of the others: it takes no part, and the ones below it do
void r2d_game_picks_tops(const R2dGamePicksCfg *args);
// The instance `index` made the active one, and each closed arrow over it opened. The selection stays. 1, or 0 where
// the instance is not part of the selection
int r2d_game_picks_activated(const R2dGamePicksCfg *args);
// 1 where `name` is a command of the selection in the menu Edit, whether it has a use now or not. Else 0
int r2d_game_picks_named(const R2dGamePicksCfg *args);
// 1 where the command `name` has a use now. Deselect All needs a selection past the room, and Select Children needs a
// selected instance. The two others need a game with an instance
int r2d_game_picks_offered(const R2dGamePicksCfg *args);
// The command `name` run. Select All and Invert Selection take each instance, on show or not. Select Children adds each
// instance below a selected one. The active instance stays active while the selection has it. Else the first selected
// one is active, or the room where there is none. 1, or 0 where the command has no use
int r2d_game_picks_commanded(const R2dGamePicksCfg *args);

struct R2dGamePicksCfg
{
    unsigned int at;
    unsigned int how;
    unsigned int index;
    int tops;
    int heads;
    const char *name;
    unsigned int count;
    unsigned char *tops_out;
    const unsigned char *marks;
};

typedef struct
{
    int (*joined)(const R2dGamePicksCfg *args);
    int (*pressed)(const R2dGamePicksCfg *args);
    void (*marked)(const R2dGamePicksCfg *args);
    int (*given)(const R2dGamePicksCfg *args);
    unsigned int (*count)(const R2dGamePicksCfg *args);
    int (*has)(const R2dGamePicksCfg *args);
    void (*tops)(const R2dGamePicksCfg *args);
    int (*activated)(const R2dGamePicksCfg *args);
    int (*named)(const R2dGamePicksCfg *args);
    int (*offered)(const R2dGamePicksCfg *args);
    int (*commanded)(const R2dGamePicksCfg *args);
} R2dGamePicksNs;
EMBED_TABLE_LAYOUT(R2dGamePicksNs, joined, pressed, marked, given, count, has, tops, activated, named, offered,
                   commanded);
EMBED_TABLE_STORAGE R2dGamePicksNs r2d_game_picks EMBED_UNUSED = {
    .joined = r2d_game_picks_joined,
    .pressed = r2d_game_picks_pressed,
    .marked = r2d_game_picks_marked,
    .given = r2d_game_picks_given,
    .count = r2d_game_picks_count,
    .has = r2d_game_picks_has,
    .tops = r2d_game_picks_tops,
    .activated = r2d_game_picks_activated,
    .named = r2d_game_picks_named,
    .offered = r2d_game_picks_offered,
    .commanded = r2d_game_picks_commanded,
};

#endif
