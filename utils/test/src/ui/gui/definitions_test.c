// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// definitions_test.c: the Definitions pane's check.
// A .klm of the bridge's folder with its cursor on a key reads as rows. The type's rows come first and the key's bridge
// after them. The pane's table draws the rows in the definitions' column at the right of the work, under the group's
// title. The edge line is at the column's left.
//
// A pair with a verdict is two lines tall. A press lands on the key's row, and the key's row opens Lstar.klq at the
// key's line. A press on the group's title lands on no row.
//
// The head has the Write button and the field under it. The field takes the keys and the text. Backspace erases, and
// Escape lets the keys go. Write saves every view first, then runs `write bridge`.
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/editor/bridge.h"
#include "../../../../../ui/cli/src/editor/definitions.h"
#include "../../../../../ui/cli/src/editor/document.h"
#include "../../../../../ui/cli/src/editor/view.h"
#include "../../../../../ui/gui/src/definitions.h"
#include "../cli/cli_check.h"

static const char s_key[] = "definitions_check";

// how many saves the head asked for, and the last command that it ran with its first word and how many words
static unsigned int s_saves;
static char s_command[16];
static char s_word[16];
static unsigned int s_count;

// the save of every view that the Write button asks for, counted
static void saved(void *context)
{
    (void)context;
    s_saves += 1u;
}

// the command that the Write button runs, kept with its first word
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    VerbaLinea command = {s_command, sizeof(s_command), 0ULL};
    mmgr_line_put(&command, name);
    (void)mmgr_line_finish(&command);
    VerbaLinea word = {s_word, sizeof(s_word), 0ULL};
    mmgr_line_put(&word, (count > 0u) ? words[0] : "");
    (void)mmgr_line_finish(&word);
    s_count = count;
    return 1;
}

