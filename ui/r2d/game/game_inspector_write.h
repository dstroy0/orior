// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_write.h: a row of the inspector with its places in the text, and the write of an edit into its line.
// The inspector alone uses it (game_inspector.h, game_inspector_write.c). Each call here keeps no state, and the state
// machine is in game_editor.c.
#ifndef R2D_GAME_INSPECTOR_WRITE_H
#define R2D_GAME_INSPECTOR_WRITE_H
#include "game_editor.h"

// The place after the last word of a line, whose words are the `count` keys at `keys` of the `length` bytes at `text`.
// It is the place `at` of the line where the line gives none
unsigned int game_inspector_last(const GameInspectorWriteCfg *args);

// The places of the key `word` of `keys` into `row_out`, for the line at `at` of `text` whose last word ends at `end`.
// The key and its marks go into `shown` of that row, and no value does
void game_inspector_placed(const GameInspectorWriteCfg *args);

// The text that an edit of the row `row` puts into its line, onto `put`. The line begins at `line`. The bytes of the
// line that the text replaces go from `from_out` to `to_out`, from the start of the line.
//
// A value that the line gives takes the field, and an empty field takes out its key and the gap before it. A value that
// the line does not give goes after the last word of the line. The row of a head statement that no line gives writes a
// new line there. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN where the line keeps its text. It is
// REDDO2D_WORD_COUNT for an empty field of a value with no key
unsigned int game_inspector_span(const GameInspectorWriteCfg *args);

// The field written over the row `row` in the text of the view `key` as one replace. The answers are those of
// game_inspector_span, and REDDO2D_UNKNOWN too where the view does not take the text
unsigned int game_inspector_entered(const GameInspectorWriteCfg *args);

#endif
