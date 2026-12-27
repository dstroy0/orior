// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_run.c: the Run pane's rows as the CLI's job runs answer them. The call draws each by its type from the row's
// texts and flags, and a line in the pieces that its spans cut it into. Also its head: the filter's field, and Start
// and Stop with the refusal under them. Last, every press, key and text passed to the CLI, which decides what each does
#include "../../../includes/text/messages/messages.h"
#include "run.h"

#include "../../../includes/develop/runner/job_runs.h"

#define RUN_PLACEHOLDER command_line_message("run-pane.filter-jobs")
#define RUN_START command_line_message("run-pane.start")
#define RUN_STOP command_line_message("run-pane.stop")

// the command IDs that Start and Stop run
#define RUN_START_COMMAND "job-start"
#define RUN_STOP_COMMAND "stop"

typedef struct
{
    const GuiPaneCfg *pane;
    const JobRunRow *row;
    float x_f32;
    const char *text;
    unsigned long long length;
    Color color;
    unsigned int face;
} RunCtx;

static const char *run_title(const GuiPaneCfg *args)
{
    (void)args;
    return "Run";
}

static unsigned int run_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
}

// the field's row, the buttons' row and the refusal's row
static int run_head(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PANE_BOX + GUI_PANE_CHOICE + GUI_RUN_REFUSAL;
}

// the filter's field, in the head's first row
EMBED_INLINE Rect run_field_rect(const RunCtx *args)
{
    return EMBED_CALL(gui_pane_field.field_rect, GuiPaneFieldCfg, .pane = args->pane, .y = args->pane->rect.y);
}

// the buttons' row, under the field's: Start in its left half, Stop in its right
EMBED_INLINE Rect run_buttons_rect(const RunCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    return (Rect){
        pane->rect.x, pane->rect.y + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_BOX),
        pane->rect.width, EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_CHOICE)};
}

EMBED_INLINE Rect run_start_rect(const RunCtx *args)
{
    const Rect buttons = EMBED_CALL(run_buttons_rect, RunCtx, .pane = args->pane);
    return (Rect){buttons.x, buttons.y, buttons.width / 2, buttons.height};
}

EMBED_INLINE Rect run_stop_rect(const RunCtx *args)
{
    const Rect buttons = EMBED_CALL(run_buttons_rect, RunCtx, .pane = args->pane);
    return (Rect){buttons.x + (buttons.width / 2), buttons.y, buttons.width - (buttons.width / 2), buttons.height};
}

// the refusal's row, under the buttons
EMBED_INLINE Rect run_refusal_rect(const RunCtx *args)
{
    const Rect buttons = EMBED_CALL(run_buttons_rect, RunCtx, .pane = args->pane);
    return (Rect){buttons.x, buttons.y + buttons.height, buttons.width,
                  EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args->pane, .x = GUI_RUN_REFUSAL)};
}

// the head drawn: the filter's field with the typed filter, and the caret while it takes the keys. Then Start, and
// Stop, quieter while no displayed run goes. Last, the refusal of the last start under them, where it is
static void run_head_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    const Rect field = EMBED_CALL(run_field_rect, RunCtx, .pane = args);
    // the filter copied out of the store's cell for the draw
    char filter[JOB_RUNS_FIELD_MAX];
    const unsigned long long length = EMBED_CALL(job_runs_field.filter, JobRunsFieldCfg, .text_out = filter);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = args, .rect = field, .right = field.x + field.width,
               .text = filter, .length = length, .placeholder = RUN_PLACEHOLDER,
               .keys = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->keys &&
                       EMBED_CALL(job_runs_field.focused, JobRunsFieldCfg, .length_out = EMBED_NULL));
    EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args,
               .rect = EMBED_CALL(run_start_rect, RunCtx, .pane = args), .text = RUN_START,
               .length = cellul.len(&(CatenaFinitaCfg){.src = RUN_START, .cap = 256ULL}),
               .pointed = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action ==
                          GUI_RUN_START);
    const Rect stop = EMBED_CALL(run_stop_rect, RunCtx, .pane = args);
    if (EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = args->root))
    {
        EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args, .rect = stop, .text = RUN_STOP,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = RUN_STOP, .cap = 256ULL}),
                   .pointed = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action ==
                              GUI_RUN_STOP);
    }
    else
    {
        // the box a choice is in, its text in the quietest color
        const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
        const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = 1);
        const Rect box = {stop.x + pad, stop.y + one, stop.width - (2 * pad), stop.height - (2 * one)};
        EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = args, .rect = box, .radius = GUI_PANE_RADIUS,
                   .color = palette->line);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                         .size = GUI_PANE_CHOICE_SIZE,
                         .x_f32 = (float)(box.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args,
                                                             .x = GUI_PANE_FIELD_PAD)),
                         .text = RUN_STOP, .length = cellul.len(&(CatenaFinitaCfg){.src = RUN_STOP, .cap = 256ULL}),
                         .color = palette->text_3, .clip = box);
    }
    unsigned long long refused = 0ULL;
    const char *const refusal = EMBED_CALL(job_runs_run.refusal, JobRunsRunCfg, .length_out = &refused);
    if (refused != 0ULL)
    {
        const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                         .size = GUI_RUN_REFUSAL_SIZE, .x_f32 = (float)(args->rect.x + pad), .text = refusal,
                         .length = refused, .color = palette->error,
                         .clip = EMBED_CALL(run_refusal_rect, RunCtx, .pane = args));
    }
}

