// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_state.h: the state of the Scene as a text, which the reader of a game has back at its next open. The Unity
// editor keeps the same state in the folder Library of a project. The text is no part of the game. Each call here keeps
// no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_STATE_H
#define R2D_GAME_STATE_H
#include "../../../includes/reddo/reddo2d/statement.h"
#include "game_editor.h"
#include "game_hierarchy.h"
#include "game_scene.h"

#define STATE_SNAP "snap"

// the three calls inside the editor alone, for a tree that shows its rows
unsigned long long game_state_room(const R2dSceneStateCfg *args);

// a blank and the number `value` onto `out`
void game_state_put(VerbaLinea *out, double value);

// the line of Grid and Snap onto `out`: its switches but that of the panel, and its values
void game_state_snap_put(VerbaLinea *out);

// The `count` numbers after the first word of `words` into `value`. 1, or 0 where the line has another count or a word
// that is no number
int game_state_numbers(const StatementWord *words, unsigned int words_count, double *value, unsigned int count);

// the switches and the values of Grid and Snap put back
void game_state_snap_read(const double *value);

// the tool, and Center and Global, put back
void game_state_tool_read(const double *value);

// The line of a row into `state`. 1, or 0 where its states or its identity do not read
int game_state_row_read(StatementLine line, R2dGameTreeState *state);

#endif
