// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// panel_test.c: the panels' shared box and Markdown: the box filled with the widget's ground inside its line, a
// paragraph one line high and two paragraphs two with the margin between, a fenced block a code line a line, a rule
// its margins and line, a long paragraph wrapped in a narrow width, inline code drawn in the type's color, and a box
// placed below its cell where the capacity allows, above where it does not, and saved inside its bounds
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/panel.h"
#include "../cli/cli_check.h"

// whether any pixel of `rect` is `color`
static int has(const Raster *raster, Rect rect, Color color)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] == color)
            {
                return 1;
            }
        }
    }
    return 0;
}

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
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 400u, .height = 300u),
              "a raster is made");
    const Rect all = {0, 0, 400, 300};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = all,
               .color = palette->background_fill);

    // the box
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = &raster, .palette = palette,
               .rect = (Rect){20, 20, 200, 100}, .scale = 100);
    cli_check(raster.pixels[(70u * 400u) + 120u] == palette->surface, "the box is filled with the widget's ground");
    cli_check(raster.pixels[(70u * 400u) + 20u] == palette->widget_line, "the box's left edge is the widget's line");
    cli_check(raster.pixels[(20u * 400u) + 120u] == palette->widget_line, "the box's top edge is the widget's line");
    cli_check(raster.pixels[(20u * 400u) + 20u] == palette->background_fill,
              "the box's corner is rounded off to the ground");

    // measured
    const int one = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                               .palette = palette, .text = "alpha beta", .length = 10ULL, .x = 0, .y = 0,
                               .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(one == PANEL_TEXT_LINE, "a paragraph of two words is one line high");
    const int two = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                               .palette = palette, .text = "alpha\n\nbeta", .length = 11ULL, .x = 0, .y = 0,
                               .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(two == (2 * PANEL_TEXT_LINE) + PANEL_PARAGRAPH,
              "two paragraphs are two lines with the margin between");
    const int joined = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                                  .palette = palette, .text = "alpha\nbeta", .length = 10ULL, .x = 0, .y = 0,
                                  .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(joined == PANEL_TEXT_LINE, "two lines with no blank between are one paragraph");
    const int fenced = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                                  .palette = palette, .text = "```\nint a;\nint b;\n```", .length = 21ULL, .x = 0,
                                  .y = 0, .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(fenced == 2 * PANEL_CODE_LINE, "a fenced block is a code line a line");
    const int ruled =
        EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs, .palette = palette,
                   .text = "---", .length = 3ULL, .x = 0, .y = 0, .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(ruled == (2 * PANEL_RULE) + 1, "a rule is its margins and its line");
    static const char s_long[] = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen";
    const int wrapped = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                                   .palette = palette, .text = s_long, .length = sizeof(s_long) - 1u, .x = 0, .y = 0,
                                   .pixel_width = 120, .scale = 100, .clip = all);
    cli_check(wrapped >= 3 * PANEL_TEXT_LINE, "a long paragraph wraps in a narrow width");
    const int pixel_width = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                                       .palette = palette, .text = s_long, .length = sizeof(s_long) - 1u, .x = 0,
                                       .y = 0, .pixel_width = 2000, .scale = 100, .clip = all);
    cli_check(pixel_width == PANEL_TEXT_LINE, "the same paragraph is one line in a wide width");
    const int broken = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = NULL, .glyphs = &glyphs,
                                  .palette = palette, .text = "abcdefghijklmnopqrstuvwxyz", .length = 26ULL, .x = 0,
                                  .y = 0, .pixel_width = 40, .scale = 100, .clip = all);
    cli_check(broken >= 2 * PANEL_TEXT_LINE, "a word wider than the width is broken by characters");

    // drawn
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = all,
               .color = palette->surface);
    const int drawn = EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = &raster, .glyphs = &glyphs,
                                 .palette = palette, .text = "see `alpha` here\n\n---\n\n```\ncode\n```",
                                 .length = 36ULL, .x = 10, .y = 10, .pixel_width = 300, .scale = 100, .clip = all);
    cli_check(drawn == PANEL_TEXT_LINE + PANEL_PARAGRAPH + (2 * PANEL_RULE) + 1 + PANEL_CODE_LINE,
              "the drawn text is a paragraph, a rule and a code line high");
    const Color type = EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = palette,
                                     .name_read = "type", .length = 4ULL);
    cli_check(has(&raster, (Rect){10, 10, 300, PANEL_TEXT_LINE}, type),
              "inline code is drawn in the type's color");
    const int rule_y = 10 + PANEL_TEXT_LINE + PANEL_PARAGRAPH + PANEL_RULE;
    cli_check(raster.pixels[((unsigned int)rule_y * 400u) + 100u] == palette->widget_line,
              "the rule is drawn in the widget's line");
    cli_check(has(&raster, (Rect){10, rule_y + PANEL_RULE + 1, 300, PANEL_CODE_LINE}, palette->editor_text),
              "the code line is drawn in the editor's text color");

    // placed
    const Rect bounds = {0, 0, 400, 300};
    const Rect below =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = (Rect){100, 50, 8, 20}, .pixel_width = 200,
                   .pixel_height = 60, .back = 0, .bounds = bounds, .above = 0, .scale = 100);
    cli_check((below.x == 100) && (below.y == 50 + 20 + PANEL_OFF), "a box with capacity below is under its cell");
    const Rect above =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = (Rect){100, 270, 8, 20}, .pixel_width = 200,
                   .pixel_height = 60, .back = 0, .bounds = bounds, .above = 0, .scale = 100);
    cli_check(above.y == 270 - PANEL_OFF - 60, "a box with no capacity below is over its cell");
    const Rect preferred =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = (Rect){100, 150, 8, 20}, .pixel_width = 200,
                   .pixel_height = 60, .back = 0, .bounds = bounds, .above = 1, .scale = 100);
    cli_check(preferred.y == 150 - PANEL_OFF - 60,
              "a box that prefers above is over its cell where the capacity allows");
    const Rect clamped =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = (Rect){350, 50, 8, 20}, .pixel_width = 200,
                   .pixel_height = 60, .back = 30, .bounds = bounds, .above = 0, .scale = 100);
    cli_check(clamped.x == 200, "a box is retained inside its bounds at the right");
    const Rect left =
        EMBED_CALL(panel_width.place, PanelWidthCfg, .anchor = (Rect){10, 50, 8, 20}, .pixel_width = 200,
                   .pixel_height = 60, .back = 30, .bounds = bounds, .above = 0, .scale = 100);
    cli_check(left.x == 0, "a box is retained inside its bounds at the left");
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
