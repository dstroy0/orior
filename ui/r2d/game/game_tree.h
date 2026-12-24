// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree.h: the Hierarchy of the game editor, as the Hierarchy of the Unity editor shows a scene. The game editor
// alone fills it (game_editor.c), and the view of the game draws it. Each call here keeps no state, and the state
// machine is in game_editor.c.
#ifndef R2D_GAME_TREE_H
#define R2D_GAME_TREE_H
#include "game_editor.h"

#define GAME_TREE_STATES 7u

// the sorted identities of the rows in one state, in one temporary cell, with their count
typedef struct
{
    unsigned long long *ids;
    unsigned int count;
} GameTreeFolds;

// 0 or less where the identity `left` comes at or before `right`
int game_tree_order(const void *left, const void *right);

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