// the first row of `kind` into `row`: its place, or the row count where none is
static unsigned int row_of_kind(unsigned int kind, CliDefinitionsRow *row)
{
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = at, .row = row) && (row->kind == kind))
        {
            return at;
        }
    }
    return count;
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
    EMBED_CALL(gui_frame_displayed.definitions, GuiFrameDisplayedCfg, .frame = &frame, .displayed = 1);
    char root[CLI_PATH_MAX_LEN];
    cli_check(EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = root), "the check runs in orior's tree");

    static const char s_text[] = "klm cu\nkey word_copy word_copy\n";
    static const char s_path[] = CLI_BRIDGE_DIR "/cu.klm";
    CliShape shape;
    cli_check(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = s_text,
                         .size = sizeof(s_text) - 1u, .shape = &shape) &&
                  EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = s_path),
              "the text is stored and viewed");
    CliViewInput input = {0};
    input.type = CLI_VIEW_SIZE;
    input.name = "";
    input.rows = 20u;
    input.columns = 80u;
    VerbaLinea err_msg = {error_text, sizeof(error_text), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg);
    input.type = CLI_VIEW_POSITION;
    input.row = 1ULL;
    input.column = 6ULL;
    cli_check(
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg),
        "the cursor goes on the key");

    const GuiPaneTable *const table = &gui_definitions_table;
    cli_check(table->right && !table->foot, "the table is in the column at the right");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = root, .key = s_key,
               .path = s_path);
    CliDefinitionsRow row;
    const unsigned int rows = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    const unsigned int key_row = row_of_kind(CLI_DEFINITIONS_KEY, &row);
    cli_check((rows > 4u) && (key_row < rows), "the rows hold the type and the key's bridge");
    const unsigned long long key_line = row.line;
    cli_check(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = 0u, .row = &row) &&
                  (row.kind == CLI_DEFINITIONS_HEAD) && (key_row > 0u),
              "the type's head comes first and the bridge after it");

    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &raster, .rect = (GuiRect){0, 0, 1440, 920},
               .color = 0u);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Definitions", .tree = "", .cursor_line = 1ULL);
    const GuiRect key_rect =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_read = &pane, .row = key_row);
    cli_check((key_rect.x == frame.definitions.x) &&
                  (key_rect.y + key_rect.height <= frame.definitions.y + frame.definitions.height),
              "the key's row is in the definitions' column");
    const unsigned int edge_at =
        ((unsigned int)(frame.definitions.y + 40) * raster.width) + (unsigned int)frame.definitions.x;
    cli_check((raster.pixels[edge_at] != 0u) && (raster.pixels[edge_at] != raster.pixels[edge_at + 3u]),
              "the column's edge line is at its left");
    unsigned int drawn = 0u;
    for (int y = key_rect.y; y < key_rect.y + key_rect.height; y += 1)
    {
        for (int x = key_rect.x + 2; x < key_rect.x + 200; x += 1)
        {
            drawn += (raster.pixels[((unsigned int)y * raster.width) + (unsigned int)x] != palette->editor_background)
                         ? 1u
                         : 0u;
        }
    }
    cli_check(drawn > 0u, "the key's text is drawn on its row");
    const unsigned int pair_row = row_of_kind(CLI_DEFINITIONS_PAIR, &row);
    cli_check((pair_row < rows) &&
                  (EMBED_CALL(table->row_height, GuiPaneCfg, .row = pair_row) ==
                   ((row.aside[0] != '\0') ? (GUI_PANE_ROW + GUI_DEFINITIONS_ASIDE_LINE) : GUI_PANE_ROW)),
              "a pair with a verdict is two lines tall");

    unsigned int hit_row = 0u;
    cli_check(EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .x = key_rect.x + 20, .y = key_rect.y + (key_rect.height / 2), .row_pointer = &hit_row) &&
                  (hit_row == key_row),
              "a press on the key's row lands on it");
    cli_check(!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                          .x = key_rect.x + 20, .y = frame.definitions.y + 10, .row_pointer = &hit_row),
              "a press on the group's title lands on no row");
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    cli_check(EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = key_row, .open_out = &open) &&
                  open.placed && (open.place.line == key_line) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = open.path, .other = CLI_BRIDGE_DIR "/Lstar.klq", .cap = CLI_PATH_MAX_LEN}),
              "the key's row opens Lstar.klq at the key's line");

    const int head_y =
        EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame) - (GUI_PANE_CHOICE + GUI_PANE_BOX);
    const int head_x = frame.definitions.x + 40;
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = head_x, .y = head_y + (GUI_PANE_CHOICE / 2)) == GUI_DEFINITIONS_WRITE,
              "a press on the head's first row lands on Write");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = head_x,
                         .y = head_y + GUI_PANE_CHOICE + (GUI_PANE_BOX / 2)) == GUI_DEFINITIONS_FIELD,
              "a press under Write lands on the field");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = GUI_DEFINITIONS_FIELD);
    cli_check(pane.keys, "the field takes the keys");
    cli_check(EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane = &pane, .text = "word_c", .length = 6ULL) &&
                  EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane = &pane, .name = "Backspace"),
              "the field takes the text and Backspace");
    char query[CLI_DEFINITIONS_QUERY];
    cli_check((EMBED_CALL(cli_definitions.query, CliDefinitionsCfg, .text_out = query) == 5ULL) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = query, .other = "word_", .cap = sizeof(query)}),
              "the search holds the text with its last character erased");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_VIEW, .root = root, .key = s_key,
               .path = s_path);
    cli_check(row_of_kind(CLI_DEFINITIONS_LISTED, &row) < EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
              "the search lists the keys that hold its text");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane = &pane, .name = "Escape") && !pane.keys,
              "Escape lets the keys go");
    EMBED_CALL(cli_definitions.clear, CliDefinitionsCfg, .at = 0u);
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = GUI_DEFINITIONS_WRITE,
               .save_all = saved, .command_run = command_ran, .context = NULL);
    cli_check((s_saves == 1u) && (s_count == 1u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = s_command, .other = "write", .cap = sizeof(s_command)}) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = s_word, .other = "bridge", .cap = sizeof(s_word)}),
              "Write saves every view, then runs write bridge");

    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = root, .key = NULL,
               .path = NULL);
    cli_check(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u) == 0u, "no view displayed leaves no rows");

    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
