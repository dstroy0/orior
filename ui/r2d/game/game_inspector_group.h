// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_group.h: the rows of the inspector for a selection of more than one instance, inside the inspector
// alone (game_inspector.h). The rows are those of the active instance, as in the Unity editor. A row is `mixed` where
// its value differs between the selected ones. An edit of a row goes to each of them (game_inspector_group.c).
//
// The kinds here are the first three of game_sections.h: the instance, its object and its light
#ifndef R2D_GAME_INSPECTOR_GROUP_H
#define R2D_GAME_INSPECTOR_GROUP_H
#include "../../../includes/reddo/reddo2d/game.h"

typedef struct GameInspectorGroupCfg GameInspectorGroupCfg;

// The selected instances of `game` read, where the instance `index` is the active one. The call compares the lines of
// their objects and of their lights in the `length` bytes at `text`. An `index` of REDDO2D_NONE leaves no group
void game_inspector_group_read(const GameInspectorGroupCfg *args);
// 1 where the selection has more than one instance, else 0
int game_inspector_group_several(const GameInspectorGroupCfg *args);
// 1 where the instance `index` is one of them, else 0
int game_inspector_group_has(const GameInspectorGroupCfg *args);
// 1 where each selected instance has a line of the kind `kind`, else 0
int game_inspector_group_shares(const GameInspectorGroupCfg *args);
// 1 where the value of the key `word` of the kind `kind` differs between the selected instances, else 0. The values of
// an instance count as the game reads them. The values of an object and of a light count as their lines write them.
// `index` is the active instance
int game_inspector_group_mixed(const GameInspectorGroupCfg *args);
// The `field_length` bytes at `field` written over the key `word` in each line of the kind `kind` that the selection
// has, in the text of the view `key`. With `states`, the field is the state `active_self` that `active` gives, and it
// is empty for an instance whose object has that state.
//
// All of the lines are one step of the undo. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN where the text stays. It is
// REDDO2D_WORD_COUNT for an empty field of a value with no key, and REDDO2D_NO_CELL with no room for the lines
unsigned int game_inspector_group_entered(const GameInspectorGroupCfg *args);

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

#endif
