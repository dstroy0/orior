// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the frame of the room in the game editor (game_frame.h). The draw copies the show of the game
// compositor (game_compositor/game_frame.c) at the scale of the view. The cell of the frame is on the persistent tier.
// The frame lives as long as the game of the editor, as the view of the runner does.
//
// A Scene with a zoom below 1 has a second raster, which holds the mean of each square of the frame. Both rasters take
// their cells at the room that the runner has. Thus a panel that grows by a few pixels takes no new cell. A game with
// an upscale shows its picture in place of its view, and the frame then takes the pixels of that picture
#include "game_frame.h"

#include "game_editor.h"
#include "memoria_operor/memoria_operor.h"

// the four channels of a pixel, each in 16 bits of a word
#define FRAME_CHANNELS 0x00ff00ffu

// A raster of the frame, and the pixels that its cell has the room for
typedef struct
{
    Raster raster;
    unsigned long long room;
} GameFrameCell;

// The frame with the texts of the game over it. Then its mean, with no pixels while one pixel of the frame is one pixel
// of the window
static GameFrameCell s_frame;
static GameFrameCell s_mean;

// the cell of `cell` given back, with no raster left
static void frame_released(GameFrameCell *cell)
{
    if (cell->raster.pixels != NULL)
    {
        g_platform_guard->buf_release(cell->raster.pixels, g_game_editor_owner);
    }
    *cell = (GameFrameCell){.room = 0ULL};
}

void game_frame_cleared(const GameFrameCfg *args)
{
    (void)args;
    // the last cell taken goes first
    frame_released(&s_mean);
    frame_released(&s_frame);
}

// The raster of `cell` at `width` by `height`, in a cell with the room for `room` pixels at least. 1, or 0 where the
// pool has no cell
static int frame_sized(GameFrameCell *cell, unsigned int width, unsigned int height, unsigned long long room)
{
    if ((unsigned long long)width * height > cell->room)
    {
        frame_released(cell);
        // The raster lasts from frame to frame, past this call: the persistent tier
        cell->raster.pixels =
            (Color *)g_platform_guard->persistent_buf_alloc(room * sizeof(Color), g_game_editor_owner);
        if (cell->raster.pixels == NULL)
        {
            return 0;
        }
        cell->room = room;
    }
    cell->raster.width = width;
    cell->raster.height = height;
    return 1;
}

// Each pixel of the mean that the box `box` of the frame covers. It is the mean of the `shrink` by `shrink` pixels of
// its square, each channel rounded to the nearest
static void frame_averaged(CompositorRect box, unsigned int shrink)
{
    const embed_u32 area = shrink * shrink;
    // the box lies inside the frame, and its sides are above 0
    const unsigned int left = (unsigned int)box.x / shrink;
    const unsigned int top = (unsigned int)box.y / shrink;
    const unsigned int right = ((unsigned int)(box.x + box.width) + shrink - 1u) / shrink;
    const unsigned int bottom = ((unsigned int)(box.y + box.height) + shrink - 1u) / shrink;
    const unsigned int wide = s_frame.raster.width;
    for (unsigned int row = top; row < bottom; row += 1u)
    {
        Color *const out = s_mean.raster.pixels + ((unsigned long long)row * s_mean.raster.width);
        for (unsigned int column = left; column < right; column += 1u)
        {
            const Color *from = s_frame.raster.pixels + ((unsigned long long)row * shrink * wide) +
                                ((unsigned long long)column * shrink);
            // a square has 64 pixels at most, and thus each sum of a channel stays inside its 16 bits
            embed_u32 even = 0u;
            embed_u32 odd = 0u;
            for (unsigned int line = 0u; line < shrink; line += 1u)
            {
                for (unsigned int at = 0u; at < shrink; at += 1u)
                {
                    even += from[at] & FRAME_CHANNELS;
                    odd += (from[at] >> 8u) & FRAME_CHANNELS;
                }
                from += wide;
            }
            const embed_u32 blue = ((even & 0xffffu) + (area / 2u)) / area;
            const embed_u32 red = ((even >> 16u) + (area / 2u)) / area;
            const embed_u32 green = ((odd & 0xffffu) + (area / 2u)) / area;
            const embed_u32 alpha = ((odd >> 16u) + (area / 2u)) / area;
            out[column] = (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
        }
    }
}

int game_frame_drawn(const GameFrameCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Raster *const view = runner->shown;
    const unsigned int shrink = args->shrink;
    const CompositorLimitsCfg *const limits = &runner->compositor.limits;
    const unsigned long long cells = (unsigned long long)limits->width_max * limits->height_max;
    const unsigned long long pixels = (unsigned long long)view->width * view->height;
    const unsigned long long room = (cells > pixels) ? cells : pixels;
    const int resized = (s_frame.raster.pixels == NULL) || (s_frame.raster.width != view->width) ||
                        (s_frame.raster.height != view->height) ||
                        ((shrink > 1u) && (s_mean.raster.width != view->width / shrink));
    if (shrink == 1u)
    {
        frame_released(&s_mean);
    }
    if (!frame_sized(&s_frame, view->width, view->height, room) ||
        ((shrink > 1u) && !frame_sized(&s_mean, view->width / shrink, view->height / shrink,
                                       room / ((unsigned long long)shrink * shrink) + 1ULL)))
    {
        return 0;
    }
    // the sides of a view are far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = runner, .left = 0, .top = 0, .clip = clip, .whole = 0u,
               .box_out = &texts, .made_out = &made, .hidden = args->hidden);
    made = resized ? clip : made;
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
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_frame.raster.pixels + at, .src = view->pixels + at,
                   .bytes = (unsigned long long)(unsigned int)made.width * sizeof(Color));
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &runner->play.scene,
                     .compositor = &runner->compositor, .raster = &s_frame.raster, .clip = made);
    if (shrink > 1u)
    {
        frame_averaged(made, shrink);
    }
    return 1;
}

int r2d_game_editor_row(const WindowImageRowCfg *args)
{
    const Raster *const frame = (s_mean.raster.pixels != NULL) ? &s_mean.raster : &s_frame.raster;
    const int inside = (frame->pixels != NULL) && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= frame->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = frame->pixels + ((unsigned long long)args->y * frame->width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(Color));
    return 1;
}
