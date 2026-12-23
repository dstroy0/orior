// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_state.h: the state of the Scene as a text, which the reader of a game has back at its next open. The Unity
// editor keeps the same state in the folder Library of a project. The text is no part of the game.
//
// It has a line for each of these: the tool, the camera, Grid and Snap, the View Options and the switch of the eyes.
// Then come the rows of the Hierarchy, each with its identity. A row has a line where its arrow, its hand or its eye is
// not as at the start. The default parent has a line too. A row that the game no longer has is no fault (game_state.c)
#ifndef R2D_GAME_STATE_H
#define R2D_GAME_STATE_H
#include "embed_types.h"

#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

typedef struct R2dSceneStateCfg R2dSceneStateCfg;

// the bytes that a text of the state can take, with the 0 at the end (game_editor.c)
unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args);
// The state of the open editor onto `out`. 1, or 0 where the editor shows no game (game_editor.c)
int r2d_scene_state_written(const R2dSceneStateCfg *args);
// The `length` bytes at `text` put into the open editor. A line that no state has changes nothing. 1, or 0 where the
// editor shows no game yet (game_editor.c)
int r2d_scene_state_read(const R2dSceneStateCfg *args);

struct R2dSceneStateCfg
{
    VerbaLinea *out;
    const char *text;
    unsigned int length;
};

typedef struct
{
    unsigned long long (*room)(const R2dSceneStateCfg *args);
    int (*written)(const R2dSceneStateCfg *args);
    int (*read)(const R2dSceneStateCfg *args);
} R2dSceneStateNs;
EMBED_TABLE_LAYOUT(R2dSceneStateNs, room, written, read);
EMBED_TABLE_STORAGE R2dSceneStateNs r2d_scene_state EMBED_UNUSED = {
    .room = r2d_scene_state_room,
    .written = r2d_scene_state_written,
    .read = r2d_scene_state_read,
};

// the three calls inside the editor alone, for a tree that shows its rows
unsigned long long game_state_room(const R2dSceneStateCfg *args);
void game_state_written(const R2dSceneStateCfg *args);
void game_state_read(const R2dSceneStateCfg *args);

#endif
