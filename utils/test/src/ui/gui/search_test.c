// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// search_test.c: the check of the Search pane. Typed text rests before the search of the tree starts.
//
// A tree of three files gives a row for each file with its count. Under it, a row for each line has the place and the
// bytes of the match. The case choice searches again at once, and drops the line of another case. A press on the row
// of a file closes its lines, and the next press opens them. An empty query lists nothing, and Enter searches at once.
//
// The table of the pane draws the field, the choices and the rows. A press on the field gives it the keys, and Escape
// lets them go. A choice runs its command by its ID. A press on the row of a line opens the file at the match
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/command_line/pane_commands.h"
#include "../../../../../ui/cli/src/editor/files.h"
#include "../../../../../includes/text/text.h"
#include "../../../../../ui/gui/src/search.h"
#include "../cli/cli_check.h"

// the file `relative` of the tree at `root` written with `text`, its folder put in place first
static void file_written(const char *root, const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    // the place past the path's last slash, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}), .set = "/");
    if (past_slash != 0ULL)
    {
        path[past_slash - 1ULL] = '\0';
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
        path[past_slash - 1ULL] = '/';
    }
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})),
              relative);
}

// the Search command `name` run by the CLI: 1, or 0 where it is no command of a pane
static int search_ran(const char *name)
{
    int ran = 0;
    return cli_pane_commands_command(&(CliViewCommandsCfg){
               .name = name, .now_ms = clock_milliseconds(), .ran_out = &ran}) &&
           ran;
}

// the command `name` that the pane hands to the window, run as the window runs a Search command
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    (void)words;
    (void)count;
    return search_ran(name);
}

// the row `at`, into `row`: whether it is of `type` with the name or text `text`
static int row_is(unsigned int at, unsigned int type, const char *text, CliSearchRow *row)
{
    if (!EMBED_CALL(cli_search_pane.row, CliSearchPaneCfg, .at = at, .row = row) || (row->type != type))
    {
        return 0;
    }
    const char *const one = (type == CLI_SEARCH_ROW_FILE) ? row->name : row->text;
    const unsigned long long length = (type == CLI_SEARCH_ROW_FILE) ? row->name_length : row->text_length;
    return (length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = one, .other = text, .bytes = length}) == 0);
}