// the action at x, y: the field, Start or Stop where the pixel is in it
static unsigned int run_head_hit(const GuiPaneCfg *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(run_field_rect, RunCtx, .pane = args), .x = args->x, .y = args->y))
    {
        return GUI_RUN_FIELD;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(run_start_rect, RunCtx, .pane = args), .x = args->x, .y = args->y))
    {
        return GUI_RUN_START;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = EMBED_CALL(run_stop_rect, RunCtx, .pane = args),
                   .x = args->x, .y = args->y))
    {
        return GUI_RUN_STOP;
    }
    return 0u;
}

// an action taken: the field takes the keys for the filter; Start starts the job chosen, every view saved first; Stop
// stops the run displayed
static void run_action(const GuiPaneCfg *args)
{
    switch (args->which)
    {
    case GUI_RUN_FIELD:
        EMBED_CALL(job_runs_field.filter_focus, JobRunsFieldCfg, .length_out = EMBED_NULL);
        if (args->pane_number != 0u)
        {
            EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 1);
        }
        return;
    case GUI_RUN_START: {
        // Start runs as the command that starts the chosen job by its id, through the window
        const char *const chosen[1] = {EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = args->root)};
        if ((args->command_run != EMBED_NULL) && (chosen[0][0] != '\0'))
        {
            (void)args->command_run(args->context, RUN_START_COMMAND, chosen, 1u);
        }
        return;
    }
    case GUI_RUN_STOP:
        // Stop runs as the Run menu's Stop, through the window
        if (args->command_run != EMBED_NULL)
        {
            (void)args->command_run(args->context, RUN_STOP_COMMAND, EMBED_NULL, 0u);
        }
        return;
    default:
        return;
    }
}

// `length` bytes of `text` drawn from `x_f32` in `color` and `face`, centered in the row: the x after them
EMBED_INLINE float run_text_draw(const RunCtx *args)
{
    return EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args->pane, .face = args->face,
                      .size = (args->face == FACE_HEAD) ? TREE_ROW_TEXT : GUI_RUN_LINE_SIZE, .x_f32 = args->x_f32,
                      .text = args->text, .length = args->length, .color = args->color);
}

// the color of a run's state: signal while it goes, the second mark's where it ended with 0, the error's otherwise
EMBED_INLINE Color run_state_color(const RunCtx *args)
{
    const Palette *const palette = args->pane->palette;
    const unsigned int flags = args->row->flags;
    return ((flags & JOB_RUN_LIVE) != 0u)     ? palette->signal
           : ((flags & JOB_RUN_OK) != 0u)     ? palette->mark[1]
           : ((flags & JOB_RUN_FAILED) != 0u) ? palette->error
                                              : palette->text_2;
}

// a line of the displayed run, drawn from `x_f32` in the code face. Each piece that its spans cut goes in the span's
// color of the sixteen, and bold where the span is. The rest goes in the stream's color, the errors' in the error
// color, and the commands' quieter
EMBED_INLINE void run_line_draw(const RunCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Palette *const palette = pane->palette;
    JobRunLine line;
    if (!EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = pane->row, .line_out = &line))
    {
        return;
    }
    const Color not_error = (line.stream == JOB_RUN_COMMAND) ? palette->text_3 : palette->editor_text;
    const Color base = (line.stream == JOB_RUN_STDERR) ? palette->error : not_error;
    float x = args->x_f32;
    unsigned long long at = 0ULL;
    for (unsigned int each = 0u; each < line.spans; each += 1u)
    {
        const TerminalXtermSpan *const span = &line.span[each];
        if (span->offset > at)
        {
            x = EMBED_CALL(run_text_draw, RunCtx, .pane = pane, .x_f32 = x, .text = line.text + at,
                           .length = span->offset - at, .color = base, .face = FACE_CODE);
        }
        x = EMBED_CALL(run_text_draw, RunCtx, .pane = pane, .x_f32 = x, .text = line.text + span->offset,
                       .length = span->length,
                       .color = (span->color < TERMINAL_COLORS) ? palette->terminal[span->color] : base,
                       .face = span->bold ? FACE_CODE_BOLD : FACE_CODE);
        at = (unsigned long long)span->offset + span->length;
    }
    if (at < line.length)
    {
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = pane, .x_f32 = x, .text = line.text + at,
                         .length = line.length - at, .color = base, .face = FACE_CODE);
    }
}

