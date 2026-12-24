// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// terminal_test.c: the terminal pane's check: a line the xterm grammar reads, each escape sequence a keyword of a
// dotted token, drawn through the pane as a tab's line is: the sequences take no column, the character after
// keyword.foreground.1 is in the terminal's red, the character after keyword.reset in the text's color, and the
// character after keyword.inverse on the text's color as its ground
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/plugins/plugins.h"
#include "../../../../../ui/gui/src/terminal.h"
#include "../cli/cli_check.h"

static const char s_key[] = "check:terminal";

// whether any pixel of `rect` is `color`
static int colored(const Raster *raster, Rect rect, Color color)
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
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(frame_displayed.terminal, FrameDisplayedCfg, .frame = &frame, .height = 240);
    cli_check(frame.terminal_views.height > 0, "the frame positions the terminal's panel with a pane");

    // R after red, P after a reset, I after inverse
    static const char s_line[] = "\x1b[31mR\x1b[0mP\x1b[7mI";
    char grammar[NAME_MAX_LEN];
    VerbaLinea refused = {error_text, sizeof(error_text), 0ULL};
    cli_check(EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "xterm", .key = grammar,
                         .err_msg = &refused),
              "the xterm grammar is read");
    EditorShape shape;
    cli_check(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = s_line,
                         .size = sizeof(s_line) - 1u, .shape = &shape),
              "the line is stored");
    cli_check(EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = s_key,
                         .grammar = grammar),
              "and colored by the xterm grammar");
    document_walk();
    cli_check(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = ""), "a view opens on it");
    const ViewInput sized = {.type = VIEW_SIZE, .rows = 3u, .columns = 40u};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_key, .input = &sized, .err_msg = &why);

    GuiTerminal terminal;
    memor.set(&(MemoriaCfg){.dst = &terminal, .val = 0, .bytes = sizeof(terminal)});
    terminal.panel = (TerminalPanel){1, 0, 240u, 1u, 0, -1, 1u};
    terminal.view[0] = (TerminalView){s_key, 0ULL, 40u, 3u, 0u, 0u, 0, 0};
    terminal.frame[0] = cli_check_frame(s_key);
    cli_check((terminal.frame[0] != NULL) &&
                  (EMBED_CALL(document_names.count, DocumentNamesCfg, .key = s_key) != 0u),
              "the pane's frame is taken and its names are read");

    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &terminal, .frame = &frame, .glyphs = &glyphs,
               .raster = &raster, .palette = palette);
    const int cell = (int)(EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &glyphs,
                                      .size = GUI_TERMINAL_TEXT_SIZE) +
                           0.5f);
    const int left = frame.terminal_views.x + GUI_TERMINAL_PAD_SIDE;
    const int top = frame.terminal_views.y + GUI_TERMINAL_PAD_TOP;
    const Rect first = {left, top, cell, GUI_TERMINAL_ROW};
    const Rect second = {left + cell, top, cell, GUI_TERMINAL_ROW};
    const Rect third = {left + (2 * cell), top, cell, GUI_TERMINAL_ROW};
    cli_check(colored(&raster, first, palette->terminal[1]),
              "the sequences take no column, and the first character is in the terminal's red");
    cli_check(colored(&raster, second, palette->text) && !colored(&raster, second, palette->terminal[1]),
              "the character after the reset is in the text's color");
    cli_check(raster.pixels[((unsigned int)third.y * raster.width) + (unsigned int)third.x] == palette->text,
              "the character after inverse is on the text's color as its ground");

    // the cell nearest a pixel: the pane's first cell at its top left, and a cell further in by its row and column. A
    // pixel outside the pane takes its nearest cell
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    cli_check(EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &terminal, .frame = &frame,
                         .glyphs = &glyphs, .view = 0u, .x = left + (cell / 4), .y = top + (GUI_TERMINAL_ROW / 2),
                         .row = &row, .column = &column) &&
                  (row == 0ULL) && (column == 0ULL),
              "the pixel at the pane's top left is on its first cell");
    cli_check(EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &terminal, .frame = &frame,
                         .glyphs = &glyphs, .view = 0u, .x = left + (2 * cell) + (cell / 4),
                         .y = top + GUI_TERMINAL_ROW + (GUI_TERMINAL_ROW / 2), .row = &row, .column = &column) &&
                  (row == 1ULL) && (column == 2ULL),
              "a pixel further in is on its row and column");
    cli_check(EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &terminal, .frame = &frame,
                         .glyphs = &glyphs, .view = 0u, .x = left - 40, .y = top - 40, .row = &row,
                         .column = &column) &&
                  (row == 0ULL) && (column == 0ULL),
              "a pixel outside the pane takes its nearest cell");
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
