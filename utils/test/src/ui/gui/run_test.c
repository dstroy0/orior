// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_test.c: the Run pane's check through its table's hooks, against a catalog of the check's own. The Run tool has
// the table, and the table is in the panel at the work's foot. With no tree, it lists no rows and draws its head under
// its title. A press on a group's row opens the group. A press on a job's row chooses the job, and its file and params
// show under it. A press on a param takes the keys, the text reaches its value, and Escape lets the keys go.
//
// The head's field takes the keys for the filter, and the CLI applies the filter. Start without a value that it needs
// draws the refusal and starts no run. Stop with no run does nothing. A run's lines show in their spans' colors without
// the escape bytes, and its end comes last. The pane follows its last row as lines arrive. The wheel scrolls only until
// the last row fills the panel
#include "../../../../../includes/develop/runner/job_runs.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/gui_icons.h"
#include "../../../../../ui/gui/src/run.h"
#include "../cli/cli_check.h"

#define RUN_HEIGHT 260

static CatalogJob s_jobs[8];
static Param s_params[8];
static CatalogStep s_steps[8];
static Arg s_args[8];
static unsigned int s_lists[16];
static char s_text[4096];
static Catalog s_catalog;

// the check's catalog: a build job with a required word, and a sim job
static void catalog_positioned(void)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 8u,
               .params = s_params, .params_max = 8u, .steps = s_steps, .steps_max = 8u, .request = s_args,
               .args_max = 8u, .lists = s_lists, .lists_max = 16u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    (void)EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_catalog, .id = "build/alpha",
                     .group = "build", .title = "Alpha build", .file = "src/alpha.sh", .about = "builds the alpha",
                     .opens = "");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_catalog, .key = "name", .type = "word",
               .required = 1);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = &s_catalog, .text = "job.sh",
               .program = PROGRAM_BASH);
    (void)EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_catalog, .id = "sim/gamma", .group = "sim",
                     .title = "Gamma sim", .file = "src/gamma.sh", .about = "a simulation", .opens = "");
}

// the row `at` of the CLI's rows, its type into `type`: 1, or 0 past the last
static int row_type(unsigned int at, unsigned int *type)
{
    JobRunRow row;
    const int read = EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = at, .row_out = &row);
    *type = read ? row.type : 0xffffffffu;
    return read;
}

// the first row of `type`, the rows' count where none is
static unsigned int row_of(unsigned int type)
{
    unsigned int at = 0u;
    unsigned int each = 0u;
    while (row_type(at, &each) && (each != type))
    {
        at += 1u;
    }
    return at;
}

// a report stored as the store's sink stores a run's event from the run's thread
static void reported(unsigned int type, unsigned long long run, const char *job, unsigned int stream, const char *text)
{
    EMBED_CALL(job_runs_report.store, JobRunsReportCfg, .type = type, .run = run, .job = job, .stream = stream,
               .text = text, .has_code = type == JOB_RUNS_ENDED);
}

// The command `name` with its `count` `words` that the pane hands to the window, run as the window runs it. Start of
// a job keeps the chosen job's form and starts it, and Stop stops the displayed run
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    if ((count != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "job-start", .cap = 16ULL}))
    {
        return EMBED_CALL(job_runs_row.choose, JobRunsRowCfg, .id = words[0], .path_out = EMBED_NULL,
                          .chosen_stays = 1) &&
               EMBED_CALL(job_runs_run.start, JobRunsRunCfg, .root = ".");
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "stop", .cap = 16ULL}) &&
           EMBED_CALL(job_runs_run.stop, JobRunsRunCfg, .root = ".");
}

// whether any pixel of `rect` differs from `ground`
static int rect_touched(const Raster *raster, Rect rect, Color ground)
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

