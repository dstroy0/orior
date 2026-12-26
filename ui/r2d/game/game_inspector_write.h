// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_write.h: a row of the inspector with its places in the text, and the write of an edit into its line.
// The inspector alone uses it (game_inspector.h, game_inspector_write.c). Each call here keeps no state, and the state
// machine is in game_editor.c.
#ifndef R2D_GAME_INSPECTOR_WRITE_H
#define R2D_GAME_INSPECTOR_WRITE_H
#include "game_editor.h"

// A row of the inspector with its places in the text, and the write of an edit into its line.
// The inspector alone uses it (game_editor.h, game_editor.c)

typedef struct GameInspectorWriteCfg GameInspectorWriteCfg;

// a key and its value, a gap before each, the quotes of the value and the 0 at the end
#define GAME_INSPECTOR_ENTRY_BYTES (R2D_GAME_EDITOR_VALUE_BYTES + 64u)

// A row of the inspector and the places in the text that its write needs. First the row as the window shows it. Then
// the place of its line, the place of its value and the place past it, each with its quotes. Then the place of its key
// and the place after the last word of its line.
//
// Then 1 for a head statement that no line gives: its write adds its line after the line of the statement `game`. Last
// come the kind of its section (game_editor.h) and its place among the keys of its line
typedef struct
{
    R2dGameEditorRow shown;
    unsigned int line_at;
    unsigned int at;
    unsigned int past;
    unsigned int from;
    unsigned int end;
    unsigned int added;
    unsigned int kind;
    unsigned int word;
} GameInspectorRow;

struct GameInspectorWriteCfg
{
    const char *text;
    unsigned long long length;
    unsigned int at;
    const Reddo2dGameKey *keys;
    unsigned int count;
    unsigned int word;
    unsigned int end;
    GameInspectorRow *row_out;
    const GameInspectorRow *row;
    const char *line;
    const char *field;
    unsigned int field_length;
    VerbaLinea *put;
    unsigned long long *from_out;
    unsigned long long *to_out;
    const char *key;
};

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
