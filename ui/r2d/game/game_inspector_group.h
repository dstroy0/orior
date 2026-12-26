// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_group.h: the rows of the inspector for a selection of more than one instance, inside the inspector
// alone (game_inspector.h). The rows are those of the active instance, as in the Unity editor. A row is `mixed` where
// its value differs between the selected ones. An edit of a row goes to each of them (game_inspector_group.c). Each
// call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_INSPECTOR_GROUP_H
#define R2D_GAME_INSPECTOR_GROUP_H
#include "game_editor.h"

// The rows of the inspector for a selection of more than one instance, inside the inspector
// alone (game_editor.h). The rows are those of the active instance, as in the Unity editor. A row is `mixed` where
// its value differs between the selected ones. An edit of a row goes to each of them (game_editor.c).
//
// The kinds here are the first three of game_editor.h: the instance, its object and its light

typedef struct GameInspectorGroupCfg GameInspectorGroupCfg;

struct GameInspectorGroupCfg
{
    const Reddo2dGame *game;
    unsigned int index;
    const char *text;
    unsigned long long length;
    unsigned int kind;
    unsigned int word;
    const char *key;
    const char *field;
    unsigned int field_length;
    int states;
    int active;
};

// the light of the object of the instance `at`, REDDO2D_NONE for none
unsigned int game_group_lamp(const Reddo2dGame *game, unsigned int at);

// The keys of the line at `at` of the `length` bytes at `text` into `keys`. The answer is the count of them, 0 where
// the line does not read
unsigned int game_group_keyed(const char *text, unsigned long long length, unsigned int at, Reddo2dGameKey *keys);

// 1 where two keys of the text `text` have one value: both lines give the same bytes, or neither of them gives one
int game_group_alike(const char *text, const Reddo2dGameKey *one, const Reddo2dGameKey *other);

// 1 where the value `word` of the instances `one` and `other` differs
int game_group_differs(const Reddo2dPlacement *one, const Reddo2dPlacement *other, unsigned int word);

// the end of the line that begins at `at`
unsigned int game_group_end(const EachTextLengthCfg *args, unsigned int at);

#endif
