// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugin_panels_test.c: the Plugins pane's check through its table's hooks. The Plugins tool's table is in the panel
// at the work's foot. No panels draw a head of the choices' row and no rows. A panel of tabs, actions and rows draws a
// head of three rows and its rows.
//
// The failed item draws its dot in the error's color, and the other in signal. The head's choices put a panel on
// display, and a hit on the tabs' row or the actions' row finds its part. Open View by its ID shows the panel of its
// number. A press on a row of no command sends nothing.
// A press on a field gives the pane the keys, text typed goes into the field, and Escape lets the keys go. The panels'
// end leaves none
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/scripts/scripts.h"
#include "../../../../../ui/gui/src/plugin_panels.h"
#include "../cli/cli_check.h"

// the command `name` that the pane hands to the window with its word, run as the window runs a Plugins command
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    return EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = name,
                      .text = (count != 0u) ? words[0] : NULL);
}

// a part of `label` and `command`
static CliScriptsPanelPart part_made(const char *label, const char *command)
{
    CliScriptsPanelPart part = {0};
    VerbaLinea line = {part.label, sizeof(part.label), 0ULL};
    mmgr_line_put(&line, label);
    (void)mmgr_line_finish(&line);
    line = (VerbaLinea){part.command, sizeof(part.command), 0ULL};
    mmgr_line_put(&line, command);
    (void)mmgr_line_finish(&line);
    return part;
}

// an item's row of `name`, failed where `failed`, and of no command
static CliScriptsPanelRow row_made(const char *name, int failed)
{
    CliScriptsPanelRow row = {0};
    row.type = CLI_SCRIPTS_ROW_ITEM;
    row.failed = failed;
    VerbaLinea line = {row.name, sizeof(row.name), 0ULL};
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return row;
}

