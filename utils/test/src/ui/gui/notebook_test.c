// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_test.c: the notebook view over the editor, on a model that the check opens. A code cell with an output
// and a markdown cell show as rows under the bar, each cell with an add row after it.
//
// The bar holds the kernel's text at its left and five tools at its right. A pixel on a row hits that row of the
// model. A press on the code cell's source gives the keys to the cell at the press's column, and the text typed goes
// into the cell. Escape lets the cell go, and the view stays open. A press on an add row adds a cell after its cell.
// The menu of a row is its cell's menu
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/command_line/commands.h"
#include "../../../../../ui/cli/src/command_line/view_commands.h"
#include "../../../../../ui/cli/src/notebooks/notebook_cells.h"
#include "../../../../../ui/gui/src/notebook.h"
#include "../cli/cli_check.h"

// a code cell that printed `hi`, then a markdown cell
static const char s_notebook[] =
    "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":1,\"id\":\"a\",\"metadata\":{},\"outputs\":[{\"name\":"
    "\"stdout\",\"output_type\":\"stream\",\"text\":[\"hi\\n\"]}],\"source\":[\"x = 1\"]},{\"cell_type\":"
    "\"markdown\",\"id\":\"b\",\"metadata\":{},\"source\":[\"# Title\"]}],\"metadata\":{},\"nbformat\":4,"
    "\"nbformat_minor\":5}\n";

static const char s_key[] = "window:nb.ipynb";

// the pixel at x, y of the raster
static Color pixel(const Raster *raster, int x, int y)
{
    // the pixel is inside the raster
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// whether the first row of the frame holds `text`
static int first_row_is(const char *text)
{
    CliNotebookFrame *frame = NULL;
    if (!EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = s_key, .count = 1u,
                    .frame_out = &frame))
    {
        return 0;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 64ULL});
    const int same = (frame->row[0].length == length) &&
                     (memor.cmp(&(MemoriaCfg){.src = frame->bytes + frame->row[0].text, .other = text,
                                              .bytes = length}) == 0);
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
    return same;
}

