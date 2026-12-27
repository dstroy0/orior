// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runs.c: the Runs pane's rows as the runs listing lists them
#include "runs.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/runs/qry.h"

typedef struct
{
    const GuiPaneCfg *pane;
    int x;
    unsigned int face;
    unsigned int size;
    const char *text;
    unsigned long long length;
    Color color;
    unsigned long long bytes;
    VerbaLinea *line;
} RunsCtx;

static const char *runs_title(const GuiPaneCfg *args)
{
    (void)args;
    return "Runs";
}

static unsigned int runs_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(cli_runs_pane.rows, CliRunsPaneCfg, .at = 0u);
}

// `bytes` written into `line`: under 1024 in bytes, under a mebibyte in kibibytes to a tenth, else in mebibytes to a
// tenth
EMBED_INLINE void runs_size_write(const RunsCtx *args)
{
    VerbaLinea *const line = args->line;
    if (args->bytes < 1024ULL)
    {
        mmgr_line_decimal(line, args->bytes, 1u);
        mmgr_line_put(line, " B");
        return;
    }
    const unsigned long long unit = (args->bytes < (1ULL << 20u)) ? 1024ULL : (1ULL << 20u);
    const unsigned long long tenths = ((args->bytes * 10ULL) + (unit / 2ULL)) / unit;
    mmgr_line_decimal(line, tenths / 10ULL, 1u);
    mmgr_line_ch(line, '.');
    mmgr_line_decimal(line, tenths % 10ULL, 1u);
    mmgr_line_put(line, (unit == 1024ULL) ? " KB" : " MB");
}

// a bar down the row from x, GUI_RUNS_BAR wide, in `color` faded with the side
EMBED_INLINE void runs_bar_draw(const RunsCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = pane->raster,
               .rect = EMBED_CALL(
                   raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){args->x, pane->rect.y,
                                 EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_RUNS_BAR),
                                 pane->rect.height},
                   .other = pane->clip),
               .color = FRAME_FADED(args->color, pane->frame->side_share));
}

// `length` bytes of `text` drawn ending at the row's right padding, `face` at `size`, in `color`: the x they start at
EMBED_INLINE float runs_text_draw_right(const RunsCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD);
    const float width = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = pane, .face = args->face,
                                   .size = args->size, .text = args->text, .length = args->length);
    const float x = (float)(pane->rect.x + pane->rect.width - pad) - width;
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .face = args->face, .size = args->size,
                     .x_f32 = x, .text = args->text, .length = args->length, .color = args->color);
    return x;
}

