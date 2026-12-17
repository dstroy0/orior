// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// profile_test.c: the Profile pane's check through its table's hooks, against counts that the check passes to the
// pane's sink.
//
// - The Profile tool has a foot table, in the panel at the work's foot.
// - With no counts the rows are the notice, and the pane draws in the panel and nowhere in the side.
// - With no profile that runs, the head has no Stop.
// - The counts list the functions, the most time first, and the pane draws them.
// - A function of the tree opens its file at its line. A notice row opens nothing.
// - A function's row has its menu
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/debug/profile_pane.h"
#include "../../../../../ui/gui/src/profile.h"
#include "../cli/cli_check.h"

#define CHECK_ROOT "/check/tree"
#define CHECK_HEIGHT 260

// the counts of a run of ten looks: main calls work, and work calls helper
#define CHECK_COUNTS                                                                                                   \
    "{\"type\":\"counts\",\"counts\":{\"time\":{"                                                                      \
    "\"main\\tp.py\\t1\\nwork\\tp.py\\t5\":7,"                                                                         \
    "\"main\\tp.py\\t1\\nwork\\tp.py\\t5\\nhelper\\tp.py\\t9\":3},"                                                    \
    "\"memory\":{},\"samples\":10,\"seconds\":1.0}}"

// whether any pixel of `rect` in the raster differs from `ground`
static int rect_touched(const GuiRaster *raster, GuiRect rect, GuiColor ground)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rectangle is inside the raster
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != ground)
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
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check(EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    GuiGlyphs glyphs;
    if (!EMBED_CALL(gui_glyphs.init, GuiGlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
    GuiFrame frame = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(gui_frame_displayed.side, GuiFrameDisplayedCfg, .frame = &frame, .displayed = 1);
    EMBED_CALL(gui_frame_displayed.terminal, GuiFrameDisplayedCfg, .frame = &frame, .height = CHECK_HEIGHT, .away = 0);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    EMBED_CALL(cli_profile_pane.begin, CliProfilePaneCfg, .woken = NULL);

    const GuiPaneTable *const table = &gui_profile_table;
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "profile") == table, "the Profile tool has the table");
    cli_check(table->foot, "the Profile table is a foot table");
    const GuiRect region = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check((region.y == frame.terminal.y) && (region.height == frame.terminal.height) && (region.height > 0),
              "the Profile pane is in the panel at the work's foot");
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 1u, "with no counts the notice is the one row");

    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    const GuiColor ground = 0xFF102030u;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Profile", .tree = "");
    cli_check(rect_touched(&raster, frame.terminal, ground), "the Profile pane draws inside the panel");
    cli_check(!rect_touched(&raster, frame.side, ground), "the Profile pane draws nothing in the side");

    const int head_y = frame.terminal.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + (GUI_PANE_CHOICE / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.terminal.x + frame.terminal.width - GUI_PANE_PAD_LEFT - 20,
                         .y = head_y) == 0u,
              "with no profile that runs the head has no Stop");
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .root = CHECK_ROOT, .open_out = &open),
              "the notice row opens nothing");

    const CliJsonSink sink = EMBED_CALL(cli_profile_pane.sink, CliProfilePaneCfg, .now_ms = 0ULL);
    sink.emit(&(CliEachJsonSizeCfg){.context = sink.context,
                                    .json = CHECK_COUNTS,
                                    .size = cellul.len(&(CatenaFinitaCfg){.src = CHECK_COUNTS, .cap = 1ULL << 16u})});
    cli_check(EMBED_CALL(cli_profile_pane.step, CliProfilePaneCfg, .now_ms = 1ULL), "the counts change the pane");
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 3u, "the counts list main, work and helper");
    unsigned long long length = 0ULL;
    const char *const first = table->row_text(&(GuiPaneCfg){.table = table, .row = 0u, .length_out = &length});
    cli_check((first != NULL) && (length == 4ULL) &&
                  (memor.cmp(&(MemoriaCfg){.src = first, .other = "main", .bytes = 4u}) == 0),
              "the function with the most time comes first");
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Profile", .tree = "");
    cli_check(rect_touched(&raster, frame.terminal, ground), "the Profile pane draws its functions");

    cli_check(
        EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .root = CHECK_ROOT, .open_out = &open) &&
            cellul.eq(&(CatenaFinitaCfg){.src = open.path, .other = "p.py", .cap = 64ULL}) && open.placed &&
            (open.place.line == 4ULL),
        "a function of the tree opens its file at its line");
    cli_check(table->menu(&(GuiPaneCfg){.table = table, .row = 1u, .root = CHECK_ROOT}),
              "a function's row has its menu");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
