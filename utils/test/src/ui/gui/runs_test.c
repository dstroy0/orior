// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runs_test.c: the Runs pane's check. One tree has a folder of one run and an overseer's lessons. It lists a folder
// row, a run row with its bytes, the lessons' head, and a row for each lesson. A tree without a run lists one row that
// says so. With no live run, the list stays the same until the watch marks a written run.
//
// A press on the run's row opens it. Its records become rows: its panics' heads and lines, its conference's question
// and accounts with the overseer's verdict, its count, and its latest records. A second press closes it. The pane's
// table draws the rows under the Runs group's title, and a press on a row lands on it. No tree gives no rows
#include "../../../../../includes/file_defs/qry/qry_read.h"
#include "../../../../../includes/text/text.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/runs/qry.h"
#include "../../../../../ui/gui/src/runs.h"
#include "../cli/cli_check.h"

// the file `relative` of the tree at `root` written with `size` bytes of `bytes`, its folder put in place first
static void file_written(const char *root, const char *relative, const void *bytes, unsigned long long size)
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
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = bytes,
                         .size = size),
              relative);
}

// add to `line` a record of `name` with the text `blob` at `priority`, as a .qry keeps one. The record is its head,
// the name, the blob, zeros to a whole word, and the CRC of every byte before it
static void record_appended(VerbaLinea *line, const char *name, const char *blob, unsigned int priority)
{
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    const unsigned long long blob_length = cellul.len(&(CatenaFinitaCfg){.src = blob, .cap = POOL_BYTES});
    const unsigned long long whole = QRY_RECORD_BYTES(name_length, blob_length);
    unsigned char bytes[512];
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = EMBED_SIZEOF(bytes)});
    // the record's name is far shorter than its limit
    const QryRecord head = {7ULL, blob_length, (unsigned int)name_length, priority};
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &head, .bytes = EMBED_SIZEOF(head)});
    memor.cpy(&(MemoriaCfg){.dst = bytes + EMBED_SIZEOF(head), .src = name, .bytes = name_length});
    memor.cpy(&(MemoriaCfg){.dst = bytes + EMBED_SIZEOF(head) + name_length, .src = blob, .bytes = blob_length});
    const unsigned long long crc = qry_record_crc(bytes, whole - 8ULL);
    memor.cpy(&(MemoriaCfg){.dst = bytes + whole - 8ULL, .src = &crc, .bytes = EMBED_SIZEOF(crc)});
    (void)mmgr_line_put_n(line, (const char *)bytes, whole);
}