// a row drawn. That is the empty row's text, a folder's path, or a run's name with `live`, `panicked` or its bytes at
// the right. Also a panic's head and lines behind a bar in the error's color, and a conference's question and accounts
// behind a quiet bar. Last, the count, a record's sequence, name and bytes, and the lessons' head with each lesson's
// cause, carrier and stand-in
static void runs_row_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    const Rect rect = args->rect;
    CliRunsRow row;
    if (!EMBED_CALL(cli_runs_pane.row, CliRunsPaneCfg, .at = args->row, .row = &row))
    {
        return;
    }
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUNS_GAP);
    // a folder's, a run's and the empty row's left, and the detail's left, where its bars, counts, records and lessons
    // start. Also a text's left past a bar
    const int left = rect.x + pad;
    const int detail = left + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUNS_DETAIL_PAD);
    const int past_bar = detail + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUNS_BAR) +
                         EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUNS_BAR_PAD);
    // the rows are fewer than an int counts
    const int pointed =
        EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->pointed == (int)args->row;
    char digits[64];
    VerbaLinea line = {digits, EMBED_SIZEOF(digits), 0ULL};
    switch (row.type)
    {
    case CLI_RUNS_ROW_EMPTY:
        (void)EMBED_CALL(
            gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD, .size = GUI_RUNS_TEXT_SIZE,
            .x_f32 = (float)left, .text = command_line_message("runs.no-runs"),
            .length = cellul.len(&(CatenaFinitaCfg){.src = command_line_message("runs.no-runs"), .cap = POOL_BYTES}),
            .color = palette->text_3);
        break;
    case CLI_RUNS_ROW_FOLDER:
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_SMALL_SIZE, .x_f32 = (float)left, .text = row.text, .length = row.text_length,
                         .color = palette->text_3);
        break;
    case CLI_RUNS_ROW_RUN: {
        if (row.open && !pointed)
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = args->clip,
                       .color = FRAME_FADED(palette->line, args->frame->side_share));
        }
        float right_x;
        if (row.live)
        {
            const char *const label = command_line_message((row.panicked != 0ULL) ? "runs.panicked" : "runs.live");
            right_x =
                EMBED_CALL(runs_text_draw_right, RunsCtx, .pane = args, .face = FACE_HEAD, .size = GUI_RUNS_SMALL_SIZE,
                           .text = label, .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = LABEL_MAX_LEN}),
                           .color = (row.panicked != 0ULL) ? palette->error : palette->signal);
        }
        else
        {
            EMBED_CALL(runs_size_write, RunsCtx, .line = &line, .bytes = row.size);
            right_x =
                EMBED_CALL(runs_text_draw_right, RunsCtx, .pane = args, .face = FACE_CODE, .size = GUI_RUNS_SMALL_SIZE,
                           .text = digits, .length = line.at, .color = palette->text_3);
        }
        const Rect text_clip =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){rect.x, rect.y, (int)right_x - gap - rect.x, rect.height}, .other = args->clip);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_TEXT_SIZE, .x_f32 = (float)left, .text = row.text, .length = row.text_length,
                         .color = (pointed || row.open) ? palette->text : palette->text_2, .clip = text_clip,
                         .clipped = 1);
        break;
    }
    case CLI_RUNS_ROW_PANIC:
        EMBED_CALL(runs_bar_draw, RunsCtx, .pane = args, .x = detail, .color = palette->error);
        mmgr_line_put(&line, "panic #");
        mmgr_line_decimal(&line, row.number, 1u);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_SMALL_SIZE, .x_f32 = (float)past_bar, .text = digits, .length = line.at,
                         .color = palette->error);
        break;
    case CLI_RUNS_ROW_PANIC_LINE:
        EMBED_CALL(runs_bar_draw, RunsCtx, .pane = args, .x = detail, .color = palette->error);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_TEXT_SIZE, .x_f32 = (float)past_bar, .text = row.text,
                         .length = row.text_length, .color = palette->text);
        break;
    case CLI_RUNS_ROW_QUESTION:
        EMBED_CALL(runs_bar_draw, RunsCtx, .pane = args, .x = detail, .color = palette->text_3);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = GUI_RUNS_TEXT_SIZE, .x_f32 = (float)past_bar, .text = row.text,
                         .length = row.text_length, .color = palette->text_2);
        break;
    case CLI_RUNS_ROW_ACCOUNT: {
        EMBED_CALL(runs_bar_draw, RunsCtx, .pane = args, .x = detail, .color = palette->text_3);
        float x = (float)past_bar;
        if (row.second_length != 0ULL)
        {
            x = EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                           .size = GUI_RUNS_TEXT_SIZE, .x_f32 = x, .text = row.second, .length = row.second_length,
                           .color = row.ruling ? palette->signal : palette->text_2) +
                (float)gap;
        }
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_TEXT_SIZE, .x_f32 = x, .text = row.text, .length = row.text_length,
                         .color = row.ruling ? palette->signal : palette->text);
        break;
    }
    case CLI_RUNS_ROW_COUNT:
        command_line_message_put(&(MessageCfg){.id = (row.number == 1ULL)
                                                         ? (row.live ? "runs.blob-so-far" : "runs.blob")
                                                         : (row.live ? "runs.blobs-so-far" : "runs.blobs"),
                                               .out = &line,
                                               .number_names = (const char *const[]){"count"},
                                               .numbers = (const unsigned long long[]){row.number},
                                               .number_count = 1u});
        if (row.size != 0ULL)
        {
            command_line_message_put(&(MessageCfg){.id = "runs.partial-record",
                                                   .out = &line,
                                                   .number_names = (const char *const[]){"count"},
                                                   .numbers = (const unsigned long long[]){row.size},
                                                   .number_count = 1u});
        }
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = GUI_RUNS_SMALL_SIZE, .x_f32 = (float)detail, .text = digits, .length = line.at,
                         .color = palette->text_3);
        break;
    case CLI_RUNS_ROW_BLOB: {
        EMBED_CALL(runs_size_write, RunsCtx, .line = &line, .bytes = row.size);
        const float right_x =
            EMBED_CALL(runs_text_draw_right, RunsCtx, .pane = args, .face = FACE_CODE, .size = GUI_RUNS_SMALL_SIZE,
                       .text = digits, .length = line.at, .color = palette->text_3);
        line.at = 0ULL;
        mmgr_line_ch(&line, '#');
        mmgr_line_decimal(&line, row.number, 1u);
        const float after = EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                                       .size = GUI_RUNS_SMALL_SIZE, .x_f32 = (float)detail, .text = digits,
                                       .length = line.at, .color = palette->text_3);
        Color name_color = palette->text_2;
        if (row.priority == QRY_PANIC)
        {
            name_color = palette->error;
        }
        else if (row.priority == QRY_CRITICAL)
        {
            name_color = palette->text;
        }
        const Rect text_clip =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){rect.x, rect.y, (int)right_x - gap - rect.x, rect.height}, .other = args->clip);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_SMALL_SIZE, .x_f32 = after + (float)gap, .text = row.text,
                         .length = row.text_length, .color = name_color, .clip = text_clip, .clipped = 1);
        break;
    }
    case CLI_RUNS_ROW_LESSONS:
        (void)EMBED_CALL(
            gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD, .size = GUI_RUNS_SMALL_SIZE,
            .x_f32 = (float)detail, .text = command_line_message("runs.lessons"),
            .length = cellul.len(&(CatenaFinitaCfg){.src = command_line_message("runs.lessons"), .cap = LABEL_MAX_LEN}),
            .color = palette->text_3);
        break;
    case CLI_RUNS_ROW_LESSON: {
        float x = EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                             .size = GUI_RUNS_TEXT_SIZE, .x_f32 = (float)detail, .text = row.text,
                             .length = row.text_length, .color = palette->text) +
                  (float)gap;
        x = EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                       .size = GUI_RUNS_TEXT_SIZE, .x_f32 = x, .text = row.second, .length = row.second_length,
                       .color = palette->text_3) +
            (float)gap;
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                         .size = GUI_RUNS_TEXT_SIZE, .x_f32 = x, .text = row.third, .length = row.third_length,
                         .color = palette->text_2);
        break;
    }
    default:
        break;
    }
}

// a press on a run's row opens the run, read whole, or closes it where it is open. No row opens a file
static int runs_press(const GuiPaneCfg *args)
{
    EMBED_CALL(cli_runs_pane.toggle, CliRunsPaneCfg, .at = args->row, .root = args->root);
    return 0;
}

// the runs listed anew as the pane shows
static void runs_read(const GuiPaneCfg *args)
{
    if (args->event == GUI_PANE_DISPLAYED)
    {
        EMBED_CALL(cli_runs_pane.relist, CliRunsPaneCfg, .root = args->root, .now_ms = clock_milliseconds());
    }
}

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *runs_row_text(const GuiPaneCfg *args)
{
    static CliRunsRow s_named;
    if (!EMBED_CALL(cli_runs_pane.row, CliRunsPaneCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = s_named.text_length;
    return s_named.text;
}

static const GuiPaneTable s_pane_table = {
    .remote_dot = 1,
    .row_text = runs_row_text,
    .tool = "runs",
    .title = runs_title,
    .rows = runs_rows,
    .row_draw = runs_row_draw,
    .press = runs_press,
    .read = runs_read,
};

const GuiPaneTable *gui_runs_pane_table(void)
{
    return &s_pane_table;
}
