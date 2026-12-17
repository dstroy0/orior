// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers_test.c: the Containers pane's check through its table's hooks, with ORIOR_DOCKER set to a program that
// is not there.
//
// - The Containers tool has a foot table, in the panel at the work's foot.
// - The first look at the rows starts a read. Its failure tells why on the status line, and the list has no row.
// - The pane draws in the panel and nowhere in the side.
// - With no read that runs, the head holds the Read Again button at its right, and its label names its action.
// - The pane's own menu opens past its rows
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/deploy/containers_pane.h"
#include "../../../../../ui/gui/src/containers.h"
#include "../cli/cli_check.h"

#define CHECK_ROOT "/check/tree"
#define CHECK_HEIGHT 260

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
    cli_check(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_DOCKER",
                         .value = "/check/no-docker-here"),
              "ORIOR_DOCKER names a program that is not there");
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = NULL);

    const GuiPaneTable *const table = &gui_containers_table;
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "containers") == table,
              "the Containers tool has the table");
    cli_check(table->foot, "the Containers table is a foot table");
    const GuiRect region = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check((region.y == frame.terminal.y) && (region.height == frame.terminal.height) && (region.height > 0),
              "the Containers pane is in the panel at the work's foot");

    // the first look starts the read, and the step takes its end
    (void)table->rows(&(GuiPaneCfg){.table = table});
    EMBED_CALL(cli_containers_pane.waited, CliContainersPaneCfg, .kind = 0u);
    cli_check(EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u), "the read's end changes the pane");
    CliContainersPaneStatus status;
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &status);
    cli_check(status.failed && !status.running && (status.length > 0ULL), "a read with no docker tells why");
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 0u, "a failed read leaves the list with no row");

    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    const GuiColor ground = 0xFF102030u;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Containers", .tree = "");
    cli_check(rect_touched(&raster, frame.terminal, ground), "the Containers pane draws inside the panel");
    cli_check(!rect_touched(&raster, frame.side, ground), "the Containers pane draws nothing in the side");

    const int head_y = frame.terminal.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + (GUI_PANE_CHOICE / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.terminal.x + frame.terminal.width - GUI_PANE_PAD_LEFT - 20,
                         .y = head_y) == GUI_CONTAINERS_READ,
              "with no read that runs Read Again is at the head's right");
    cli_check(table->action_named(&(GuiPaneCfg){.table = table, .name = "Refresh"}) == GUI_CONTAINERS_READ,
              "the action by its label is Read Again");
    cli_check(table->menu(&(GuiPaneCfg){.table = table, .row = 0u, .root = CHECK_ROOT}),
              "the pane's own menu opens past its rows");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