// the row `at`, into `row`: whether it is of `type` with the text `text`
static int row_is(unsigned int at, unsigned int type, const char *text, CliRunsRow *row)
{
    return EMBED_CALL(cli_runs_pane.row, CliRunsPaneCfg, .at = at, .row = row) && (row->type == type) &&
           ((text == EMBED_NULL) ||
            ((row->text_length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
             (memor.cmp(&(MemoriaCfg){.src = row->text, .other = text, .bytes = row->text_length}) == 0)));
}

// whether the row's second text is `text`
static int second_is(const CliRunsRow *row, const char *text)
{
    return (row->second_length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = row->second, .other = text, .bytes = row->second_length}) == 0);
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
    static char s_empty[PATH_MAX_LEN];
    cli_check_folder("runs_tree", s_root);
    cli_check_folder("runs_empty", s_empty);
    char qry[2048];
    VerbaLinea run = {qry, EMBED_SIZEOF(qry), 0ULL};
    record_appended(&run, "hello", "x", QRY_ORDINARY);
    record_appended(&run, "conference_why_it_failed", "alpha: because\n\noverseer: ruled so\n", QRY_ORDINARY);
    record_appended(&run, "panic", "boom\nline two\n", QRY_PANIC);
    file_written(s_root, "runs/a.qry", qry, run.at);
    const char *const lessons = "lesson cause_a * alias_a\nnot a lesson\nlesson cause_b carrier_b alias_b\n";
    file_written(s_root, "runs/overseer.txt", lessons,
                 cellul.len(&(CatenaFinitaCfg){.src = lessons, .cap = POOL_BYTES}));

    const GuiPaneTable *const table = gui_runs_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "runs") == table, "the Runs tool has the table");
    EMBED_CALL(cli_runs_pane.begin, CliRunsPaneCfg, .woken = EMBED_NULL);
    cli_check(EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 0u, "nothing is listed before a step");
    cli_check(EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = s_root, .now_ms = 1000ULL, .displayed = 1),
              "the first step lists the tree's runs");
    cli_check(EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 5u,
              "a folder, its run, the lessons' head and two lessons are five rows");
    CliRunsRow row;
    cli_check(row_is(0u, CLI_RUNS_ROW_FOLDER, "runs", &row), "the folder's row carries its path");
    cli_check(row_is(1u, CLI_RUNS_ROW_RUN, "a", &row) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = row.path, .cap = POOL_BYTES, .other = "runs/a.qry", .other_cap = 11u}) &&
                  (row.size == run.at) && !row.live && !row.open && (row.panicked == 0ULL),
              "the run's row carries its name without the ending, its path, its bytes and no writer");
    cli_check(row_is(2u, CLI_RUNS_ROW_LESSONS, EMBED_NULL, &row), "the lessons' head follows the runs");
    cli_check(row_is(3u, CLI_RUNS_ROW_LESSON, "cause_a", &row) && second_is(&row, "*") && (row.third_length == 7ULL) &&
                  (memor.cmp(&(MemoriaCfg){.src = row.third, .other = "alias_a", .bytes = 7u}) == 0),
              "a lesson's row carries its cause, its carrier and its stand-in");
    cli_check(row_is(4u, CLI_RUNS_ROW_LESSON, "cause_b", &row) && second_is(&row, "carrier_b"),
              "a line that is no lesson is passed over and the next lesson follows");
    cli_check(!EMBED_CALL(cli_runs_pane.row, CliRunsPaneCfg, .at = 5u, .row = &row), "no row is past the last");
    unsigned int live = 9u;
    unsigned int panicked = 9u;
    EMBED_CALL(cli_runs_pane.marks, CliRunsPaneCfg, .live_out = &live, .panicked_out = &panicked);
    cli_check((live == 0u) && (panicked == 0u), "no run is live and none has panicked");
    cli_check(!EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = s_root, .now_ms = 3000ULL, .displayed = 1),
              "with no run live a later step lists nothing again");
    cli_check(EMBED_CALL(cli_runs_pane.deadline_ms, CliRunsPaneCfg, .root = s_root, .displayed = 1) == 0ULL,
              "with no run live no beat is awaited");

    char other[512];
    VerbaLinea second_run = {other, EMBED_SIZEOF(other), 0ULL};
    record_appended(&second_run, "one", "y", QRY_CRITICAL);
    file_written(s_root, "runs/b.qry", other, second_run.at);
    EMBED_CALL(cli_qry_path_root.run_write, CliQryPathRootCfg, .root = s_root, .path = "runs/b.qry",
               .length = EMBED_SIZEOF("runs/b.qry") - 1u);
    cli_check(EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = s_root, .now_ms = 3100ULL, .displayed = 1),
              "a run the watch saw written has the runs listed again");
    cli_check((EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 6u) &&
                  row_is(2u, CLI_RUNS_ROW_RUN, "b", &row) && (row.size == second_run.at),
              "the new run follows the first in the order of their paths");

    EMBED_CALL(cli_runs_pane.toggle, CliRunsPaneCfg, .at = 1u, .root = s_root);
    cli_check(EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 16u,
              "the run opened adds its panic's head and two lines, the question and two accounts, the count and three "
              "records");
    cli_check(row_is(1u, CLI_RUNS_ROW_RUN, "a", &row) && row.open, "the run's row is opened");
    cli_check(row_is(2u, CLI_RUNS_ROW_PANIC, EMBED_NULL, &row) && (row.number == 2ULL),
              "the panic's head carries its sequence");
    cli_check(row_is(3u, CLI_RUNS_ROW_PANIC_LINE, "boom", &row) &&
                  row_is(4u, CLI_RUNS_ROW_PANIC_LINE, "line two", &row),
              "the panic's text takes a row a line");
    cli_check(row_is(5u, CLI_RUNS_ROW_QUESTION, "why it failed", &row),
              "the conference's question reads its name with each underscore a space");
    cli_check(row_is(6u, CLI_RUNS_ROW_ACCOUNT, "because", &row) && second_is(&row, "alpha") && !row.ruling,
              "an account's row carries the expert and the expert's account");
    cli_check(row_is(7u, CLI_RUNS_ROW_ACCOUNT, "ruled so", &row) && second_is(&row, "overseer") && row.ruling,
              "the overseer's line is the ruling, the blank line between passed over");
    cli_check(row_is(8u, CLI_RUNS_ROW_COUNT, EMBED_NULL, &row) && (row.number == 3ULL) && !row.live &&
                  (row.size == 0ULL),
              "the count row counts the records, none live and no bytes left over");
    cli_check(row_is(9u, CLI_RUNS_ROW_BLOB, "hello", &row) && (row.number == 0ULL) && (row.size == 1ULL) &&
                  (row.priority == QRY_ORDINARY),
              "the first record's row carries its sequence, name, bytes and priority");
    cli_check(row_is(10u, CLI_RUNS_ROW_BLOB, "conference_why_it_failed", &row) && (row.number == 1ULL),
              "the conference's record follows");
    cli_check(row_is(11u, CLI_RUNS_ROW_BLOB, "panic", &row) && (row.priority == QRY_PANIC),
              "the panic's record carries its priority");
    cli_check(row_is(12u, CLI_RUNS_ROW_RUN, "b", &row) && !row.open, "the second run follows the detail");
    cli_check(row_is(13u, CLI_RUNS_ROW_LESSONS, EMBED_NULL, &row), "the lessons follow the folder's runs");

    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const int rows_top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(rows_top == frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PANE_HEAD,
              "the rows are under the pane's head alone");
    const Rect first =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 0u);
    unsigned int hit_row = 0u;
    cli_check(EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = first.x + 20, .y = first.y + TREE_ROW_HEIGHT + 3, .row_pointer = &hit_row) &&
                  (hit_row == 1u),
              "a press on the second row lands on the run");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Runs", .tree = "");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .open_out = &open, .root = s_root) &&
                  (EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 6u),
              "the run's row pressed closes it and opens no file");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .open_out = &open, .root = s_root) &&
                  (EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 6u),
              "a folder's row pressed changes nothing");

    cli_check(EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = s_empty, .now_ms = 4000ULL, .displayed = 1) &&
                  (EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 1u) &&
                  row_is(0u, CLI_RUNS_ROW_EMPTY, EMBED_NULL, &row),
              "another tree with no run lists one row that reads so");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Runs", .tree = "");
    cli_check(EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = EMBED_NULL, .now_ms = 5000ULL, .displayed = 0) &&
                  (EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u) == 0u),
              "no tree leaves no rows");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
