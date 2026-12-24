// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// wordmark_test.c: the wordmark's check: made with no eye home, the eye lands home, the tree read is told, the eye's
// square in the bar has a size once the eye is home and the eye is drawn on it, and TABVLA's way down and opacity stay
// in their ranges
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/frame.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../includes/window/palette.h"
#include "../../../../../includes/window/wordmark.h"
#include "../cli/cli_check.h"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(), .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    static Icons s_icons;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &s_icons);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");

    static Wordmark s_wordmark;
    EMBED_CALL(wordmark_still_table.init, WordmarkStillCfg, .wordmark = &s_wordmark, .still = 0);
    cli_check(!s_wordmark.home && !s_wordmark.tree_read, "a wordmark made has no eye home and no tree read");
    int down = -1;
    unsigned int opacity = 999u;
    EMBED_CALL(wordmark_reads.under_at, WordmarkReadCfg, .now_ms = 1000ULL, .wordmark_read = &s_wordmark,
               .down = &down, .opacity = &opacity);
    cli_check((down >= 0) && (opacity <= 255u), "TABVLA's way down and its opacity are in their ranges");
    EMBED_CALL(wordmark_still_table.tree_read, WordmarkStillCfg, .wordmark = &s_wordmark, .still = 0);
    cli_check(s_wordmark.tree_read, "the tree read is told to the wordmark");
    EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &s_wordmark, .still = 0);
    cli_check(s_wordmark.home, "the eye lands home");

    const Rect square =
        EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .now_ms = 1000ULL, .wordmark = &s_wordmark,
                   .glyphs = &glyphs, .frame = &frame, .wordmark_read = &s_wordmark, .icons = &s_icons,
                   .palette = palette, .raster = &raster);
    cli_check((square.width > 0) && (square.height > 0), "the eye's square in the bar has a size once the eye is home");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = 0u);
    EMBED_CALL(wordmark_frame.logo_draw, WordmarkFrameCfg, .now_ms = 1000ULL, .wordmark = &s_wordmark,
               .glyphs = &glyphs, .frame = &frame, .wordmark_read = &s_wordmark, .icons = &s_icons, .palette = palette,
               .raster = &raster);
    int drawn = 0;
    for (int y = square.y; (y < square.y + square.height) && (y < 920); y += 1)
    {
        for (int x = square.x; (x < square.x + square.width) && (x < 1440); x += 1)
        {
            // the square lies inside the raster, as the loop's bounds hold it
            drawn |= raster.pixels[((unsigned int)y * raster.width) + (unsigned int)x] != 0u;
        }
    }
    cli_check(drawn, "the eye is drawn on its square");

    EMBED_CALL(wordmark_still_table.init, WordmarkStillCfg, .wordmark = &s_wordmark, .still = 0);
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
