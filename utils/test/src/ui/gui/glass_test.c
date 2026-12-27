// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// glass_test.c: the glass's check. The grain's tile is the same every time. Its alphas stay within the grain's share of
// white and vary across the tile. A pane over the ground has a tint, has the grain inside, and is round at its corners.
// Two panes place the same grain at one pixel of the window
#include "../../../../../includes/graphics/glass/glass.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/palette.h"
#include "../cli/cli_check.h"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    const unsigned char *const grain = glass_grain();
    cli_check(grain == glass_grain(), "the grain is made once");
    unsigned int max = 0u;
    unsigned int min = 255u;
    unsigned long long summed = 0ULL;
    for (unsigned int at = 0u; at < GRAIN_TILE * GRAIN_TILE; at += 1u)
    {
        max = (grain[at] > max) ? grain[at] : max;
        min = (grain[at] < min) ? grain[at] : min;
        summed += grain[at];
    }
    cli_check(max <= (unsigned int)(GRAIN_ALPHA * 255.0 + 0.5),
              "no pixel of the grain is more than the grain's share of white");
    cli_check((max > min) && (summed > 0ULL), "the grain varies across the tile");

    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 200u, .height = 100u),
              "a raster is made");
    const Rect whole = {0, 0, 200, 100};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole,
               .color = palette->background_fill);
    Raster plain;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &plain, .width = 200u, .height = 100u,
                         .part = BLOCK_FRAMES, .segment = 1u),
              "a raster for the tint alone is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &plain, .rect = whole,
               .color = palette->background_fill);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = &plain, .rect = (Rect){10, 10, 100, 40},
               .radius = 7u, .color = palette->glass);
    EMBED_CALL(glass_raster.draw, GlassRasterCfg, .raster = &raster, .rect = (Rect){10, 10, 100, 40}, .radius = 7u,
               .tint = palette->glass, .grain = palette->grain);
    cli_check(raster.pixels[(30u * 200u) + 60u] != palette->background_fill, "the pane is tinted over the ground");
    unsigned int grained = 0u;
    for (unsigned int x = 20u; x < 100u; x += 1u)
    {
        grained += (raster.pixels[(30u * 200u) + x] != plain.pixels[(30u * 200u) + x]) ? 1u : 0u;
    }
    cli_check(grained > 0u, "the grain lies over the tint");
    cli_check(raster.pixels[(10u * 200u) + 10u] == palette->background_fill,
              "the pane's corner is rounded off to the ground");
    cli_check(raster.pixels[(5u * 200u) + 60u] == palette->background_fill, "the ground above the pane is");

    // The window anchors the grain. A second pane over the first places the same tile at each pixel. One pane over
    // twice the tint thus shows as two panes do
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = whole,
               .color = palette->background_fill);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = &raster, .rect = (Rect){10, 10, 100, 40},
               .radius = 0u, .color = palette->glass);
    EMBED_CALL(glass_raster.draw, GlassRasterCfg, .raster = &raster, .rect = (Rect){10, 10, 100, 40}, .radius = 0u,
               .tint = palette->glass, .grain = palette->grain);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &plain, .rect = whole,
               .color = palette->background_fill);
    EMBED_CALL(glass_raster.draw, GlassRasterCfg, .raster = &plain, .rect = (Rect){10, 10, 100, 40}, .radius = 0u,
               .tint = palette->glass, .grain = palette->grain);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = &plain, .rect = (Rect){10, 10, 100, 40},
               .radius = 0u, .color = palette->glass);
    unsigned int alike = 0u;
    for (unsigned int x = 20u; x < 100u; x += 1u)
    {
        alike += (raster.pixels[(30u * 200u) + x] == plain.pixels[(30u * 200u) + x]) ? 1u : 0u;
    }
    cli_check(alike < 80u, "the grain over the tint and the tint over the grain differ, the grain lying where it lies");
    plain.pixels = EMBED_NULL;
    plain.width = 0u;
    plain.height = 0u;
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
