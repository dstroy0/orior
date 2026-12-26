// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_handle.h: the handles of the instances on the frame, inside the game editor alone
#ifndef R2D_GAME_HANDLE_H
#define R2D_GAME_HANDLE_H
#include "game_editor.h"

// The handles of the instances on the frame, inside the game editor alone (game_editor.c). A handle
// stands at the place of its instance, that of the world while the game plays (game_editor.h). The light of its object
// has a place beside it (game_editor.c)

typedef struct GameHandleCfg GameHandleCfg;

struct GameHandleCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int x;
    int y;
    R2dGameEditorHandle *handle_out;
};

#endif