// whether a pixel of `rect` shows red above all: its red channel well over its green and blue
static int rect_reddened(const Raster *raster, Rect rect)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rectangle is inside the raster
            const Color pixel = raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
            const unsigned int red = (pixel >> 16u) & 0xffu;
            const unsigned int green = (pixel >> 8u) & 0xffu;
            const unsigned int blue = pixel & 0xffu;
            if ((red > green + 60u) && (red > blue + 60u))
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
    EMBED_CALL(frame_displayed.terminal, FrameDisplayedCfg, .frame = &frame, .height = RUN_HEIGHT, .away = 0);
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = gui_icons, .shapes_count = GUI_ICONS_COUNT);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    const Color ground = 0xFF102030u;
    const GuiPaneTable *const table = gui_run_pane_table();
    EMBED_CALL(job_runs_woken.begin, JobRunsWokenCfg, .woken = EMBED_NULL);

    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "run") == table, "the Run tool has the table");
    const Rect region = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(table->foot && (region.y == frame.terminal.y) && (region.height == frame.terminal.height),
              "the Run pane is in the panel at the work's foot");

    // no tree: no rows, the head drawn under the title
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_DISPLAYED, .root = EMBED_NULL);
    const GuiPane *const pane = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = 1u);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    cli_check(EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 0u, "with no tree no row is");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Run", .tree = "");
    const int rows_top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check(rect_touched(&raster, (Rect){region.x, region.y, region.width, rows_top - region.y}, ground),
              "the head is drawn under the title in the panel");
    cli_check(!rect_touched(&raster, frame.editor, ground), "nothing is drawn in the editor");

    // the check's catalog: a group's row pressed opens it, a job's chooses it
    catalog_positioned();
    EMBED_CALL(job_runs_root.read, JobRunsRootCfg, .root = EMBED_NULL, .catalog = &s_catalog);
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = table, .event = GUI_PANE_VIEW, .root = EMBED_NULL);
    cli_check(EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 2u,
              "the two groups are listed and the view's change reads nothing");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    cli_check(
        !EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .pane_number = 1u, .open_out = &open) &&
            (EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 3u),
        "a group's row pressed opens it and opens no file");
    (void)EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .pane_number = 1u, .open_out = &open);
    unsigned int type = 0u;
    cli_check(row_type(2u, &type) && (type == JOB_RUN_ABOUT) && row_type(3u, &type) && (type == JOB_RUN_PARAM),
              "a job pressed is chosen, its file and its param under it");

    // a param pressed takes the keys, and the text and the keys reach its value
    cli_check(!pane->keys, "the pane has no keys yet");
    (void)EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 3u, .pane_number = 1u, .open_out = &open);
    cli_check(pane->keys, "a param's field pressed takes the keys");
    cli_check(EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane_number = 1u, .text = "ab", .length = 2ULL),
              "the text typed is taken");
    JobRunRow param;
    cli_check(EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = 3u, .row_out = &param) &&
                  (param.second_length == 2ULL) &&
                  (memor.cmp(&(MemoriaCfg){.src = param.second, .other = "ab", .bytes = 2u}) == 0),
              "the text typed is the param's value");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Backspace") &&
                  EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = 3u, .row_out = &param) &&
                  (param.second_length == 1ULL),
              "Backspace erases the value's last character");
    (void)EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Backspace");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Escape") && !pane->keys,
              "Escape lets the keys go");

    // the head: the field takes the keys for the filter, Start gets a refusal, and Stop has no run
    const Rect head = {region.x,
                       rows_top - EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg,
                                             .pane = &(GuiPaneCfg){.table = table, .frame = &frame},
                                             .x = GUI_PANE_BOX + GUI_PANE_CHOICE + GUI_RUN_REFUSAL),
                       region.width, 0};
    const int scaled_box = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg,
                                      .pane = &(GuiPaneCfg){.table = table, .frame = &frame}, .x = GUI_PANE_BOX);
    const int scaled_choice = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg,
                                         .pane = &(GuiPaneCfg){.table = table, .frame = &frame}, .x = GUI_PANE_CHOICE);
    const unsigned int field_action = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u,
                                                 .frame = &frame, .x = region.x + 40, .y = head.y + (scaled_box / 2));
    const unsigned int start_action =
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                   .x = region.x + 40, .y = head.y + scaled_box + (scaled_choice / 2));
    const unsigned int stop_action =
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                   .x = region.x + region.width - 40, .y = head.y + scaled_box + (scaled_choice / 2));
    cli_check((field_action == GUI_RUN_FIELD) && (start_action == GUI_RUN_START) && (stop_action == GUI_RUN_STOP),
              "the head's field, Start and Stop are found under the pointer");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u, .which = GUI_RUN_FIELD,
               .root = EMBED_NULL);
    cli_check(pane->keys && EMBED_CALL(job_runs_field.focused, JobRunsFieldCfg, .length_out = EMBED_NULL),
              "the field takes the keys for the filter");
    (void)EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane_number = 1u, .text = "gamma", .length = 5ULL);
    cli_check((EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 1u) && row_type(0u, &type) &&
                  (type == JOB_RUN_GROUP),
              "the filter typed lists the groups whose jobs contain it alone");
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        (void)EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Backspace");
    }
    (void)EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Escape");
    const unsigned int rows_before = EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u, .which = GUI_RUN_START, .root = ".",
               .command_run = command_ran);
    unsigned long long refused = 0ULL;
    (void)EMBED_CALL(job_runs_run.refusal, JobRunsRunCfg, .length_out = &refused);
    (void)EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL);
    cli_check((refused != 0ULL) && (row_of(JOB_RUN_RUN) == rows_before),
              "Start with the required value missing is refused and no run is");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Run", .tree = "");
    const int scaled_refusal = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg,
                                          .pane = &(GuiPaneCfg){.table = table, .frame = &frame}, .x = GUI_RUN_REFUSAL);
    cli_check(rect_reddened(&raster, (Rect){region.x, rows_top - scaled_refusal, region.width, scaled_refusal}),
              "the refusal is drawn under the buttons in the error color");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u, .which = GUI_RUN_STOP, .root = ".",
               .command_run = command_ran);
    cli_check(!EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = ".") &&
                  (EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == rows_before),
              "Stop with no run going does nothing");

    // a run's report: its lines drawn in their spans' colors, the escape bytes gone, its end after them
    reported(JOB_RUNS_STARTED, 77ULL, "build/alpha", JOB_RUN_STDOUT, EMBED_NULL);
    reported(JOB_RUNS_LINE, 77ULL, EMBED_NULL, JOB_RUN_STDOUT, "\x1b[31mREDREDRED\x1b[0m");
    cli_check(EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL), "the step takes the report in");
    const unsigned int run_row = row_of(JOB_RUN_RUN);
    const unsigned int line_row = row_of(JOB_RUN_LINE);
    JobRunRow line;
    cli_check((line_row == run_row + 1u) &&
                  EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = line_row, .row_out = &line) &&
                  (line.text_length == 9ULL) &&
                  (memor.chr(&(MemoriaCfg){.src = line.text, .bytes = line.text_length, .val = 0x1bu}) == EMBED_NULL),
              "the line is under its run without its escape bytes");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Run", .tree = "");
    const Rect line_rect =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = line_row);
    cli_check(rect_reddened(&raster, line_rect), "the line's span is drawn in the red of the sixteen");
    reported(JOB_RUNS_ENDED, 77ULL, EMBED_NULL, JOB_RUN_STDOUT, EMBED_NULL);
    (void)EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL);
    cli_check(row_of(JOB_RUN_END) == line_row + 1u, "the end is after the run's last line");

    // the pane at its last row follows the lines as they arrive; the wheel stops at the last row
    reported(JOB_RUNS_STARTED, 78ULL, "build/alpha", JOB_RUN_STDOUT, EMBED_NULL);
    (void)EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL);
    const int row_height = EMBED_CALL(gui_pane.row_height, GuiPaneCfg, .table = table, .frame = &frame);
    // the panel's rows are a few, a positive count
    const unsigned int displayed = (unsigned int)((region.y + region.height - rows_top) / row_height);
    const unsigned int located = EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
    EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = 1u,
               .scroll_rows = (located > displayed) ? located - displayed : 0u);
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        reported(JOB_RUNS_LINE, 78ULL, EMBED_NULL, JOB_RUN_STDOUT, "a line");
    }
    (void)EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL);
    const unsigned int count = EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
    EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame);
    cli_check(pane->scroll == count - displayed, "the pane follows its last row as the lines arrive");
    EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = 1u, .scroll_rows = 0u);
    cli_check(
        EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .rows = 1000) &&
            (pane->scroll == count - displayed),
        "the wheel scrolls no further than the last row fills the panel");
    EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = 1u, .scroll_rows = 0u);
    reported(JOB_RUNS_LINE, 78ULL, EMBED_NULL, JOB_RUN_STDOUT, "one more");
    (void)EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL);
    EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame);
    cli_check(pane->scroll == 0u, "a pane scrolled above its last row is where it is as a line arrives");

    EMBED_CALL(job_runs_woken.end, JobRunsWokenCfg, .woken = EMBED_NULL);
    cli_check(mmgr_owner_in_use(g_job_runs_owner) == 0u, "the store lets every cell go as it ends");
    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
