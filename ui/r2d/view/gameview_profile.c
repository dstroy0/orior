// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_profile.c: the chart of the 2D profiler over the frame of the game view (gameview_profile.h). The width of a
// bar is the width of the frame over the count of the frames that the profiler can keep, 1 pixel at least. The clip of
// the chart cuts the oldest bars where the frame is too narrow for them
#include "gameview_profile.h"

void gameview_profile_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const int height = place.height / 4;
    const Rect ground = {place.x, place.y + place.height - height, place.width, height};
    const Rect chart = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = ground, .other = args->rect);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = chart,
               .color = args->palette->well);
    if ((shown->sample_most == 0ULL) || (height <= 0))
    {
        return;
    }
    // the count of the frames is a few hundred at most, far inside an int
    const int share = place.width / (int)R2D_GAME_EDITOR_SAMPLES;
    const int width = (share > 0) ? share : 1;
    for (unsigned int index = 0u; index < shown->samples; index += 1u)
    {
        unsigned long long sample = 0ULL;
        if (!EMBED_CALL(r2d_game_editor.sample, R2dGameEditorCfg, .index = index, .sample_out = &sample))
        {
            continue;
        }
        // a sample is the greatest at most. Thus a bar is the height of the chart at most, far inside an int
        const int tall = (int)(((double)sample * (double)height) / (double)shown->sample_most);
        const int back = (int)(shown->samples - index);
        const Rect bar = {place.x + place.width - (back * width), ground.y + height - tall, width, tall};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = bar, .other = chart),
                   .color = args->palette->link);
    }
}