// a box `GUI_RUN_BOX` across at `x_f32`, lit in signal where the reader took the row's choice
EMBED_INLINE void run_box_draw(const RunCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Palette *const palette = pane->palette;
    const int side = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_RUN_BOX);
    const int lit = (args->row->flags & JOB_RUN_CHOSEN) != 0u;
    // the x is a pixel's place in the pane, inside an int
    EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = pane,
               .rect = (Rect){(int)args->x_f32, pane->rect.y + ((pane->rect.height - side) / 2), side, side},
               .radius = GUI_RUN_BOX_RADIUS, .color = lit ? palette->signal : palette->line,
               .inside = lit ? palette->signal : palette->editor_background);
}

// Draw the row as its type, from its texts and flags. The chosen job and the shown run sit on the idle selection's
// ground.
static void run_row_draw(const GuiPaneCfg *args)
{
    JobRunRow row;
    if (!EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = args->row, .row_out = &row))
    {
        return;
    }
    const Palette *const palette = args->palette;
    const int share = EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = args);
    // the rows are fewer than an int counts
    if (((row.flags & (JOB_RUN_CHOSEN | JOB_RUN_DISPLAYED)) != 0u) && (row.type != JOB_RUN_CHOICE) &&
        (EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->pointed != (int)args->row))
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = args->clip,
                   .color = FRAME_FADED(palette->selection_idle, share));
    }
    // a line that Select all holds sits on the selection's ground
    if ((row.flags & JOB_RUN_SELECTED) != 0u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = args->clip,
                   .color = FRAME_FADED(palette->selection, share));
    }
    const int x =
        EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = args->raster, .palette = palette, .frame = args->frame,
                   .table = args->table, .rect = args->rect, .clip = args->clip, .depth = row.depth);
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUN_GAP);
    float after = (float)x;
    switch (row.type)
    {
    case JOB_RUN_GROUP: {
        const int arrow = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_ARROW);
        EMBED_CALL(window_tree_rows.arrow, TreeRowsCfg, .raster = args->raster, .x = x,
                   .y = args->rect.y + ((args->rect.height - arrow) / 2), .side = arrow,
                   .open = (row.flags & JOB_RUN_OPEN) != 0u, .color = FRAME_FADED(palette->text_2, share),
                   .clip = args->clip);
        after = EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = (float)(x + arrow + gap), .text = row.text,
                           .length = row.text_length, .color = palette->text_2, .face = FACE_HEAD);
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after + (float)gap, .text = row.second,
                         .length = row.second_length, .color = palette->text_3, .face = FACE_HEAD);
        return;
    }
    case JOB_RUN_JOB: {
        const int dot = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUN_DOT);
        if ((row.flags & JOB_RUN_LIVE) != 0u)
        {
            EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = args,
                       .rect = (Rect){x, args->rect.y + ((args->rect.height - dot) / 2), dot, dot},
                       .radius = GUI_RUN_DOT / 2, .color = palette->signal, .inside = palette->signal);
        }
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = (float)(x + dot + gap), .text = row.text,
                         .length = row.text_length, .color = palette->text, .face = FACE_HEAD);
        return;
    }
    case JOB_RUN_ABOUT:
        after = EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after, .text = row.text,
                           .length = row.text_length, .color = palette->link, .face = FACE_HEAD);
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after + (float)gap, .text = row.second,
                         .length = row.second_length, .color = palette->text_3, .face = FACE_HEAD);
        return;
    case JOB_RUN_PARAM: {
        after = EMBED_CALL(
            run_text_draw, RunCtx, .pane = args, .x_f32 = after, .text = row.text, .length = row.text_length,
            .color = ((row.flags & JOB_RUN_REQUIRED) != 0u) ? palette->signal : palette->text_2, .face = FACE_HEAD);
        after = EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after + (float)gap, .text = row.second,
                           .length = row.second_length,
                           .color = ((row.flags & JOB_RUN_DEFAULTED) != 0u) ? palette->text_3 : palette->text,
                           .face = FACE_CODE);
        if (((row.flags & JOB_RUN_FOCUSED) != 0u) &&
            EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->keys)
        {
            // the caret after the value, at the row's middle half
            const int caret = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PANE_CARET);
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                          .one = (Rect){(int)(after + 0.5f), args->rect.y + (args->rect.height / 4),
                                                        caret, args->rect.height / 2},
                                          .other = args->clip),
                       .color = FRAME_FADED(palette->caret, share));
        }
        return;
    }
    case JOB_RUN_CHOICE: {
        EMBED_CALL(run_box_draw, RunCtx, .pane = args, .row = &row, .x_f32 = after);
        const int side = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_RUN_BOX);
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after + (float)(side + gap), .text = row.text,
                         .length = row.text_length, .color = palette->text_2, .face = FACE_HEAD);
        return;
    }
    case JOB_RUN_LINE:
        EMBED_CALL(run_line_draw, RunCtx, .pane = args, .x_f32 = after);
        return;
    default:
        (void)EMBED_CALL(run_text_draw, RunCtx, .pane = args, .x_f32 = after, .text = row.text,
                         .length = row.text_length,
                         .color = EMBED_CALL(run_state_color, RunCtx, .pane = args, .row = &row),
                         .face = (row.type == JOB_RUN_RUN) ? FACE_HEAD : FACE_CODE);
        return;
    }
}

