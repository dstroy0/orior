// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tests_test.c: the Tests pane's check. A tree of two Python test files reads as a row for each file and a row for each
// test under it. Each row has the label that pytest gives. A press on a file's row closes its tests, and a second
// press opens them.
//
// A run's reports, as test_runs.h writes them, set a test's outcome, its time, and its failure's message. The message
// takes a row of its own. The reports also set the file's worst outcome and its counts, the summary at the run's
// end, and the coverage's rows.
//
// The pane's table draws the bar with its actions and the rows under the Tests group's title. A press on Run All lands
// on the action, and a press on a row lands on it. No tree gives no rows
#include "../../../../../includes/text/text.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/tests/testing.h"
#include "../../../../../ui/gui/src/tests.h"
#include "../cli/cli_check.h"

// the file `relative` of the tree at `root` written with `text`, its folder put in place first
static void file_written(const char *root, const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    // the place past the path's last slash, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = EMBED_SIZEOF(path)}), .set = "/");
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

// a run's report `json` passed to the pane as the run's thread passes it, then taken as the window's step takes it
static void reported(const char *json)
{
    cli_tests_pane_event(&(EachJsonSizeCfg){
        .context = EMBED_NULL, .json = json, .size = cellul.len(&(CatenaFinitaCfg){.src = json, .cap = POOL_BYTES})});
    cli_check(EMBED_CALL(cli_tests_pane.changed, CliTestsPaneCfg, .at = 0u), "the window takes the report");
}

// the row `at`, into `row`: whether it is of `type` with the name `name`
static int row_is(unsigned int at, unsigned int type, const char *name, CliTestsRow *row)
{
    return EMBED_CALL(cli_tests_pane.row, CliTestsPaneCfg, .at = at, .row = row) && (row->type == type) &&
           (row->name_length == cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = row->name, .other = name, .bytes = row->name_length}) == 0);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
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
    cli_check_folder("tests_tree", s_root);
    file_written(s_root, "pkg/c_test.py", "class TestThing:\n    def test_c(self):\n        pass\n");
    file_written(s_root, "tests/test_a.py", "def test_a():\n    pass\n\n\ndef test_b():\n    pass\n");

    const GuiPaneTable *const table = gui_tests_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "tests") == table, "the Tests tool has the table");
    EMBED_CALL(cli_tests_pane.begin, CliTestsPaneCfg, .woken = EMBED_NULL, .entries = EMBED_NULL);
    cli_check(!EMBED_CALL(cli_tests_pane.loaded, CliTestsPaneCfg, .at = 0u), "the tests begin not read");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = s_root);
    cli_check(EMBED_CALL(cli_tests_pane.loaded, CliTestsPaneCfg, .at = 0u),
              "the pane displayed reads the tree's tests");
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 5u,
              "two files and three tests are five rows");
    CliTestsRow row;
    cli_check(row_is(0u, CLI_TESTS_ROW_FILE, "c_test.py", &row) && (row.folder_length == 3ULL) && row.open &&
                  (row.outcome == CLI_TESTS_NONE),
              "the first file's row carries its folder, is open and has no outcome");
    cli_check(row_is(1u, CLI_TESTS_ROW_TEST, "TestThing.test_c", &row) && (row.line == 1ULL),
              "a method's label joins its class with a dot and opens at its line");
    cli_check(row_is(2u, CLI_TESTS_ROW_FILE, "test_a.py", &row), "the second file follows the first's tests");
    cli_check(row_is(3u, CLI_TESTS_ROW_TEST, "test_a", &row) && row_is(4u, CLI_TESTS_ROW_TEST, "test_b", &row) &&
                  (row.line == 4ULL),
              "the second file's tests follow in the order of their lines");
    cli_check(!EMBED_CALL(cli_tests_pane.row, CliTestsPaneCfg, .at = 5u, .row = &row), "no row is past the last");
    EMBED_CALL(cli_tests_pane.toggle, CliTestsPaneCfg, .at = 0u);
    cli_check((EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 4u) &&
                  row_is(1u, CLI_TESTS_ROW_FILE, "test_a.py", &row),
              "a file's row pressed closes its tests");
    EMBED_CALL(cli_tests_pane.toggle, CliTestsPaneCfg, .at = 0u);
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 5u, "pressed again it opens them");
    cli_check(!EMBED_CALL(cli_tests_pane.running, CliTestsPaneCfg, .at = 0u) &&
                  !EMBED_CALL(cli_tests_pane.any_failed, CliTestsPaneCfg, .at = 0u) &&
                  !EMBED_CALL(cli_tests_pane.said, CliTestsPaneCfg, .at = 0u),
              "before a run nothing runs, nothing failed and no summary is");

    reported("{\"type\":\"result\",\"run\":1,\"outcome\":{\"id\":\"tests/test_a.py::test_a\",\"outcome\":\"failed\","
             "\"message\":\"assert 1 == 2\\nmore\",\"file\":\"tests/test_a.py\",\"line\":1,\"seconds\":0.4123}}");
    cli_check(!EMBED_CALL(cli_tests_pane.changed, CliTestsPaneCfg, .at = 0u), "the window takes a report once");
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 6u, "a failure's message takes a row");
    cli_check(row_is(3u, CLI_TESTS_ROW_TEST, "test_a", &row) && (row.outcome == CLI_TESTS_FAILED) &&
                  (row.milliseconds == 412u) && (row.line == 1ULL),
              "the failed test carries its outcome, its time and where it failed");
    cli_check(row_is(4u, CLI_TESTS_ROW_MESSAGE, "assert 1 == 2", &row), "the message's first line follows the test");
    cli_check(row_is(2u, CLI_TESTS_ROW_FILE, "test_a.py", &row) && (row.outcome == CLI_TESTS_FAILED) &&
                  (row.failed == 1u) && (row.passed == 0u),
              "the file's row takes the worst outcome and counts the failure");
    cli_check(EMBED_CALL(cli_tests_pane.any_failed, CliTestsPaneCfg, .at = 0u), "a test failed");
    reported("{\"type\":\"result\",\"run\":1,\"outcome\":{\"id\":\"tests/test_a.py::test_b\",\"outcome\":\"passed\","
             "\"message\":\"\",\"file\":null,\"line\":null,\"seconds\":1.25}}");
    cli_check(row_is(5u, CLI_TESTS_ROW_TEST, "test_b", &row) && (row.outcome == CLI_TESTS_PASSED) &&
                  (row.milliseconds == 1250u) && (row.line == 4ULL),
              "the passed test carries its outcome and time and opens where it is written");
    reported("{\"type\":\"result\",\"run\":1,\"outcome\":{\"id\":\"tests/test_a.py::test_none\",\"outcome\":\"passed\","
             "\"message\":\"\",\"file\":null,\"line\":null,\"seconds\":0.1}}");
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 6u, "a test not found adds no row");
    reported("{\"type\":\"done\",\"run\":1,\"passed\":1,\"failed\":1,\"skipped\":0,\"seconds\":1.66,\"message\":\"\"}");
    char summary[CLI_TESTS_SUMMARY];
    int failed = 0;
    cli_check(
        EMBED_CALL(cli_tests_pane.said, CliTestsPaneCfg, .at = 0u) &&
            (EMBED_CALL(cli_tests_pane.summary, CliTestsPaneCfg, .text = summary, .failed_out = &failed) != 0ULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = summary,
                                         .cap = EMBED_SIZEOF(summary),
                                         .other = "1 passed, 1 failed in 1.7 s",
                                         .other_cap = 28u}) &&
            failed,
        "the run's end is summed up with its seconds to a tenth");
    reported("{\"type\":\"coverage\",\"run\":1,\"files\":[{\"file\":\"pkg/c.py\",\"ran\":[1,2,3],\"missed\":[9,5]}]}");
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 8u, "the coverage takes a head and a row");
    cli_check(EMBED_CALL(cli_tests_pane.row, CliTestsPaneCfg, .at = 6u, .row = &row) &&
                  (row.type == CLI_TESTS_ROW_COVER_HEAD) && (row.passed == 3u) && (row.failed == 2u),
              "the coverage's head counts the lines that ran and were missed");
    cli_check(row_is(7u, CLI_TESTS_ROW_COVER, "pkg/c.py", &row) && (row.passed == 3u) && (row.failed == 2u) &&
                  (row.line == 5ULL),
              "a covered file's row carries its lines and its first line missed");

    const GuiPane *const pane = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = 1u);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const int rows_top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(rows_top ==
                  frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + GUI_TESTS_BAR + GUI_TESTS_SAID,
              "the rows are under the pane's head, the bar and the summary");
    const int top_menu_y = frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD + (GUI_TESTS_BAR / 2);
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.side.x + GUI_TESTS_ACTION_PAD + 4, .y = top_menu_y) == CLI_TESTS_RUN,
              "a press at the bar's left lands on Run All");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.side.x + frame.side.width - GUI_TESTS_ACTION_PAD - 4,
                         .y = top_menu_y) == CLI_TESTS_PARALLEL,
              "a press at the bar's right lands on the Parallel choice");
    cli_check(EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.side.x + GUI_TESTS_ACTION_PAD + 4, .y = top_menu_y) &&
                  (pane->action == CLI_TESTS_RUN) && (pane->pointed == GUI_PANE_NONE),
              "the pointer on Run All marks the action and no row");
    const Rect first =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u);
    unsigned int hit_row = 0u;
    cli_check(EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = first.x + 20, .y = first.y + 3, .row_pointer = &hit_row) &&
                  (hit_row == 0u),
              "a press on the first row lands on it");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Tests", .tree = "");
    const Rect message =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 4u);
    cli_check(message.y == first.y + (4 * TREE_ROW_HEIGHT), "the message's row is four rows under the first");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    cli_check(EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 3u, .open_out = &open) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = open.path, .cap = POOL_BYTES, .other = "tests/test_a.py", .other_cap = 16u}) &&
                  open.placed && (open.place.line == 1ULL),
              "the failed test's row pressed opens its file where it failed");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 4u, .open_out = &open),
              "a message's row pressed opens nothing");
    cli_check(
        EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 7u, .open_out = &open) &&
            cellul.eq(&(CatenaFinitaCfg){.src = open.path, .cap = POOL_BYTES, .other = "pkg/c.py", .other_cap = 9u}) &&
            (open.place.line == 5ULL),
        "a covered file's row pressed opens it at its first line missed");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .open_out = &open) &&
                  (EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 7u),
              "a file's row pressed closes its tests and opens no file");

    EMBED_CALL(cli_tests_pane.read, CliTestsPaneCfg, .root = EMBED_NULL);
    cli_check(EMBED_CALL(cli_tests_pane.rows, CliTestsPaneCfg, .at = 0u) == 2u,
              "no tree leaves no files, the coverage located");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