// a command of a button, run by the CLI as the window runs it
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    int ran = 0;
    (void)EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words, .count = count,
                     .root = NULL, .ran_out = &ran);
    return ran;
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
    Icons icons;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &icons);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");

    cli_check(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = s_key, .path = "nb.ipynb",
                         .text = s_notebook, .size = sizeof(s_notebook) - 1u, .err_msg = &why),
              "the notebook opens as a model");
    gui_notebook_show(s_key);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = gui_notebook_shown(), .other = s_key, .cap = sizeof(s_key)}),
              "the view shows the model's key");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = gui_notebook_work_table(), .frame = &frame,
               .glyphs = &glyphs);
    cli_check(EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = s_key) == 5u,
              "the model's rows: the code cell's source, its output and add row, then the markdown's two");

    // the bar over the body, a row each GUI_NOTEBOOK_ROW pixels at the frame's scale
    const Color ground = 0xFF102030u;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &work, .frame = &frame, .raster = &raster, .glyphs = &glyphs,
               .icons = &icons, .palette = palette);
    const int body_y = frame.editor.y + GUI_NOTEBOOK_BAR;
    const int row_x = frame.editor.x + GUI_NOTEBOOK_GUTTER + GUI_NOTEBOOK_PAD + 200;
    const int stripe_x = frame.editor.x + GUI_NOTEBOOK_GUTTER + 1;
    const Color bar = pixel(&raster, frame.editor.x + 4, frame.editor.y + 4);
    const Color empty = pixel(&raster, row_x, frame.editor.y + frame.editor.height - 4);
    cli_check((bar != ground) && (bar != empty) && (pixel(&raster, frame.editor.x + 4, body_y - 1) != bar),
              "the bar has a ground of its own and a line along its foot");
    const Color well = pixel(&raster, row_x, body_y + (GUI_NOTEBOOK_ROW / 2));
    cli_check((well != empty) && (pixel(&raster, stripe_x, body_y + (GUI_NOTEBOOK_ROW / 2)) != well) &&
                  (pixel(&raster, row_x, body_y + (2 * GUI_NOTEBOOK_ROW) + 2) == empty),
              "a source row has a ground of its own and a stripe at its left, and the add row has none");

    // the hits: the kernel's text, the five tools from the right, Stop last, and the rows
    const int tools_y = frame.editor.y + (GUI_NOTEBOOK_BAR / 2);
    const int right = frame.editor.x + frame.editor.width - GUI_NOTEBOOK_PAD;
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                         .x = frame.editor.x + GUI_NOTEBOOK_PAD + 4, .y = tools_y) == GUI_NOTEBOOK_KERNEL,
              "the kernel's text is at the bar's left");
    int tools_at = 1;
    for (unsigned int which = GUI_NOTEBOOK_RUN_ALL; which <= GUI_NOTEBOOK_STOP; which += 1u)
    {
        // the tools are five, far inside an int
        const int from_right = (int)(GUI_NOTEBOOK_STOP - which) + 1;
        tools_at = tools_at && (EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame,
                                           .x = right - (from_right * GUI_NOTEBOOK_TOOL) + 4, .y = tools_y) == which);
    }
    cli_check(tools_at, "the tools are at the bar's right, Stop last");
    cli_check(EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = row_x,
                         .y = body_y + (3 * GUI_NOTEBOOK_ROW) + 4) == GUI_NOTEBOOK_ROWS + 3u,
              "a pixel on a row hits that row of the model");

    // a press on the code cell's source past its end, then text typed into the cell
    const unsigned int source = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = row_x,
                                           .y = body_y + 4);
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = source,
                     .x = row_x, .y = body_y + 4);
    cli_check(EMBED_CALL(window_work.text, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .text = "2",
                         .length = 1ULL) &&
                  first_row_is("x = 12"),
              "a press past a source line's end puts the keys at its end, and text typed goes into the cell");
    cli_check(EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = s_key),
              "the notebook has changes not saved");
    cli_check(
        EMBED_CALL(window_work.key, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .name = "Escape") &&
            EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &work),
        "Escape lets the cell go, and the view stays open");
    cli_check(EMBED_CALL(window_work.text, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .text = "3",
                         .length = 1ULL) &&
                  first_row_is("x = 12"),
              "text with no cell in the edit is taken and goes nowhere");

    // the add row after the code cell adds a code cell, and a row's menu is its cell's
    const unsigned int add = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = row_x,
                                        .y = body_y + (2 * GUI_NOTEBOOK_ROW) + 4);
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = add);
    cli_check(EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = s_key) == 7u,
              "a press on an add row adds a cell after its cell");
    cli_check(EMBED_CALL(window_work.menu, WorkCfg, .work_read = &work, .frame = &frame, .glyphs = &glyphs,
                         .index = GUI_NOTEBOOK_ROWS) &&
                  (menus_own_count() != 0u),
              "a row's menu is built as its cell's");
    cli_check(!EMBED_CALL(window_work.menu, WorkCfg, .work_read = &work, .frame = &frame, .glyphs = &glyphs,
                          .index = GUI_NOTEBOOK_KERNEL),
              "the bar has no menu of its own");
    cli_check(EMBED_CALL(window_work.wheel, WorkCfg, .work = &work, .frame = &frame, .glyphs = &glyphs, .x = row_x,
                         .y = body_y + 4, .rows = 1),
              "the wheel over the rows is taken");

    EMBED_CALL(window_work.close, WorkCfg, .work = &work, .frame = &frame);
    cli_check(EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = s_key),
              "the view's close leaves the model open with its tab");
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = s_key);

    // a notebook with no cells: an add row alone, and a press on it adds the first cell
    static const char s_empty[] = "{\"cells\":[],\"metadata\":{},\"nbformat\":4,\"nbformat_minor\":5}\n";
    cli_check(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = s_key, .path = "nb.ipynb",
                         .text = s_empty, .size = sizeof(s_empty) - 1u, .err_msg = &why) &&
                  (EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = s_key) == 0u),
              "a notebook with no cells opens with no rows");
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = gui_notebook_work_table(), .frame = &frame,
               .glyphs = &glyphs);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &work, .frame = &frame, .raster = &raster, .glyphs = &glyphs,
               .icons = &icons, .palette = palette);
    cli_check(pixel(&raster, row_x, body_y + (GUI_NOTEBOOK_ROW / 2)) !=
                  pixel(&raster, row_x, body_y + (3 * GUI_NOTEBOOK_ROW) + (GUI_NOTEBOOK_ROW / 2)),
              "the add row's line is drawn across the first row");
    const unsigned int alone = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &work, .frame = &frame, .x = row_x,
                                          .y = body_y + 4);
    (void)EMBED_CALL(window_work.press, WorkCfg, .command_run = command_ran, .work = &work, .frame = &frame, .glyphs = &glyphs, .index = alone);
    cli_check((alone == GUI_NOTEBOOK_ROWS) &&
                  (EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = s_key) == 2u),
              "a press on the lone add row adds the first cell");
    EMBED_CALL(window_work.close, WorkCfg, .work = &work, .frame = &frame);
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = s_key);

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
