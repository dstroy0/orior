// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_region.c: the outlines of the selection and the rectangle of a drag (gameview_region.h). The draw of the
// lines copies that of the bodies of the physics (gameview.c)
#include "gameview_region.h"

#include "../game/game_options.h"
#include "../game/game_region.h"

// the four lines round `corner` over the frame at `place`, in `color`
static void region_lines_draw(const WorkCfg *args, Rect place, int corner[4][2], Color color)
{
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        const int *const from = corner[edge];
        const int *const to = corner[(edge + 1u) % 4u];
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = color,
                   .x0 = place.x + from[0], .y0 = place.y + from[1], .x1 = place.x + to[0], .y1 = place.y + to[1],
                   .clip = args->rect);
    }
}

void gameview_outlines_draw(const WorkCfg *args, Rect place)
{
    const unsigned int marked = EMBED_CALL(r2d_game_region.marked, R2dGameRegionCfg, .index = 0u);
    const int on = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_OUTLINE);
    const unsigned int count = on ? marked : 0u;
    // the instances below come first, and thus the outline of a selected one stands over theirs
    for (unsigned int mark = R2D_GAME_REGION_BELOW; mark != R2D_GAME_REGION_NONE; mark -= 1u)
    {
        const Color color = (mark == R2D_GAME_REGION_CHOSEN) ? args->palette->signal : args->palette->link;
        for (unsigned int index = 0u; index < count; index += 1u)
        {
            int corner[4][2];
            if ((EMBED_CALL(r2d_game_region.mark, R2dGameRegionCfg, .index = index) == mark) &&
                EMBED_CALL(r2d_game_region.outlined, R2dGameRegionCfg, .index = index, .corner_out = corner))
            {
                region_lines_draw(args, place, corner, color);
            }
        }
    }
}

void gameview_region_draw(const WorkCfg *args, Rect place)
{
    int box[4];
    if (EMBED_CALL(r2d_game_region.boxed, R2dGameRegionCfg, .box_out = box))
    {
        int corner[4][2] = {{box[0], box[1]}, {box[2], box[1]}, {box[2], box[3]}, {box[0], box[3]}};
        region_lines_draw(args, place, corner, args->palette->guide);
    }
}
