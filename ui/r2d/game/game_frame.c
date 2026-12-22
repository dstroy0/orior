// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the frame of the room in the game editor (game_frame.h). The draw copies the show of the game
// compositor (game_compositor/game_frame.c) at the scale of the view. The cell of the frame is on the persistent tier.
// The frame lives as long as the game of the editor, as the view of the runner does
#include "game_frame.h"

#include "game_editor.h"
#include "memoria_operor/memoria_operor.h"

// the frame, with no pixels where no game runs
static Raster s_frame;

void game_frame_cleared(const GameFrameCfg *args)
{
    (void)args;
    if (s_frame.pixels != NULL)
    {
        g_platform_guard->buf_release(s_frame.pixels, g_game_editor_owner);
    }
    s_frame = (Raster){.width = 0u, .height = 0u};
}

int game_frame_drawn(const GameFrameCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Raster *const view = &runner->view;
    if ((s_frame.pixels == NULL) || (s_frame.width != view->width) || (s_frame.height != view->height))
    {
        game_frame_cleared(args);
        Color *const pixels = (Color *)g_platform_guard->persistent_buf_alloc(
            (unsigned long long)view->width * view->height * sizeof(Color), g_game_editor_owner);
        if (pixels == NULL)
        {
            return 0;
        }
        s_frame = (Raster){.width = view->width, .height = view->height, .pixels = pixels};
    }
    // the sides of a view are far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = runner, .left = 0, .top = 0, .clip = clip, .whole = 0u,
               .box_out = &texts, .made_out = &made);
    if ((made.width <= 0) || (made.height <= 0))
    {
        return 1;
    }
    // the box of the tiles lies inside the view, and its sides are above 0, as tested
    const unsigned int left = (unsigned int)made.x;
    const unsigned int top = (unsigned int)made.y;
    for (unsigned int row = 0u; row < (unsigned int)made.height; row += 1u)
    {
        const unsigned long long at = ((unsigned long long)(top + row) * view->width) + left;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_frame.pixels + at, .src = view->pixels + at,
                   .bytes = (unsigned long long)(unsigned int)made.width * sizeof(Color));
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &runner->play.scene,
                     .compositor = &runner->compositor, .raster = &s_frame, .clip = made);
    return 1;
}

int r2d_game_editor_row(const WindowImageRowCfg *args)
{
    const int inside = (s_frame.pixels != NULL) && (args->y < s_frame.height) && (args->x <= s_frame.width) &&
                       (args->width <= s_frame.width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = s_frame.pixels + ((unsigned long long)args->y * s_frame.width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(Color));
    return 1;
}
