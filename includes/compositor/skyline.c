// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skyline.c: the fit and the take of a box on a skyline. A fit walks the segments once from each start. A take puts one
// segment in, cuts the segments that the box covers, and joins the segments of one height side by side
#include "skyline.h"

void gui_skyline_cleared(const GuiSkylineCfg *args)
{
    GuiSkyline *const skyline = args->skyline;
    skyline->segments = 1u;
    skyline->segment_x[0] = 0u;
    skyline->segment_y[0] = 0u;
    // the width of a page is 65535 at most, inside 16 bits
    skyline->segment_width[0] = (embed_u16)skyline->page_width;
}

embed_u32 gui_skyline_fit(const GuiSkylineCfg *args)
{
    const GuiSkyline *const skyline = args->skyline_read;
    embed_u32 best = skyline->segments;
    embed_u32 best_x = 0u;
    embed_u32 best_y = skyline->page_height;
    for (embed_u32 start = 0u; start < skyline->segments; start += 1u)
    {
        const embed_u32 x = skyline->segment_x[start];
        if ((x + args->width) > skyline->page_width)
        {
            break;
        }
        embed_u32 y = 0u;
        embed_u32 covered = 0u;
        embed_u32 at = start;
        while ((covered < args->width) && (at < skyline->segments))
        {
            y = (skyline->segment_y[at] > y) ? skyline->segment_y[at] : y;
            covered += skyline->segment_width[at];
            at += 1u;
        }
        if ((covered >= args->width) && ((y + args->height) <= skyline->page_height) && (y < best_y))
        {
            best = start;
            best_x = x;
            best_y = y;
        }
    }
    *args->x_out = best_x;
    *args->y_out = best_y;
    return best;
}

// the segment `at` of the skyline taken out, and each segment after it moved down one place
static void skyline_segment_removed(GuiSkyline *skyline, embed_u32 at)
{
    for (embed_u32 move = at; (move + 1u) < skyline->segments; move += 1u)
    {
        skyline->segment_x[move] = skyline->segment_x[move + 1u];
        skyline->segment_y[move] = skyline->segment_y[move + 1u];
        skyline->segment_width[move] = skyline->segment_width[move + 1u];
    }
    skyline->segments -= 1u;
}

void gui_skyline_taken(const GuiSkylineCfg *args)
{
    GuiSkyline *const skyline = args->skyline;
    const embed_u32 x = skyline->segment_x[args->at];
    const embed_u32 right = x + args->width;
    for (embed_u32 move = skyline->segments; move > args->at; move -= 1u)
    {
        skyline->segment_x[move] = skyline->segment_x[move - 1u];
        skyline->segment_y[move] = skyline->segment_y[move - 1u];
        skyline->segment_width[move] = skyline->segment_width[move - 1u];
    }
    skyline->segments += 1u;
    // the places of a page are 65535 at most, inside 16 bits
    skyline->segment_x[args->at] = (embed_u16)x;
    skyline->segment_y[args->at] = (embed_u16)(*args->y_out + args->height);
    skyline->segment_width[args->at] = (embed_u16)args->width;
    const embed_u32 next = args->at + 1u;
    // the segments that the box covers go, until one starts past it or reaches past it
    int covered = 1;
    while (covered && (next < skyline->segments))
    {
        const embed_u32 start = skyline->segment_x[next];
        const embed_u32 end = start + skyline->segment_width[next];
        if (start >= right)
        {
            covered = 0;
            continue;
        }
        if (end > right)
        {
            skyline->segment_x[next] = (embed_u16)right;
            skyline->segment_width[next] = (embed_u16)(end - right);
            covered = 0;
            continue;
        }
        skyline_segment_removed(skyline, next);
    }
    for (embed_u32 at = 0u; (at + 1u) < skyline->segments;)
    {
        if (skyline->segment_y[at] == skyline->segment_y[at + 1u])
        {
            skyline->segment_width[at] = (embed_u16)(skyline->segment_width[at] + skyline->segment_width[at + 1u]);
            skyline_segment_removed(skyline, at + 1u);
            continue;
        }
        at += 1u;
    }
}
