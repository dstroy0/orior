// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_play.h: the Game tab of the game view while the game plays, with the Play Focused of the Unity editor. Play
// shows the Game in place of the Scene, and the keys go to the game. The end of the play shows the Scene again, where
// Play left it.
//
// A press on the frame of the Game gives it the keys. A press on another part of the view takes them back, and each key
// that is down lets go (gameview_play.c)
#ifndef R2D_GAMEVIEW_PLAY_H
#define R2D_GAMEVIEW_PLAY_H
#include "../../../includes/window/input_event.h"

typedef struct GameviewPlayCfg GameviewPlayCfg;

// the tab and the keys set for the play that a command started or ended
void gameview_play_turned(const GameviewPlayCfg *args);
// The keys given to the game where `on` is 1 and the game plays, and else taken back
void gameview_play_focused(const GameviewPlayCfg *args);
// 1 where the game has the keys, plays, and is on show, else 0
int gameview_play_listens(const GameviewPlayCfg *args);
// The input `input` given to the game where it is a key, a pad or a blur, and the game has the keys. 1 where the game
// took it, or 0
int gameview_play_given(const GameviewPlayCfg *args);
// 1 where the key `name` of the editor is one of the game. A name that begins with Mod or Alt stays with the editor
int gameview_play_keyed(const GameviewPlayCfg *args);

struct GameviewPlayCfg
{
    int on;
    const Input *input;
    const char *name;
};

typedef struct
{
    void (*turned)(const GameviewPlayCfg *args);
    void (*focused)(const GameviewPlayCfg *args);
    int (*listens)(const GameviewPlayCfg *args);
    int (*given)(const GameviewPlayCfg *args);
    int (*keyed)(const GameviewPlayCfg *args);
} GameviewPlayNs;
EMBED_TABLE_LAYOUT(GameviewPlayNs, turned, focused, listens, given, keyed);
EMBED_TABLE_STORAGE GameviewPlayNs gameview_play EMBED_UNUSED = {
    .turned = gameview_play_turned,
    .focused = gameview_play_focused,
    .listens = gameview_play_listens,
    .given = gameview_play_given,
    .keyed = gameview_play_keyed,
};

#endif
