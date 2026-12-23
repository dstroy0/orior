// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_play.c: the play of the game editor (game_play.h), with the calls of the editor that turn it (game_editor.h).
// Its state is one static record, as that of the 2D profiler is (game_profile.c)
#include "game_play.h"
#include "game_editor.h"

// The play: whether the game plays, and whether the open of the 2D profiler started that play. Then whether the pause
// is on, and whether the world owes one step. Then whether the next read of the clock drops its time, as after a pause.
// Then whether the world must begin again. Last, whether Mute Audio is on
typedef struct
{
    unsigned int playing;
    unsigned int profiled;
    unsigned int paused;
    unsigned int owed;
    unsigned int dropped;
    unsigned int again;
    unsigned int muted;
} GamePlay;

static GamePlay s_play;

// the play started or ended. The world begins again with each of them, and a pause that is on stays on
static void play_turned(unsigned int playing)
{
    s_play.playing = playing;
    s_play.owed = 0u;
    s_play.dropped = 1u;
    s_play.again = 1u;
}

void r2d_game_editor_played(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.profiled = 0u;
    play_turned((s_play.playing == 0u) ? 1u : 0u);
}

void r2d_game_editor_paused(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.paused = (s_play.paused == 0u) ? 1u : 0u;
    s_play.owed = 0u;
    s_play.dropped = 1u;
}

void r2d_game_editor_stepped(const R2dGameEditorCfg *args)
{
    (void)args;
    if (s_play.playing != 0u)
    {
        s_play.paused = 1u;
        s_play.owed = 1u;
    }
}

void r2d_game_editor_muted(const R2dGameEditorCfg *args)
{
    s_play.muted = args->on ? 1u : 0u;
}

int r2d_game_editor_muting(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.muted != 0u;
}

int r2d_game_editor_playing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.playing != 0u;
}

int r2d_game_editor_pausing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.paused != 0u;
}

void game_play_profiled(const GamePlayCfg *args)
{
    if (args->on && (s_play.playing == 0u))
    {
        s_play.profiled = 1u;
        play_turned(1u);
    }
    else if (!args->on && (s_play.profiled != 0u))
    {
        s_play.profiled = 0u;
        play_turned(0u);
    }
}

int game_play_moving(const GamePlayCfg *args)
{
    (void)args;
    return (s_play.playing != 0u) && ((s_play.paused == 0u) || (s_play.owed != 0u));
}

unsigned int game_play_due(const GamePlayCfg *args)
{
    if (!game_play_moving(args))
    {
        return 0u;
    }
    if (s_play.paused != 0u)
    {
        s_play.owed = 0u;
        return 1u;
    }
    const unsigned int due = EMBED_CALL(reddo2d_runner.due, Reddo2dRunnerCfg, .runner = args->runner);
    const unsigned int steps = (s_play.dropped != 0u) ? 0u : due;
    s_play.dropped = 0u;
    return steps;
}

unsigned int game_play_sound(const GamePlayCfg *args)
{
    (void)args;
    return (s_play.paused != 0u) ? AUDIO_PAUSED : ((s_play.muted != 0u) ? AUDIO_MUTED : AUDIO_SOUNDING);
}

int game_play_again(const GamePlayCfg *args)
{
    (void)args;
    const int again = s_play.again != 0u;
    s_play.again = 0u;
    return again;
}