// whether the report reads `text`
static int report_is(const char *text)
{
    unsigned long long length = 0ULL;
    const char *const report = EMBED_CALL(cli_search_pane.report, CliSearchPaneCfg, .length_out = &length);
    return cellul.eq(
        &(CatenaFinitaCfg){.src = report, .cap = POOL_BYTES, .other = text, .other_cap = POOL_BYTES});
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
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1);

    static char s_root[PATH_MAX_LEN];
    cli_check_folder("search_tree", s_root);
    file_written(s_root, "a.txt", "alpha beta\ngamma alpha\n");
    file_written(s_root, "sub/b.txt", "Alpha\n");
    file_written(s_root, "c.txt", "nothing here\n");

    const GuiPaneTable *const table = gui_search_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "search") == table, "the Search tool has the table");
    EMBED_CALL(cli_search_pane.begin, CliSearchPaneCfg, .woken = NULL, .entries = NULL);
    cli_check((EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 0u) && report_is(""),
              "nothing is listed and nothing reported before a search");
    cli_check(EMBED_CALL(cli_search_pane.deadline_ms, CliSearchPaneCfg, .at = 0u) == 0ULL,
              "no search waits before typing");
    EMBED_CALL(cli_search_pane.type, CliSearchPaneCfg, .text = "alpha", .size = 5ULL, .now_ms = 1000ULL);
    char query[CLI_SEARCH_QUERY_MAX];
    const unsigned long long length = EMBED_CALL(cli_search_pane.query, CliSearchPaneCfg, .text_out = query);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = query, .cap = sizeof(query), .other = "alpha", .other_cap = 6u}) &&
                  (length == 5ULL),
              "the text typed is the query");
    cli_check(EMBED_CALL(cli_search_pane.deadline_ms, CliSearchPaneCfg, .at = 0u) == 1000ULL + CLI_SEARCH_REST_MS,
              "the search waits the rest after the typing");
    cli_check(!EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 1100ULL),
              "a step inside the rest searches nothing");
    cli_check(EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 1300ULL),
              "the step at the rest's end searches the tree");
    cli_check(EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 5u,
              "two files with three lines found are five rows");
    CliSearchRow row;
    cli_check(
        row_is(0u, CLI_SEARCH_ROW_FILE, "a.txt", &row) && (row.count == 2u) && row.open &&
            (row.folder_length == 0ULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.path, .cap = POOL_BYTES, .other = "a.txt", .other_cap = 6u}),
        "the first file's row carries its name, count and path, its lines showing");
    cli_check(row_is(1u, CLI_SEARCH_ROW_HIT, "alpha beta", &row) && (row.line == 1ULL) && (row.col == 1ULL) &&
                  (row.match_at == 0ULL) && (row.match_length == 5ULL),
              "the first line found carries its line, column and the match's place and bytes");
    cli_check(row_is(2u, CLI_SEARCH_ROW_HIT, "gamma alpha", &row) && (row.line == 2ULL) && (row.match_at == 6ULL),
              "the second line found is under the same file");
    cli_check(row_is(3u, CLI_SEARCH_ROW_FILE, "b.txt", &row) && (row.folder_length == 3ULL) &&
                  cellul.starts(
                      &(CatenaFinitaCfg){.src = row.path, .cap = POOL_BYTES, .other = "sub", .other_cap = 4u}) &&
                  (row.count == 1u),
              "the second file's row carries its folder");
    cli_check(row_is(4u, CLI_SEARCH_ROW_HIT, "Alpha", &row), "a line of another case is found while case is off");
    cli_check(report_is("3 results in 2 files"), "the report counts the results and files");
    cli_check(!EMBED_CALL(cli_search_pane.row, CliSearchPaneCfg, .at = 5u, .row = &row), "no row is past the last");

    EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = CLI_SEARCH_CASE, .now_ms = 2000ULL);
    cli_check(EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_CASE) &&
                  !EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_WORD),
              "the case choice flipped is on, the others off");
    cli_check(EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 2000ULL) &&
                  (EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 3u) &&
                  report_is("2 results in 1 file"),
              "a choice flipped searches at once and the other case's line drops");
    EMBED_CALL(cli_search_pane.toggle, CliSearchPaneCfg, .at = 0u);
    cli_check((EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 1u) &&
                  row_is(0u, CLI_SEARCH_ROW_FILE, "a.txt", &row) && !row.open,
              "a file's row pressed closes its lines");
    EMBED_CALL(cli_search_pane.toggle, CliSearchPaneCfg, .at = 0u);
    cli_check(EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 3u, "pressed again it opens them");

    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        cli_check(EMBED_CALL(cli_search_pane.key, CliSearchPaneCfg, .name = "Backspace", .now_ms = 3000ULL),
                  "Backspace is taken");
    }
    cli_check(!EMBED_CALL(cli_search_pane.key, CliSearchPaneCfg, .name = "ArrowLeft", .now_ms = 3000ULL),
              "a key the field has no use for is not taken");
    cli_check(EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 3300ULL) &&
                  (EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 0u) && report_is(""),
              "the query erased lists nothing and reports nothing");
    EMBED_CALL(cli_search_pane.type, CliSearchPaneCfg, .text = "zzz", .size = 3ULL, .now_ms = 4000ULL);
    cli_check(EMBED_CALL(cli_search_pane.key, CliSearchPaneCfg, .name = "Enter", .now_ms = 4000ULL) &&
                  EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 4000ULL),
              "Enter searches at the next step without the rest");
    cli_check((EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 0u) && report_is("No results found."),
              "a query found nowhere reports so");
    EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = CLI_SEARCH_CASE, .now_ms = 5000ULL);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)EMBED_CALL(cli_search_pane.key, CliSearchPaneCfg, .name = "Backspace", .now_ms = 5000ULL);
    }
    EMBED_CALL(cli_search_pane.type, CliSearchPaneCfg, .text = "alpha", .size = 5ULL, .now_ms = 5000ULL);
    cli_check(EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 5300ULL) &&
                  (EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 5u),
              "the query typed again finds the three lines");

    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const int rows_top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(rows_top ==
                  frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + GUI_PANE_BOX + GUI_SEARCH_REPORT,
              "the rows are under the pane's head, the field and the report, no set listed");
    const int field_y = frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + (GUI_PANE_BOX / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.side.x + GUI_PANE_PAD_LEFT + 20,
                         .y = field_y) == CLI_SEARCH_FIELD,
              "a press in the field lands on it");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.side.x + frame.side.width - GUI_PANE_PAD_LEFT - 8,
                         .y = field_y) == CLI_SEARCH_SHAPE,
              "a press at the field's right end lands on the structural search choice");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = CLI_SEARCH_FIELD, .root = s_root);
    cli_check(pane.keys, "the field pressed takes the keys");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = CLI_SEARCH_WORD, .root = s_root,
               .command_run = command_ran);
    cli_check(EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_WORD),
              "the whole word choice pressed runs Toggle Match Whole Word, and the choice is on");
    cli_check(search_ran("toggle-match-whole-word") &&
                  !EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_WORD) &&
                  !search_ran("save"),
              "Toggle Match Whole Word by its ID turns the choice off, and no other ID is a Search command");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = &pane, .which = CLI_SEARCH_SHAPE, .root = s_root,
               .command_run = command_ran);
    cli_check(EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE) &&
                  search_ran("toggle-structural-search") &&
                  !EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE) &&
                  search_ran("next-scope"),
              "the structural search choice runs Toggle Structural Search, and Next Scope runs by its ID");
    cli_check(
        EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane = &pane, .text = " beta", .length = 5ULL,
                   .root = s_root) &&
            (EMBED_CALL(cli_search_pane.query, CliSearchPaneCfg, .text_out = query) == 10ULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = query, .cap = sizeof(query), .other = "alpha beta", .other_cap = 11u}),
        "text typed while the field has the keys reaches the query");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane = &pane, .name = "Escape", .root = s_root) &&
                  !pane.keys,
              "Escape lets the keys go");
    cli_check(!EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane = &pane, .text = "x", .length = 1ULL,
                          .root = s_root),
              "text typed without the keys goes elsewhere");
    cli_check(EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = s_root, .now_ms = 9000ULL) &&
                  (EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 2u) &&
                  row_is(1u, CLI_SEARCH_ROW_HIT, "alpha beta", &row) && (row.match_length == 10ULL),
              "the longer query finds its one line with the match's bytes");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .title = "Search", .tree = "");
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    cli_check(
        EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .open_out = &open) &&
            cellul.eq(&(CatenaFinitaCfg){.src = open.path, .cap = POOL_BYTES, .other = "a.txt", .other_cap = 6u}) &&
            open.placed && (open.place.line == 0ULL) && (open.place.col == 0ULL),
        "a line's row pressed opens the file at the match, counted from zero");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .open_out = &open) &&
                  (EMBED_CALL(cli_search_pane.rows, CliSearchPaneCfg, .at = 0u) == 1u),
              "a file's row pressed closes its lines and opens no file");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
