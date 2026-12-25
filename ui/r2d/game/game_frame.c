// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the calls of game_frame.h, with the steps that only they take
#include "game_frame.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the cell of `cell` given back, with no raster left
void game_frame_released(GameFrameCell *cell)
{
    if (cell->raster.pixels != NULL)
    {
        g_platform_guard->buf_release(cell->raster.pixels, g_game_editor_owner);
    }
    *cell = (GameFrameCell){.room = 0ULL};
}

// The raster of `cell` at `width` by `height`, in a cell with the room for `room` pixels at least. 1, or 0 where the
// pool has no cell
int game_frame_sized(GameFrameCell *cell, unsigned int width, unsigned int height, unsigned long long room)
{
    if ((unsigned long long)width * height > cell->room)
    {
        game_frame_released(cell);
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

// the four channels of a pixel, each in 16 bits of a word
#define FRAME_CHANNELS 0x00ff00ffu

// Each pixel of the cell `mean`, `mean_width` pixels wide, that the box `box` of the raster `frame` covers. It is the
// mean of the `shrink` by `shrink` pixels of its square of `frame`, each channel rounded to the nearest
void game_frame_averaged(const Raster *frame, Color *mean, unsigned int mean_width, CompositorRect box,
                         unsigned int shrink)
{
    const embed_u32 area = shrink * shrink;
    // the box lies inside the frame, and its sides are above 0
    const unsigned int left = (unsigned int)box.x / shrink;
    const unsigned int top = (unsigned int)box.y / shrink;
    const unsigned int right = ((unsigned int)(box.x + box.width) + shrink - 1u) / shrink;
    const unsigned int bottom = ((unsigned int)(box.y + box.height) + shrink - 1u) / shrink;
    const unsigned int wide = frame->width;
    for (unsigned int row = top; row < bottom; row += 1u)
    {
        Color *const out = mean + ((unsigned long long)row * mean_width);
        for (unsigned int column = left; column < right; column += 1u)
        {
            const Color *from =
                frame->pixels + ((unsigned long long)row * shrink * wide) + ((unsigned long long)column * shrink);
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
