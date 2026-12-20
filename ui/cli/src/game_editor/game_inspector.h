// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.h: the inspector of the game editor, which game_editor.c alone reaches (game_inspector.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row
#ifndef CLI_GAME_INSPECTOR_H
#define CLI_GAME_INSPECTOR_H
#include "../../../../includes/reddo/reddo2d/play.h"
#include "game_editor.h"

typedef struct GameInspectorCfg GameInspectorCfg;

// The rows of the selection `selected` of `game`, read from the `length` bytes at `text`. The rows of the line
// `point_line` at `point_at` come last, where that line is not 0. A selection of CLI_GAME_EDITOR_NONE leaves the rows
// of the head, then the rows of the layers of the map of the room `room` of `play_read` (game_layer_rows.h). Each blend
// style and scale that a line gives shows its rows, and each other shows one row.
// An edit ends where its row no longer stands
void game_inspector_read(const GameInspectorCfg *args);
// the rows and the edit gone, as a close or a refusal of the game leaves them
void game_inspector_cleared(const GameInspectorCfg *args);
// the count of the rows, the edit and its field into `shown_out`
void game_inspector_shown(const GameInspectorCfg *args);
// The key `name` to the edit of the view `key`, as cli_game_editor_keyed gives it. Where no edit is open, the answer
// gives CLI_GAME_EDITOR_PASSED
int game_inspector_keyed(const GameInspectorCfg *args);
// the UTF-16 units of the `bytes` bytes of UTF-8 at `text`, as the view counts its columns
unsigned long long game_inspector_units(const char *text, unsigned long long bytes);

struct GameInspectorCfg
{
    const Reddo2dGame *game;
    unsigned int selected;
    const char *text;
    unsigned long long length;
    CliGameEditorShown *shown_out;
    unsigned int point_at;
    unsigned int point_line;
    const char *key;
    const char *name;
    const Reddo2dPlay *play_read;
    unsigned int room;
};

#endif
