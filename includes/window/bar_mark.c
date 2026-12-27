// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bar_mark.c: the place of the mark from the numbers of the claim, and the icon of the program drawn there
#include "bar_mark.h"
#include "claim.h"
#include "icons.h"

// The square of the mark in the pixels of the page, by sixteen bits of fraction. Its side is thirty-two of the
// forty-two of the bar, fitted to its box and scaled to the height of the bar.
//
// Its place, where the claim does not move it: across, the padding of the bar less the width of the rule. Down, half
// of what the mark leaves of the inside of the bar, less the share of the fit at its top, scaled the same
#define BAR_MARK_SIDE_WORDS 2097152LL
#define BAR_MARK_LEFT_WORDS 489104LL
#define BAR_MARK_TOP_WORDS 609485LL

Rect bar_mark_rect(const BarMarkCfg *args)
{
    const long long scale = args->frame->scale;
    const long long claim = args->frame->claim.claim;
    const long long inset_sum = (long long)args->frame->claim.inset_top + (long long)args->frame->claim.inset_left;
    // the share of the side saved, a number of FIXED_ONE: the claim takes it, the head's and the left's insets give
    // it back
    const long long shrunk = FIXED_ONE - ((claim * (FIXED_ONE - inset_sum)) / FIXED_ONE);
    long long saved;
    if (shrunk < 0LL)
    {
        saved = 0LL;
    }
    else if (shrunk > FIXED_ONE)
    {
        saved = FIXED_ONE;
    }
    else
    {
        saved = shrunk;
    }
    const long long gap = (long long)FRAME_GAP * claim;
    // the sizes in the page's pixels by sixteen bits of fraction, each rounded to a whole pixel, far inside what an int
    // represents
    const int side =
        (int)((((((BAR_MARK_SIDE_WORDS * scale) / SCALE_ONE) * saved) / FIXED_ONE) + (FIXED_ONE / 2)) / FIXED_ONE);
    return (Rect){(int)(((((BAR_MARK_LEFT_WORDS + gap) * scale) / SCALE_ONE) + (FIXED_ONE / 2)) / FIXED_ONE),
                  (int)(((((BAR_MARK_TOP_WORDS + gap) * scale) / SCALE_ONE) + (FIXED_ONE / 2)) / FIXED_ONE), side,
                  side};
}

void bar_mark_draw(const BarMarkCfg *args)
{
    const Rect square = bar_mark_rect(args);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = square))
    {
        return;
    }
    // the square's side is positive where it is not empty
    const unsigned int side = (unsigned int)square.width;
    const RasterMask *const mark =
        EMBED_CALL(window_icons.icon, IconsCfg, .name = args->name, .size = side, .stroke = args->line * (float)side);
    if ((mark != EMBED_NULL) && (mark->cover != EMBED_NULL))
    {
        // the raster's sides are far inside what an int represents
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = args->raster, .mask_bits = mark,
                   .x = square.x, .y = square.y, .color = args->color,
                   .clip = (Rect){0, 0, (int)args->raster->width, (int)args->raster->height});
    }
}
