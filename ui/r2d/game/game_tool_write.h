// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_write.h: the keys that a line of the game editor needs for the values of a tool, and the next value of
// an entry. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_TOOL_WRITE_H
#define R2D_GAME_TOOL_WRITE_H
#include "game_editor.h"
#include "game_replace.h"
#include "game_scene.h"

// the bytes of the tail of an `instance` line at most, from its place across to its end. A longer line takes no drag
#define TOOL_LINE_BYTES 1024u

// the bytes that the new values and the new keys add at most
#define TOOL_ADDED_BYTES 256u

// The write of a line. First the instance, its object, and its new values with the bits of those that go in. Then the
// text that goes in, the keys of the line, and the span that it replaces
typedef struct
{
    const Reddo2dPlacement *placement;
    const Reddo2dObject *object;
    const double *value;
    unsigned int written;
    char put[TOOL_LINE_BYTES + TOOL_ADDED_BYTES];
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    GameReplace replace;
} GameToolEntry;

// a value of a drag: its row among the keys of an `instance` line, and the value of the object that it stands for
typedef struct
{
    unsigned int row;
    unsigned int object;
} GameToolValue;

// the rows of the words by their place: the object, x and y
#define TOOL_PLACES 3u

static const GameToolValue s_values[GAME_TOOL_VALUES] = {
    {1u, REDDO2D_OBJECT_VALUES},
    {2u, REDDO2D_OBJECT_VALUES},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE, REDDO2D_OBJECT_IMAGE_XSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE, REDDO2D_OBJECT_IMAGE_YSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE, REDDO2D_OBJECT_IMAGE_ANGLE}};

// the value of `entry` whose word is the first at `at` or after it, GAME_TOOL_VALUES for none
unsigned int game_tool_next(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int at);

// 1 where the line has no key for the value `value` and needs one, as the object has another value
int game_tool_needed(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int value);

// The new values laid against the line of the instance, inside the call that reads the text. The context is a
// GameToolEntry
void game_tool_line_read(const EachTextLengthCfg *args);

#endif
