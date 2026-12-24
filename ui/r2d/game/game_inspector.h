// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.h: the inspector of the game editor, which game_editor.c alone reaches (game_inspector.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row
#ifndef R2D_GAME_INSPECTOR_H
#define R2D_GAME_INSPECTOR_H
#include "../../../includes/reddo/reddo2d/play.h"
#include "game_editor.h"
#include "game_tree.h"

typedef struct GameInspectorCfg GameInspectorCfg;

// The rows of the selection of `game`, the row of the kind `kind` and the index `index` of the Hierarchy
// (game_tree.h). They come from the `length` bytes at `text`:
// - an instance has the rows of its line, of its object and of the light that the object carries.
// - a light has the rows of its line, whether an object carries it or not.
// - a layer of the map of the room `room` of `play_read` has its own rows (game_layer_rows.h).
// - the room has the rows of the head, then the rows of each layer. Each blend style and scale that a line gives shows
//   its rows, and each other shows one row. The last row of the head is the Current Pixel Ratio.
// - more than one selected instance have the rows of the active one, `index`. The rows of the light show where each
//   object has one. An edit goes to each selected instance (game_inspector_group.h).
// The rows of the line `point_line` at `point_at` come after those of an instance, where that line is not 0. An edit
// ends where its row no longer stands
void game_inspector_read(const GameInspectorCfg *args);
// the rows and the edit gone, as a close or a refusal of the game leaves them
void game_inspector_cleared(const GameInspectorCfg *args);
// The edit of the name of the active instance begun. It goes to that instance alone, where a press on the row of the
// name names each selected one. 1, or 0 where the selection is no instance
int game_inspector_renamed(const GameInspectorCfg *args);
// The state `active_self` of the active instance turned round, in the text of the view `key`, or in the world while the
// game plays. Each selected instance gets the new state. The key goes out of a line where the state is then that of the
// object. 1 where a state changed
int game_inspector_toggled(const GameInspectorCfg *args);
// The count of the rows, the edit and its field into `shown_out`. The Current Pixel Ratio takes the scale that
// `shown_out` has
void game_inspector_shown(const GameInspectorCfg *args);
// The key `name` to the edit of the view `key`, as r2d_game_editor_keyed gives it. Where no edit is open, the answer
// gives R2D_GAME_EDITOR_PASSED
int game_inspector_keyed(const GameInspectorCfg *args);
// the UTF-16 units of the `bytes` bytes of UTF-8 at `text`, as the view counts its columns
unsigned long long game_inspector_units(const char *text, unsigned long long bytes);

struct GameInspectorCfg
{
    const Reddo2dGame *game;
    unsigned int kind;
    unsigned int index;
    const char *text;
    unsigned long long length;
    R2dGameEditorShown *shown_out;
    unsigned int point_at;
    unsigned int point_line;
    const char *key;
    const char *name;
    const Reddo2dPlay *play_read;
    unsigned int room;
};

#endif
