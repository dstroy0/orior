// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_play.h: the Game tab of the game view while the game plays, with the Play Focused of the Unity editor. Play
// shows the Game in place of the Scene, and the keys go to the game. The end of the play shows the Scene again, where
// Play left it.
//
// A press on the frame of the Game gives it the keys. A press on another part of the view takes them back, and each key
// that is down lets go.
//
// The mode Play Maximized gives the Game the whole work through the play, and a pause gives the panels back. The mode
// Play Unfocused leaves the tab and the keys as they are. With Unity Shortcuts on, a key of the game goes to the editor
// too (gameview_play.c)
#ifndef R2D_GAMEVIEW_PLAY_H
#define R2D_GAMEVIEW_PLAY_H
#include "../../../includes/window/input_event.h"

typedef struct GameviewPlayCfg GameviewPlayCfg;

// the modes of Play, as the menu of the Game view of the Unity editor has them
#define R2D_GAMEVIEW_PLAY_FOCUSED 0u
#define R2D_GAMEVIEW_PLAY_MAXIMIZED 1u
#define R2D_GAMEVIEW_PLAY_UNFOCUSED 2u
#define R2D_GAMEVIEW_PLAYS 3u

// the tab and the keys set for the play that a command started or ended
void gameview_play_turned(const GameviewPlayCfg *args);
// The keys given to the game where `on` is 1 and the game plays, and else taken back
void gameview_play_focused(const GameviewPlayCfg *args);
// 1 where the game has the keys, plays, and is on show, else 0
int gameview_play_listens(const GameviewPlayCfg *args);
// The input `input` given to the game where it is a key, a pad or a blur, and the game has the keys. 1 where the game
// took it, or 0
int gameview_play_given(const GameviewPlayCfg *args);
// 1 where the key `name` of the editor is one of the game alone. A name that begins with Mod or Alt stays with the
// editor, and each name does while Unity Shortcuts is on
int gameview_play_keyed(const GameviewPlayCfg *args);
// the mode `at` of Play set, for the next play. A mode past the last sets nothing
void gameview_play_moded(const GameviewPlayCfg *args);
// the mode of Play
unsigned int gameview_play_mode(const GameviewPlayCfg *args);
// Unity Shortcuts on where `on` is 1, or off
void gameview_play_shortcuts(const GameviewPlayCfg *args);
// 1 where Unity Shortcuts is on, else 0
int gameview_play_shortcut(const GameviewPlayCfg *args);
// 1 where the Game has the whole work: Play Maximized with the Game on show, and no pause. Else 0
int gameview_play_maximized(const GameviewPlayCfg *args);

struct GameviewPlayCfg
{
    int on;
    const Input *input;
    const char *name;
    unsigned int at;
};

typedef struct
{
    void (*turned)(const GameviewPlayCfg *args);
    void (*focused)(const GameviewPlayCfg *args);
    int (*listens)(const GameviewPlayCfg *args);
    int (*given)(const GameviewPlayCfg *args);
    int (*keyed)(const GameviewPlayCfg *args);
    void (*moded)(const GameviewPlayCfg *args);
    unsigned int (*mode)(const GameviewPlayCfg *args);
    void (*shortcuts)(const GameviewPlayCfg *args);
    int (*shortcut)(const GameviewPlayCfg *args);
    int (*maximized)(const GameviewPlayCfg *args);
} GameviewPlayNs;
EMBED_TABLE_LAYOUT(GameviewPlayNs, turned, focused, listens, given, keyed, moded, mode, shortcuts, shortcut, maximized);
EMBED_TABLE_STORAGE GameviewPlayNs gameview_play EMBED_UNUSED = {
    .turned = gameview_play_turned,
    .focused = gameview_play_focused,
    .listens = gameview_play_listens,
    .given = gameview_play_given,
    .keyed = gameview_play_keyed,
    .moded = gameview_play_moded,
    .mode = gameview_play_mode,
    .shortcuts = gameview_play_shortcuts,
    .shortcut = gameview_play_shortcut,
    .maximized = gameview_play_maximized,
};

#endif
