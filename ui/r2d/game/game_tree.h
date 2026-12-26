// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree.h: the Hierarchy of the game editor, as the Hierarchy of the Unity editor shows a scene. The game editor
// alone fills it (game_editor.c), and the view of the game draws it. Each call here keeps no state, and the state
// machine is in game_editor.c.
#ifndef R2D_GAME_TREE_H
#define R2D_GAME_TREE_H
#include "game_editor.h"
#include "game_hierarchy.h"

#define GAME_TREE_STATES 7u

// the sorted identities of the rows in one state, in one temporary cell, with their count
typedef struct
{
    unsigned long long *ids;
    unsigned int count;
} GameTreeFolds;

// the rows of the tree and their count
typedef struct
{
    const R2dGameTreeRow *rows;
    unsigned int count;
} GameTreeRows;

// the selection: its row, its kind and its identity, then its place among the rows of its kind and their count
typedef struct
{
    unsigned int row;
    unsigned int kind;
    unsigned long long id;
    unsigned int place;
    unsigned int count;
} GameTreePick;

// 0 or less where the identity `left` comes at or before `right`
int game_tree_order(const void *left, const void *right);

// The identities of the `count` rows `rows` in the state `state`, sorted, in a temporary cell of the game editor that
// the caller gives back. With no such row or no cell, the count is 0
GameTreeFolds game_tree_folds_taken(const R2dGameTreeRow *rows, unsigned int count, unsigned int state);

// the states of the row `at` of the `count` rows `rows` as bits, and 0 where it is past them
unsigned int game_tree_bits(const R2dGameTreeRow *rows, unsigned int count, unsigned int at);

// 1 where no name of the `count` names `before` of the last text has another place among the names `named` of this
// one. A name of 0 is an instance with no name. 0 too where the pool has no cell for the sort
int game_tree_names_stay(const unsigned long long *named, const unsigned long long *before, unsigned int count);

// the row `row` of the `count` rows `rows` as a selection, or the room where it is past them
GameTreePick game_tree_pick_of(const R2dGameTreeRow *rows, unsigned int count, unsigned int row);

// The row of the selection `before` among the `count` rows `rows`. It keeps its place among the rows of its kind where
// their count stays. Else it is the first row with its identity, and 0 where no row has it
unsigned int game_tree_pick_found(const R2dGameTreeRow *rows, unsigned int count, const GameTreePick *before);

// The row of an instance at the row `row` of the `count` rows `rows`, or with `kind` of R2D_GAME_TREE_CARRIED that of
// its light. It is the row of the instance where it has no light
unsigned int game_tree_row_of(const R2dGameTreeRow *rows, unsigned int count, unsigned int row, unsigned int kind);

// 1 where a row under the row `row` of the `count` rows `rows` has the other state `state`, else 0
unsigned int game_tree_mixed(const R2dGameTreeRow *rows, unsigned int count, unsigned int row, unsigned int state);

// 1 where the row of depth `depth` is one of those that a change goes to, or is below one of them where `every` is 1.
// `named` is 1 for one of those rows. `top` is the depth of the last one of them, or REDDO2D_NONE, and the walk begins
// with that
int game_tree_reached(unsigned int depth, int named, int every, unsigned int *top);

// 1 where `row` is in the state `state`, else 0
unsigned int game_tree_stated(const R2dGameTreeRow *row, unsigned int state);

// 1 where the sorted identities `folds` hold `id`, else 0
unsigned int game_tree_fold_held(const GameTreeFolds *folds, unsigned long long id);

// 1 where an object of `game` carries the light at `light`, else 0
int game_tree_carried(const Reddo2dGame *game, unsigned int light);

// The children of each instance of `game` put into `links`, in the order of their lines. The first numbers have the
// first child of each instance, at the place of the instance. As many numbers after them have its next sibling. The
// answer is the first instance with no parent, and its siblings are the others with none
unsigned int game_tree_linked(const Reddo2dGame *game, unsigned int *links);

// the order of the states by their identities
int game_tree_state_order(const void *left, const void *right);

// the bits of the identity `id` among the `count` sorted `states`, 0 where none has it
unsigned int game_tree_state_bits(const R2dGameTreeState *states, unsigned int count, unsigned long long id);

#endif
