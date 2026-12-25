// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_ground.c: the background of the viewport, as in Spine. The checkers stand over the color of the
// background, and they stay in place while the view pans. The gradient goes over both. It is clear at the top, and it
// has its whole alpha at the foot. A line across and a line down show the origin of the world
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"
#include "../skeleton/skeleton_ground.h"

// the pixels of a square of the checkers at the scale 100, and the setting that gives them
#define GROUND_SQUARE 31
#define GROUND_SQUARE_AT 50
// the alphas of the checkers and of the gradient that the theme gives
#define GROUND_CHECKERS_ALPHA 0x0cu
#define GROUND_GRADIENT_ALPHA 0x30u
// the alpha of the lines of the origin, in the line color of the theme
#define GROUND_ORIGIN_ALPHA 0x50u

// the color `at` of the background as the raster takes it, or the color `first` of the theme
static Color ground_color(unsigned int at, Color first)
{
    const unsigned int color =
        EMBED_CALL(r2d_skeleton_ground.color, R2dSkeletonGroundCfg, .at = at, .first = (first << 8u) | (first >> 24u));
    return (color >> 8u) | (color << 24u);
}

// the color `over` with the alpha `alpha` on `under`
static Color ground_blend(Color under, Color over, unsigned int alpha)
{
    return EMBED_CALL(color_over, RasterCfg, .background_color = under, .color = (over & 0xffffffu) | (alpha << 24u));
}

// the rows of `band` with the squares `square` over `own`. The band is inside one row of the checkers, and `odd` is 1
// where that row starts with a square of the background
static void ground_band_draw(const SkeletonviewCtx *args, Rect band, int side, int odd, Color own, Color square)
{
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work, .rect = band, .color = own);
    for (int x = odd * side; (own != square) && (x < band.width); x += 2 * side)
    {
        const int wide = (band.width - x < side) ? (band.width - x) : side;
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work,
                   .rect = (Rect){band.x + x, band.y, wide, band.height}, .color = square);
    }
}

// the lines through the origin of the world, each from side to side of the viewport
static void ground_origin_draw(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonCamera *const camera = &args->shown->camera;
    const Rect area = laid->viewport;
    // a place near the frame at its zoom is a few thousand pixels, far inside an int
    const int x = laid->box.x - (int)arith_round_f32(camera->left * laid->units);
    const int y = laid->box.y - (int)arith_round_f32(camera->top * laid->units);
    const Rect lines[2] = {{x, area.y, 1, area.height}, {area.x, y, area.width, 1}};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = lines[at], .other = area),
                   .color = (args->work->palette->line & 0xffffffu) | (GROUND_ORIGIN_ALPHA << 24u));
    }
}

void skeletonview_ground_draw(const SkeletonviewCtx *args)
{
    const Palette *const palette = args->work->palette;
    const Rect area = args->laid->viewport;
    const Color base = ground_blend(palette->well, ground_color(R2D_SKELETON_GROUND_BACKGROUND, palette->well),
                                    ALPHA_OF(ground_color(R2D_SKELETON_GROUND_BACKGROUND, palette->well)));
    const Color checkers =
        ground_color(R2D_SKELETON_GROUND_CHECKERS, (palette->line & 0xffffffu) | (GROUND_CHECKERS_ALPHA << 24u));
    const Color gradient = ground_color(R2D_SKELETON_GROUND_GRADIENT, GROUND_GRADIENT_ALPHA << 24u);
    const Color square = ground_blend(base, checkers, ALPHA_OF(checkers));
    // the setting is a hundred or so, far inside an int
    const int asked = (int)EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_CHECKERS);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work,
                                .pixels = (asked * GROUND_SQUARE) / GROUND_SQUARE_AT);
    const int most = (area.height > 1) ? (area.height - 1) : 1;
    // the alpha of the gradient at a row is 255 at most
    const int whole = (int)ALPHA_OF(gradient);
    int from = 0;
    while ((side > 0) && (from < area.height))
    {
        const int alpha = ((whole * from) + (most / 2)) / most;
        const int row = from / side;
        int end = from + 1;
        // a band has one alpha of the gradient and one row of the checkers
        while ((end < area.height) && ((end / side) == row) && ((((whole * end) + (most / 2)) / most) == alpha))
        {
            end += 1;
        }
        ground_band_draw(args, (Rect){area.x, area.y + from, area.width, end - from}, side, row & 1,
                         ground_blend(base, gradient, (unsigned int)alpha),
                         ground_blend(square, gradient, (unsigned int)alpha));
        from = end;
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        ground_origin_draw(args);
    }
}
