// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_options.c: the View Options of the Scene (game_options.h). The state is one static record, as that of the grid
// is (game_snap.c)
#include "game_options.h"

// the switches. At the start each one is on, but for that of the panel
typedef struct
{
    int on[R2D_OPTIONS];
} GameOptions;

static GameOptions s_options = {.on = {1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1}};

int r2d_scene_options_on(const R2dSceneOptionsCfg *args)
{
    return (args->at < R2D_OPTIONS) && s_options.on[args->at];
}

void game_options_switched(const R2dSceneOptionsCfg *args)
{
    if (args->at < R2D_OPTIONS)
    {
        s_options.on[args->at] = !s_options.on[args->at];
    }
}
