// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_line.h: the line of an instance with a new parent, a new name or new values, inside the game editor alone
// (game_editor.h). Each other word of the line stays as it is, with the blanks between the words (game_nest_line.c).
// Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_NEST_LINE_H
#define R2D_GAME_NEST_LINE_H
#include "game_editor.h"
#include "game_scene.h"

// The line of an instance with a new parent, a new name or new values, inside the game editor alone
// (game_editor.h). Each other word of the line stays as it is, with the blanks between the words (game_editor.c)

typedef struct GameNestLineCfg GameNestLineCfg;

// The bytes that a line gets at most past its own: two names in quotes, five values, and their keys
#define GAME_NEST_LINE_ADDED ((2u * REDDO2D_CHAIN_BYTES) + 512u)

// The changes of a line. `parented` is 1 where the line gets the parent `parent`, and a parent of EMBED_NULL takes that
// key out of the line. `name` is the new name of the line, or EMBED_NULL where its name stays. `value` has the values
// of GAME_TOOL_*, and `written` has the bit of each one that goes in
typedef struct
{
    unsigned int parented;
    const char *parent;
    const char *name;
    unsigned int written;
    double value[GAME_TOOL_VALUES];
} GameNestEdit;

struct GameNestLineCfg
{
    const Reddo2dGame *game;
    const char *text;
    unsigned int length;
    unsigned int index;
    unsigned int at;
    const char *base;
    const GameNestEdit *edit;
    VerbaLinea *out;
    char *name_out;
    const Reddo2dTransform *now;
    const Reddo2dTransform *before;
    GameNestEdit *edit_out;
};

// The place past the last byte of the line that begins at `at`, before its line end
unsigned int game_nest_line_end(const GameNestLineCfg *args);

// The line of the instance `index` of `game` in the `length` bytes at `text` put onto `out` with the changes `edit`,
// with no line end. With a `game` of EMBED_NULL, the line begins at `at`. 1, or 0 where the text has another line there
int game_nest_line_put(const GameNestLineCfg *args);

// The values of the Transform `now` put into the changes `edit_out`, each one that is not that of `before`
void game_nest_line_moved(const GameNestLineCfg *args);

// A name for an instance of the object `base` that has none, into `name_out` of REDDO2D_CHAIN_BYTES. It is the last
// link of the object, with a number after it where another instance has that name. 1, or 0 where the name goes past its
// bound
int game_nest_line_named(const GameNestLineCfg *args);

#endif
