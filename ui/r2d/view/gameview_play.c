// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_play.c: the Game tab and the keys of a game that plays (gameview_play.h). The state is one static record, as
// that of the play is (ui/r2d/game/game_editor.c)
#include "gameview_play.h"
#include "viewpanels.h"

#include "../../../includes/program/command_line/commands.h"
#include "../game/game_editor.h"
#include "cellularum_laboro/cellularum_laboro.h"

// Whether the game has the keys, and whether the last Play showed the Game in place of the Scene. Then the mode of Play
// and whether Unity Shortcuts is on
typedef struct
{
    int focused;
    int turned;
    unsigned int mode;
    int shortcuts;
} GameviewPlay;

static GameviewPlay s_play;

// 1 where the game plays, with a pause or not
static int play_runs(void)
{
    return EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = EMBED_NULL);
}

void gameview_play_focused(const GameviewPlayCfg *args)
{
    if (s_play.focused && !args->on)
    {
        // the game takes no release after this, and thus each key that is down lets go here
        EMBED_CALL(r2d_game_play.given, R2dGameEditorCfg, .input = &(Input){.type = INPUT_BLUR});
    }
    s_play.focused = args->on && play_runs();
}

void gameview_play_turned(const GameviewPlayCfg *args)
{
    (void)args;
    const unsigned int shown = EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u);
    const int runs = play_runs();
    if (runs && (s_play.mode == R2D_GAMEVIEW_PLAY_UNFOCUSED))
    {
        s_play.turned = 0;
        return;
    }
    if (runs)
    {
        s_play.turned = shown == R2D_MIDDLE_SCENE;
        EMBED_CALL(r2d_view_panels.middled, R2dViewPanelsCfg, .at = R2D_MIDDLE_GAME);
    }
    else if (s_play.turned && (shown == R2D_MIDDLE_GAME))
    {
        s_play.turned = 0;
        EMBED_CALL(r2d_view_panels.middled, R2dViewPanelsCfg, .at = R2D_MIDDLE_SCENE);
    }
    EMBED_CALL(gameview_play.focused, GameviewPlayCfg, .on = runs);
}

int gameview_play_listens(const GameviewPlayCfg *args)
{
    (void)args;
    return s_play.focused && play_runs() &&
           (EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u) == R2D_MIDDLE_GAME);
}

int gameview_play_given(const GameviewPlayCfg *args)
{
    const unsigned int type = args->input->type;
    const int pad = (type >= INPUT_PAD_BUTTON) && (type <= INPUT_PAD_LEFT);
    const int key = (type == INPUT_KEY_PRESSED) || (type == INPUT_KEY_RELEASED) || (type == INPUT_BLUR);
    if ((!pad && !key) || !gameview_play_listens(args))
    {
        return 0;
    }
    EMBED_CALL(r2d_game_play.given, R2dGameEditorCfg, .input = args->input);
    return 1;
}

int gameview_play_keyed(const GameviewPlayCfg *args)
{
    const int editor =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->name, .cap = LABEL_MAX_LEN, .other = "Mod+") ||
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->name, .cap = LABEL_MAX_LEN, .other = "Alt+");
    return !editor && !s_play.shortcuts && gameview_play_listens(args);
}

void gameview_play_moded(const GameviewPlayCfg *args)
{
    s_play.mode = (args->at < R2D_GAMEVIEW_PLAYS) ? args->at : s_play.mode;
}

unsigned int gameview_play_mode(const GameviewPlayCfg *args)
{
    (void)args;
    return s_play.mode;
}

void gameview_play_shortcuts(const GameviewPlayCfg *args)
{
    s_play.shortcuts = args->on != 0;
}

int gameview_play_shortcut(const GameviewPlayCfg *args)
{
    (void)args;
    return s_play.shortcuts;
}

int gameview_play_maximized(const GameviewPlayCfg *args)
{
    (void)args;
    return (s_play.mode == R2D_GAMEVIEW_PLAY_MAXIMIZED) && play_runs() &&
           !EMBED_CALL(r2d_game_play.pausing, R2dGameEditorCfg, .key = EMBED_NULL) &&
           (EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u) == R2D_MIDDLE_GAME);
}
