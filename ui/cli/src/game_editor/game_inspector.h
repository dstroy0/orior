// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.h: the inspector of the game editor, which game_editor.c alone reaches (game_inspector.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row
#ifndef CLI_GAME_INSPECTOR_H
#define CLI_GAME_INSPECTOR_H
#include "game_editor.h"

typedef struct GameInspectorCfg GameInspectorCfg;

// The rows of the selection `selected` of `game`, read from the `length` bytes at `text`. A selection of
// CLI_GAME_EDITOR_NONE leaves no rows. An edit ends where its row no longer stands
void game_inspector_read(const GameInspectorCfg *args);
// the rows and the edit gone, as a close or a refusal of the game leaves them
void game_inspector_cleared(const GameInspectorCfg *args);
// the count of the rows, the edit and its field into `shown_out`
void game_inspector_shown(const GameInspectorCfg *args);

struct GameInspectorCfg
{
    const Reddo2dGame *game;
    unsigned int selected;
    const char *text;
    unsigned long long length;
    CliGameEditorShown *shown_out;
};

#endif