// the pressed row passed to the CLI, and the pane takes the keys where the row does. A press opens no file
static int run_press(const GuiPaneCfg *args)
{
    const int keys = EMBED_CALL(job_runs_row.press, JobRunsRowCfg, .row_at = args->row);
    if (keys && (args->pane_number != 0u))
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 1);
    }
    return 0;
}

// the row's own menu, which the CLI builds: a job's rows, or a line's
static int run_menu(const GuiPaneCfg *args)
{
    return EMBED_CALL(job_runs_row.menu, JobRunsRowCfg, .row_at = args->row);
}

// text typed goes to the field that takes the keys
static int run_text(const GuiPaneCfg *args)
{
    EMBED_CALL(job_runs_field.type, JobRunsFieldCfg, .bytes = args->text, .length = args->length);
    return 1;
}

// Escape lets the keys go; every other key goes to the CLI by its name
static int run_key(const GuiPaneCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 0);
        return 1;
    }
    return EMBED_CALL(job_runs_field.key, JobRunsFieldCfg, .key_name = args->name);
}

// the jobs read anew of the tree as the pane shows
static void run_read(const GuiPaneCfg *args)
{
    if (args->event == GUI_PANE_DISPLAYED)
    {
        EMBED_CALL(job_runs_root.read, JobRunsRootCfg, .root = args->root, .catalog = EMBED_NULL);
    }
}

void gui_run_follow(const GuiPaneCfg *args)
{
    const Rect region = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = args->table, .frame = args->frame);
    const int top = EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = args->table, .frame = args->frame);
    const int height = EMBED_CALL(gui_pane.row_height, GuiPaneCfg, .table = args->table, .frame = args->frame);
    const int capacity = (height > 0) ? ((region.y + region.height - top) / height) : 0;
    if (capacity <= 0)
    {
        return;
    }
    // the capacity is positive, as checked above
    const unsigned int scroll_rows = EMBED_CALL(
        job_runs_scroll.follow, JobRunsScrollCfg,
        .scroll_top = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->scroll,
        .capacity = (unsigned int)capacity);
    EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = args->pane_number, .scroll_rows = scroll_rows);
}

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *run_row_text(const GuiPaneCfg *args)
{
    static JobRunRow s_named;
    if (!EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = args->row, .row_out = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = s_named.text_length;
    return s_named.text;
}

// Return the head action with the label `name`: the filter field, Start or Stop. Return 0 if there is none.
static unsigned int run_action_named(const GuiPaneCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "field", .cap = 16ULL}))
    {
        return GUI_RUN_FIELD;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = RUN_START, .cap = 16ULL}))
    {
        return GUI_RUN_START;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = RUN_STOP, .cap = 16ULL}))
    {
        return GUI_RUN_STOP;
    }
    return 0u;
}

static const GuiPaneTable s_pane_table = {
    .remote_dot = 1,
    .row_text = run_row_text,
    .action_named = run_action_named,
    .tool = "run",
    .foot = 1,
    .title = run_title,
    .rows = run_rows,
    .head = run_head,
    .head_draw = run_head_draw,
    .head_hit = run_head_hit,
    .action = run_action,
    .row_draw = run_row_draw,
    .press = run_press,
    .menu = run_menu,
    .text = run_text,
    .key = run_key,
    .read = run_read,
};

const GuiPaneTable *gui_run_pane_table(void)
{
    return &s_pane_table;
}