// the pixel of `raster` at the dot of the row `row`
static GuiColor dot_read(const GuiRaster *raster, const GuiFrame *frame, const GuiPane *pane, unsigned int row)
{
    const GuiRect rect = EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = &gui_plugin_panels_table, .frame = frame,
                                    .pane_read = pane, .row = row);
    // the dot is inside the raster
    const unsigned int x = (unsigned int)(rect.x + GUI_PANE_PAD_LEFT + (GUI_PLUGIN_PANELS_DOT / 2));
    // the dot is inside the raster
    const unsigned int y = (unsigned int)(rect.y + (rect.height / 2));
    return raster->pixels[(y * raster->width) + x];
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
    EMBED_CALL(gui_frame_displayed.terminal, GuiFrameDisplayedCfg, .frame = &frame, .height = 300, .away = 0);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);

    const GuiPaneTable *const table = &gui_plugin_panels_table;
    cli_check((EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "plugins") == table) && table->foot,
              "the Plugins tool has the table, a foot table");
    cli_check((table->head(&(GuiPaneCfg){.table = table}) == GUI_PANE_CHOICE) &&
                  (table->rows(&(GuiPaneCfg){.table = table}) == 0u),
              "no panels draw a head of the choices' row and no rows");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Plugins", .tree = "");

    const CliScriptsPanelPart tabs[2] = {part_made("Open", "tab"), part_made("All", "tab")};
    const CliScriptsPanelPart actions[1] = {part_made("Read", "read")};
    const CliScriptsPanelRow rows[2] = {row_made("a.c", 0), row_made("b.c", 1)};
    cli_check(EMBED_CALL(cli_scripts_panels.show, CliScriptsPanelsCfg, .id = "counter", .panel = "one", .title = "One",
                         .err_msg = &why) &&
                  EMBED_CALL(cli_scripts_panels.show, CliScriptsPanelsCfg, .id = "counter", .panel = "two",
                             .title = "Two", .tabs = tabs, .tab_count = 2u, .actions = actions, .action_count = 1u,
                             .rows = rows, .row_count = 2u, .err_msg = &why),
              "two panels show");
    cli_check((cli_scripts_panels_step() == (CLI_SCRIPTS_PANELS_MOVED | CLI_SCRIPTS_PANELS_CAME)) &&
                  (cli_scripts_panels_displayed() == 1u),
              "the panel that came last is on display");
    cli_check((table->head(&(GuiPaneCfg){.table = table}) == 3 * GUI_PANE_CHOICE) &&
                  (table->rows(&(GuiPaneCfg){.table = table}) == 2u),
              "a panel of tabs, actions and rows draws a head of three rows and its rows");

    // the dots: an opaque ground under the pane, and the pixel at each item's dot read after the draw
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = 0xFF000000u);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Plugins", .tree = "");
    const GuiColor kept_dot = dot_read(&raster, &frame, &pane, 0u);
    const GuiColor failed_dot = dot_read(&raster, &frame, &pane, 1u);
    // the draw fades the dots by the panel's share over the ground. The check tells each dot by the nearer of its two
    // colors
    const int kept_red = (int)((kept_dot >> 16u) & 0xFFu);
    const int failed_red = (int)((failed_dot >> 16u) & 0xFFu);
    const int signal_red = (int)((palette->signal >> 16u) & 0xFFu);
    const int error_red = (int)((palette->error >> 16u) & 0xFFu);
    cli_check((kept_dot != 0xFF000000u) && (failed_dot != 0xFF000000u) && (kept_dot != failed_dot) &&
                  (((error_red - signal_red) * (failed_red - kept_red)) > 0),
              "the failed item draws its dot in the error's color and the other in signal");

    // the head: the choices' row at the head's top, a half each, then the tabs' row and the actions' row
    const int head_y = frame.terminal.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + (GUI_PANE_CHOICE / 2);
    const int half = (frame.terminal.width - 1) / 2;
    const unsigned int one_hit = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane,
                                            .frame = &frame, .x = frame.terminal.x + 20, .y = head_y);
    cli_check(one_hit == GUI_PLUGIN_PANELS_CHOOSE, "a press on the first choice is the first panel");
    cli_check(
        (EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                    .x = frame.terminal.x + half + 20, .y = head_y + GUI_PANE_CHOICE) == GUI_PLUGIN_PANELS_TAB + 1u) &&
            (EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                        .x = frame.terminal.x + half + 20,
                        .y = head_y + (2 * GUI_PANE_CHOICE)) == GUI_PLUGIN_PANELS_ACTION),
        "the second tab is hit on the tabs' row and the action on the actions' row");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = one_hit,
               .command_run = command_ran);
    cli_check((cli_scripts_panels_displayed() == 0u) &&
                  (table->head(&(GuiPaneCfg){.table = table}) == GUI_PANE_CHOICE) &&
                  (table->rows(&(GuiPaneCfg){.table = table}) == 0u),
              "the first choice puts the first panel on display, of no tabs, actions or rows");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = GUI_PLUGIN_PANELS_CHOOSE + 1u,
               .command_run = command_ran);
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    cli_check((cli_scripts_panels_displayed() == 1u) &&
                  !EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .open_out = &open) &&
                  !EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 0u, .source = CLI_SCRIPTS_PRESS_ROW),
              "a press on a row of no command sends nothing and opens nothing");
    cli_check(EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = "open-view", .text = "0") &&
                  (cli_scripts_panels_displayed() == 0u) &&
                  EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = "open-view", .text = "x") &&
                  (cli_scripts_panels_displayed() == 0u) &&
                  EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = "open-view", .text = "1") &&
                  (cli_scripts_panels_displayed() == 1u) &&
                  !EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = "save", .text = "0"),
              "Open View by its ID shows the panel of its number, a word not a number shows none other, and no other "
              "ID is a Plugins command");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Plugins", .tree = "");

    // a field: a press gives the pane the keys, text typed goes into the field, and Escape lets the keys go
    CliScriptsPanelRow field = row_made("url", 0);
    field.type = CLI_SCRIPTS_ROW_FIELD;
    cli_check(EMBED_CALL(cli_scripts_panels.show, CliScriptsPanelsCfg, .id = "counter", .panel = "form",
                         .title = "Form", .rows = &field, .row_count = 1u, .err_msg = &why) &&
                  (cli_scripts_panels_displayed() == 2u),
              "a panel of a field shows");
    (void)EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .pane = &pane, .row = 0u, .open_out = &open);
    cli_check(pane.keys, "a press on a field gives the pane the keys");
    cli_check(EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane = &pane, .text = "ab", .length = 2ULL),
              "the pane takes text while it has the keys");
    CliScriptsPanelRow read;
    cli_check(EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = 0u, .row_out = &read) && read.focused &&
                  cellul.eq(&(CatenaFinitaCfg){.src = read.detail, .other = "ab", .cap = sizeof(read.detail)}),
              "the text typed goes into the field that has the keys");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Plugins", .tree = "");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane = &pane, .name = "Escape") && !pane.keys,
              "Escape lets the keys go");
    cli_scripts_panels_end();
    cli_check((cli_scripts_panels_count() == 0u) && (table->rows(&(GuiPaneCfg){.table = table}) == 0u),
              "the panels' end leaves none");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
