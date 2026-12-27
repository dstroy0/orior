// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_cells_rows.c: an open notebook's rows. The row that each cell starts at settles as the cells change. A
// binary search over those starts, and over its cell's outputs' starts, finds a row. The rows from the top go into a
// frame with their texts, runs and sentences. The top moves by a wheel or to a place. Last, the sentences that the rows
// show, each written into a cell with its size
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "notebook_cells_internal.h"

// the max bytes of the sentence of a row, a count or a cut line
#define ROWS_SENTENCE 64u

// A run of rows of one text's consecutive lines, as the frame's take gathers it. It holds the cell and the output whose
// text it is, CLI_NOTEBOOK_NONE for the source. Then the first line and the last, and the first of its rows. Then
// whether its one row shows the text whole, and whether its lines read. Last, their bytes, and the last line the read
// reached
typedef struct
{
    unsigned int cell;
    unsigned int output;
    unsigned long long first;
    unsigned long long last;
    unsigned int row;
    int whole;
    int found;
    unsigned long long size;
    unsigned long long reached;
} RowsPart;

// the bytes of a part's lines and the last line they reach, measured off the lines the document gives
static void rows_part_measured(const EachTextLengthCfg *args)
{
    RowsPart *const part = (RowsPart *)args->context;
    unsigned long long breaks = 0ULL;
    unsigned long long at = 0ULL;
    const char *found = memor.chr(&(MemoriaCfg){.src = args->text, .val = '\n', .bytes = args->length});
    while (found != EMBED_NULL)
    {
        breaks += 1ULL;
        at = (unsigned long long)(found - args->text) + 1ULL;
        found = memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->length - at});
    }
    part->found = 1;
    part->size = args->length;
    part->reached = part->first + breaks;
}

typedef struct
{
    const CliNotebookModel *model_read;
    unsigned int at;
    unsigned int cell;
    unsigned int output;
    unsigned int which;
    CliNotebookRow *row;
    VerbaLinea *out;
    unsigned int first_run;
    unsigned int last_run;
    unsigned int edited;
    int gone;
    unsigned int count;
    const CliNotebookRow *rows_read;
    RowsPart *part;
    unsigned int *row_part;
} NotebookRowsCtx;

// the row the cell `cell` of the model starts at, the rows of the model for the cell past the last
EMBED_INLINE unsigned int first_row_of(const NotebookRowsCtx *args)
{
    return EMBED_CALL(cli_notebook_model_internal.first_row, CliNotebookModelCtx,
                      .model = (CliNotebookModel *)(embed_word)args->model_read, .cell = args->cell);
}

// the rows the source of the cell `cell` takes: one for a markdown cell out of the edit, else a row a line
EMBED_INLINE unsigned int source_rows(const NotebookRowsCtx *args)
{
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model_read->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(cell)});
    return ((cell.type == CLI_NOTEBOOK_MARKDOWN) && (args->model_read->focused != args->cell)) ? 1u : cell.lines;
}

void cli_notebook_model_rows_settled(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    // every cell's first row counted anew from the first and written into the cells' cell after the cells
    unsigned int row = 0u;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_FIRST_ROW_AT(model, 0u),
                                                                  .src = &row,
                                                                  .bytes = EMBED_SIZEOF(row)});
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        CliNotebookCell cell = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(at), .dst = &cell, .bytes = EMBED_SIZEOF(cell)});
        row += EMBED_CALL(source_rows, NotebookRowsCtx, .model_read = model, .cell = at) + cell.output_rows + 1u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = model->cells_cell,
                                .offset = CLI_NOTEBOOK_FIRST_ROW_AT(model, at + 1u),
                                .src = &row,
                                .bytes = EMBED_SIZEOF(row)});
    }
    const unsigned long long rows = row;
    const unsigned long long displayed = (model->displayed != 0u) ? model->displayed : 1ULL;
    const unsigned long long max = (rows > displayed) ? (rows - displayed) : 0ULL;
    model->top = (model->top < max) ? model->top : max;
}

// Whether the cell `other`, a cell of the model or a cell gone, changed, ran again or went since the cell `cell` last
// ran. It counts only where it ran before that run. It ran first at `first_run`, last at `last_run`, and changed at
// `edited`
EMBED_INLINE int is_on(const NotebookRowsCtx *args)
{
    CliNotebookCell one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model_read->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &one,
                                                                 .bytes = EMBED_SIZEOF(one)});
    const unsigned int ran = one.last_run;
    if ((args->first_run == 0u) || (args->first_run >= ran))
    {
        return 0;
    }
    return args->gone || (args->last_run > ran) || (args->edited > args->last_run);
}

void cli_notebook_model_stale_settled(const CliNotebookModelCtx *args)
{
    const CliNotebookModel *const model = args->model;
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        CliNotebookCell cell = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(at), .dst = &cell, .bytes = EMBED_SIZEOF(cell)});
        int stale = 0;
        for (unsigned int other = 0u;
             (cell.type == CLI_NOTEBOOK_CODE) && (cell.last_run != 0u) && !stale && (other < model->cells); other += 1u)
        {
            CliNotebookCell one = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                         .offset = CLI_NOTEBOOK_CELL_AT(other),
                                                                         .dst = &one,
                                                                         .bytes = EMBED_SIZEOF(one)});
            stale = (other != at) &&
                    EMBED_CALL(is_on, NotebookRowsCtx, .model_read = model, .cell = at, .first_run = one.first_run,
                               .last_run = one.last_run, .edited = one.edited, .gone = 0);
        }
        for (unsigned int gone = 0u;
             (cell.type == CLI_NOTEBOOK_CODE) && (cell.last_run != 0u) && !stale && (gone < model->gone_count);
             gone += 1u)
        {
            CliNotebookGone one;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->gone_cell,
                                                                         .offset = CLI_NOTEBOOK_GONE_AT(gone),
                                                                         .dst = &one,
                                                                         .bytes = EMBED_SIZEOF(CliNotebookGone)});
            stale = EMBED_CALL(is_on, NotebookRowsCtx, .model_read = model, .cell = at, .first_run = one.first_run,
                               .last_run = one.last_run, .edited = 0u, .gone = 1);
        }
        cell.stale = stale;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
    }
}

// the last of the `count` cells' first rows that is at max `at`: the place a row is under
EMBED_INLINE unsigned int place_under(const NotebookRowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = args->model_read, .cell = middle) <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// the output of the cell `cell` whose rows the row `at` among its outputs' rows is in: a binary search over the
// rows before each
EMBED_INLINE unsigned int output_under(const NotebookRowsCtx *args)
{
    const CliNotebookModel *const model = args->model_read;
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(cell)});
    unsigned int low = 0u;
    unsigned int high = cell.outputs;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliNotebookOutput one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(cell.output_first + middle),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.row <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return cell.output_first + low;
}

// the row `at` of the model into `row`: 1, or 0 past the last
EMBED_INLINE int row_read(const NotebookRowsCtx *args)
{
    const CliNotebookModel *const model = args->model_read;
    if ((model->cells == 0u) ||
        (args->at >= EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = model->cells)))
    {
        return 0;
    }
    const unsigned int place =
        EMBED_CALL(place_under, NotebookRowsCtx, .model_read = model, .count = model->cells, .at = args->at);
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(place), .dst = &cell, .bytes = EMBED_SIZEOF(cell)});
    const unsigned int first = EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = place);
    const unsigned int inner = args->at - first;
    const unsigned int sources = EMBED_CALL(source_rows, NotebookRowsCtx, .model_read = model, .cell = place);
    const unsigned int last =
        EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = place + 1u) - first - 1u;
    CliNotebookRow *const row = args->row;
    *row = (CliNotebookRow){CLI_NOTEBOOK_ROW_ADD, place, 0ULL, CLI_NOTEBOOK_NONE, 0u};
    row->flags = ((inner == 0u) ? CLI_NOTEBOOK_FLAG_FIRST : 0u) | ((inner == last) ? CLI_NOTEBOOK_FLAG_LAST : 0u) |
                 ((model->focused == place) ? CLI_NOTEBOOK_FLAG_FOCUSED : 0u) |
                 (cell.running ? CLI_NOTEBOOK_FLAG_RUNNING : 0u) | (cell.failed ? CLI_NOTEBOOK_FLAG_FAILED : 0u) |
                 (cell.stale ? CLI_NOTEBOOK_FLAG_STALE : 0u) |
                 ((cell.type == CLI_NOTEBOOK_MARKDOWN) ? CLI_NOTEBOOK_FLAG_MARKDOWN : 0u);
    if (inner < sources)
    {
        const int positioned_whole = (cell.type == CLI_NOTEBOOK_MARKDOWN) && (model->focused != place);
        row->type = positioned_whole ? CLI_NOTEBOOK_ROW_MARKDOWN : CLI_NOTEBOOK_ROW_SOURCE;
        row->line = inner;
        return 1;
    }
    if (inner >= (sources + cell.output_rows))
    {
        return 1;
    }
    const unsigned int within = inner - sources;
    const unsigned int place_output =
        EMBED_CALL(output_under, NotebookRowsCtx, .model_read = model, .cell = place, .at = within);
    CliNotebookOutput output = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                 .offset = CLI_NOTEBOOK_OUTPUT_AT(place_output),
                                                                 .dst = &output,
                                                                 .bytes = EMBED_SIZEOF(output)});
    const unsigned int at = within - output.row;
    row->output = place_output;
    row->flags |= (output.stderr_stream ? CLI_NOTEBOOK_FLAG_STDERR : 0u);
    row->type = CLI_NOTEBOOK_ROW_OUTPUT;
    if ((output.rows == output.lines) || (at < CLI_NOTEBOOK_CUT_LINES))
    {
        row->line = at;
        return 1;
    }
    row->type = (at == CLI_NOTEBOOK_CUT_LINES) ? CLI_NOTEBOOK_ROW_CUT : CLI_NOTEBOOK_ROW_OUTPUT;
    row->line = (at == CLI_NOTEBOOK_CUT_LINES) ? CLI_NOTEBOOK_CUT_LINES : (output.lines - (output.rows - at));
    return 1;
}

unsigned int cli_notebook_model_rows(const CliNotebookCellsRowCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    return ((model != EMBED_NULL) && (model->cells != 0u))
               ? EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = model->cells)
               : 0u;
}

int cli_notebook_model_row(const CliNotebookCellsRowCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    return (model != EMBED_NULL) &&
           EMBED_CALL(row_read, NotebookRowsCtx, .model_read = model, .at = args->at, .row = args->row);
}

int cli_notebook_model_block(const CliNotebookCellsRowCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->at >= model->cells))
    {
        return 0;
    }
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->at),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(cell)});
    const unsigned int first = EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = args->at);
    *args->block = (CliNotebookBlock){
        first,       EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = args->at + 1u) - first,
        cell.type,   cell.stale,
        cell.failed, cell.running};
    return 1;
}

int cli_notebook_model_text_key(const CliNotebookCellsRowCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->at >= model->cells) ||
        ((args->output != CLI_NOTEBOOK_NONE) && (args->output >= model->outputs)))
    {
        return 0;
    }
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->at,
               .output = args->output, .out = args->key_out);
    return 1;
}

// the sentence `which` of the cell `cell` and its output `output` written into `out`
EMBED_INLINE void sentence_written(const NotebookRowsCtx *args)
{
    const CliNotebookModel *const model = args->model_read;
    VerbaLinea *const out = args->out;
    const int has_cell = args->cell < model->cells;
    CliNotebookCell cell_read = {0};
    if (has_cell)
    {
        cell_read = (CliNotebookCell){0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                     .dst = &cell_read,
                                                                     .bytes = EMBED_SIZEOF(cell_read)});
    }
    const CliNotebookCell *const cell = has_cell ? &cell_read : EMBED_NULL;
    const int has_output = (args->output < model->outputs);
    CliNotebookOutput one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                 .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                                                 .dst = &one,
                                                                 .bytes = EMBED_SIZEOF(one)});
    const unsigned int lines = has_output ? one.lines : 0u;
    switch (args->which)
    {
    case CLI_NOTEBOOK_TEXT_COUNT: {
        if ((cell == EMBED_NULL) || (cell->type != CLI_NOTEBOOK_CODE))
        {
            break;
        }
        mmgr_line_ch(out, '[');
        if (cell->running)
        {
            mmgr_line_ch(out, '*');
        }
        else if (cell->count != CLI_NOTEBOOK_NONE)
        {
            mmgr_line_decimal(out, cell->count, 1u);
        }
        else
        {
            mmgr_line_ch(out, ' ');
        }
        mmgr_line_ch(out, ']');
        break;
    }
    case CLI_NOTEBOOK_TEXT_STATE: {
        static const char *const s_states[] = {"notebook-cells-rows.no-kernel", "notebook-cells-rows.kernel-starting",
                                               "notebook-cells-rows.kernel-idle", "notebook-cells-rows.kernel-busy"};
        if (((model->kernel == EMBED_NULL) && (model->starting == EMBED_NULL)) ||
            (model->state == CLI_NOTEBOOK_KERNEL_NONE))
        {
            mmgr_line_put(out, command_line_message(s_states[CLI_NOTEBOOK_KERNEL_NONE]));
            break;
        }
        const char *const recorded = (model->kernel_display[0] != '\0') ? model->kernel_display : model->kernel_name;
        command_line_message_put(
            &(MessageCfg){.id = s_states[model->state],
                          .out = out,
                          .names = (const char *const[]){"kernel"},
                          .values = (const char *const[]){(model->starting != EMBED_NULL) ? model->starting : recorded},
                          .count = 1u});
        break;
    }
    case CLI_NOTEBOOK_TEXT_STALE: {
        if ((cell == EMBED_NULL) || !cell->stale)
        {
            break;
        }
        // the cells that this cell depends on, joined by commas, then put into the sentence
        char cells[CLI_NOTEBOOK_SENTENCE];
        VerbaLinea cells_line = {cells, EMBED_SIZEOF(cells), 0ULL};
        int listed = 0;
        for (unsigned int other = 0u; other < model->cells; other += 1u)
        {
            CliNotebookCell other_cell = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                         .offset = CLI_NOTEBOOK_CELL_AT(other),
                                                                         .dst = &other_cell,
                                                                         .bytes = EMBED_SIZEOF(other_cell)});
            if ((other == args->cell) || !EMBED_CALL(is_on, NotebookRowsCtx, .model_read = model, .cell = args->cell,
                                                     .first_run = other_cell.first_run, .last_run = other_cell.last_run,
                                                     .edited = other_cell.edited, .gone = 0))
            {
                continue;
            }
            mmgr_line_put(&cells_line, listed ? ", " : "");
            command_line_message_put(&(MessageCfg){.id = "notebook-cells-rows.cell-number",
                                                   .out = &cells_line,
                                                   .number_names = (const char *const[]){"number"},
                                                   .numbers = (const unsigned long long[]){other + 1ULL},
                                                   .number_count = 1u});
            listed = 1;
        }
        for (unsigned int gone = 0u; gone < model->gone_count; gone += 1u)
        {
            CliNotebookGone gone_cell;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = ((CliNotebookModel *)(embed_word)model)->gone_cell,
                                    .offset = CLI_NOTEBOOK_GONE_AT(gone),
                                    .dst = &gone_cell,
                                    .bytes = EMBED_SIZEOF(CliNotebookGone)});
            if (EMBED_CALL(is_on, NotebookRowsCtx, .model_read = model, .cell = args->cell,
                           .first_run = gone_cell.first_run, .last_run = gone_cell.last_run, .edited = 0u, .gone = 1))
            {
                mmgr_line_put(&cells_line, listed ? ", " : "");
                mmgr_line_put(&cells_line, command_line_message("notebook-cells-rows.cell-deleted"));
                listed = 1;
            }
        }
        (void)mmgr_line_finish(&cells_line);
        command_line_message_put(&(MessageCfg){.id = "notebook-cells-rows.out-of-date",
                                               .out = out,
                                               .names = (const char *const[]){"cells"},
                                               .values = (const char *const[]){cells},
                                               .count = 1u});
        break;
    }
    case CLI_NOTEBOOK_TEXT_CUT: {
        if (lines <= (2u * CLI_NOTEBOOK_CUT_LINES))
        {
            break;
        }
        command_line_message_put(
            &(MessageCfg){.id = "notebook-cells-rows.lines-hidden",
                          .out = out,
                          .number_names = (const char *const[]){"lines"},
                          .numbers = (const unsigned long long[]){lines - (2u * CLI_NOTEBOOK_CUT_LINES)},
                          .number_count = 1u});
        break;
    }
    case CLI_NOTEBOOK_TEXT_MORE: {
        if (lines <= (2u * CLI_NOTEBOOK_CUT_LINES))
        {
            break;
        }
        command_line_message_put(&(MessageCfg){.id = "notebook-cells-rows.show-all-lines",
                                               .out = out,
                                               .number_names = (const char *const[]){"lines"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(lines)},
                                               .number_count = 1u});
        break;
    }
    case CLI_NOTEBOOK_TEXT_PLACEHOLDER: {
        mmgr_line_put(out, command_line_message("notebook-cells-rows.markdown-placeholder"));
        break;
    }
    default: {
        break;
    }
    }
}

const char *cli_notebook_model_text(const CliNotebookCellsTextCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    *args->length_out = 0ULL;
    if (model == EMBED_NULL)
    {
        return "";
    }
    // the sentence written into the model's own bytes, cut to them
    VerbaLinea line = {model->sentence, EMBED_SIZEOF(model->sentence), 0ULL};
    EMBED_CALL(sentence_written, NotebookRowsCtx, .model_read = model, .which = args->which, .cell = args->cell,
               .output = args->output, .out = &line);
    model->sentence_length = mmgr_line_ok(&line) ? line.at : EMBED_SIZEOF(model->sentence) - 1ULL;
    model->sentence[model->sentence_length] = '\0';
    *args->length_out = model->sentence_length;
    return model->sentence;
}

void cli_notebook_model_scroll(const CliNotebookCellsScrollCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->cells == 0u))
    {
        return;
    }
    const long long moved = (long long)model->top + (long long)args->rows;
    // a top moved above the first row is at it, and every row count is far below the signed 64-bit range
    model->top = (moved > 0LL) ? (unsigned long long)moved : 0ULL;
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = model->cells);
}

void cli_notebook_model_to(const CliNotebookCellsScrollCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->cells == 0u))
    {
        return;
    }
    const unsigned long long rows =
        EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = model->cells);
    const unsigned long long permille = (args->permille < 1000u) ? args->permille : 1000ULL;
    const unsigned long long center = (rows * permille) / 1000ULL;
    const unsigned long long half = model->displayed / 2ULL;
    model->top = (center > half) ? (center - half) : 0ULL;
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = model->cells);
}

// The parts the rows gather into. Rows of consecutive lines of one text are one part, and a markdown row is a part of
// its own with its text whole. Returns their count, and the part of each row goes into `row_part`
EMBED_INLINE unsigned int parts_gathered(const NotebookRowsCtx *args)
{
    const CliNotebookModel *const model = args->model_read;
    const CliNotebookRow *const row = args->rows_read;
    RowsPart *const part = args->part;
    unsigned int *const row_part = args->row_part;
    unsigned int parts = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        row_part[at] = CLI_NOTEBOOK_NONE;
        const int sourced = (row[at].type == CLI_NOTEBOOK_ROW_SOURCE) || (row[at].type == CLI_NOTEBOOK_ROW_MARKDOWN);
        if (!sourced && (row[at].type != CLI_NOTEBOOK_ROW_OUTPUT))
        {
            continue;
        }
        const unsigned int output = sourced ? CLI_NOTEBOOK_NONE : row[at].output;
        const int whole = row[at].type == CLI_NOTEBOOK_ROW_MARKDOWN;
        RowsPart *const before = (parts != 0u) ? &part[parts - 1u] : EMBED_NULL;
        if ((before != EMBED_NULL) && !whole && !before->whole && (before->cell == row[at].cell) &&
            (before->output == output) && (before->last + 1ULL == row[at].line))
        {
            before->last = row[at].line;
            row_part[at] = parts - 1u;
            continue;
        }
        CliNotebookCell one = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(row[at].cell),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(one)});
        const unsigned long long last = whole ? (one.lines - 1ULL) : row[at].line;
        part[parts] = (RowsPart){row[at].cell, output, row[at].line, last, at, whole, 0, 0ULL, 0ULL};
        row_part[at] = parts;
        parts += 1u;
    }
    return parts;
}

int cli_notebook_model_frame_alloc(const CliNotebookCellsFrameCfg *args)
{
    *args->frame_out = EMBED_NULL;
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        return 0;
    }
    model->displayed = args->count;
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = model->cells);
    const unsigned int total =
        (model->cells != 0u) ? EMBED_CALL(first_row_of, NotebookRowsCtx, .model_read = model, .cell = model->cells)
                             : 0u;
    // the top is below the rows, which an unsigned int counts
    const unsigned int top = (unsigned int)model->top;
    const unsigned int count = ((total - top) < args->count) ? (total - top) : args->count;
    // the rows, the parts they gather into and the part of each, for this take alone
    const unsigned long long scratch_bytes =
        ((unsigned long long)count *
         (EMBED_SIZEOF(CliNotebookRow) + EMBED_SIZEOF(RowsPart) + EMBED_SIZEOF(unsigned int))) +
        1ULL;
    unsigned char *const scratch = g_platform_guard->temporary_buf_alloc(scratch_bytes, g_notebook_open_owner);
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    CliNotebookRow *const row = (CliNotebookRow *)(void *)scratch;
    RowsPart *const part = (RowsPart *)(void *)(scratch + ((unsigned long long)count * EMBED_SIZEOF(CliNotebookRow)));
    unsigned int *const row_part =
        (unsigned int *)(void *)(scratch +
                                 ((unsigned long long)count * (EMBED_SIZEOF(CliNotebookRow) + EMBED_SIZEOF(RowsPart))));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)EMBED_CALL(row_read, NotebookRowsCtx, .model_read = model, .at = top + at, .row = &row[at]);
    }
    const unsigned int parts = EMBED_CALL(parts_gathered, NotebookRowsCtx, .model_read = model, .rows_read = row,
                                          .count = count, .part = part, .row_part = row_part);
    // each part's lines measured, and the bytes the rows' sentences take
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = part[at].cell,
                   .output = part[at].output, .out = key);
        (void)EMBED_CALL(document_key.lines_each, DocumentKeyCfg, .key = key, .first = part[at].first,
                         .last = part[at].last, .each = rows_part_measured, .context = &part[at]);
        bytes += part[at].found ? part[at].size : 0ULL;
    }
    bytes += (unsigned long long)count * ROWS_SENTENCE;
    const unsigned long long head =
        EMBED_SIZEOF(CliNotebookFrame) + ((unsigned long long)count * EMBED_SIZEOF(CliNotebookFrameRow));
    // the frame is the caller's for one call, released as the caller ends with it
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(head + bytes + 1ULL, g_notebook_open_owner);
    CliNotebookFrame *const frame = (CliNotebookFrame *)(void *)cell;
    if (frame != EMBED_NULL)
    {
        *frame = (CliNotebookFrame){model->top,
                                    count,
                                    total,
                                    model->focused,
                                    (CliNotebookFrameRow *)(void *)(cell + EMBED_SIZEOF(CliNotebookFrame)),
                                    (char *)(cell + head),
                                    0ULL};
    }
    VerbaLinea positioned = {(frame != EMBED_NULL) ? frame->bytes : EMBED_NULL, bytes + 1ULL, 0ULL};
    // each row's text, the next line of its part's lines, or its part's lines whole, read into the frame, and its
    // sentence
    for (unsigned int at = 0u; (frame != EMBED_NULL) && (at < count); at += 1u)
    {
        CliNotebookFrameRow *const framed = &frame->row[at];
        *framed = (CliNotebookFrameRow){row[at], positioned.at, 0ULL, 0ULL, 0ULL, row_part[at], 0u};
        const RowsPart *const one = (row_part[at] != CLI_NOTEBOOK_NONE) ? &part[row_part[at]] : EMBED_NULL;
        if ((one != EMBED_NULL) && one->found)
        {
            const unsigned long long line = one->first + (unsigned long long)(at - one->row);
            char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
            EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = one->cell,
                       .output = one->output, .out = key);
            const unsigned long long before = positioned.at;
            if (one->whole || (line <= one->reached))
            {
                (void)EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = key,
                                 .first = one->whole ? one->first : line, .last = one->whole ? one->reached : line,
                                 .out = &positioned);
            }
            framed->length = positioned.at - before;
            framed->part_line = at - one->row;
        }
        framed->label = positioned.at;
        const unsigned int which =
            (row[at].type == CLI_NOTEBOOK_ROW_CUT)                                      ? CLI_NOTEBOOK_TEXT_CUT
            : ((row[at].type == CLI_NOTEBOOK_ROW_SOURCE) && (row[at].line == 0ULL))     ? CLI_NOTEBOOK_TEXT_COUNT
            : ((row[at].type == CLI_NOTEBOOK_ROW_MARKDOWN) && (framed->length == 0ULL)) ? CLI_NOTEBOOK_TEXT_PLACEHOLDER
                                                                                        : CLI_NOTEBOOK_NONE;
        EMBED_CALL(sentence_written, NotebookRowsCtx, .model_read = model, .which = which, .cell = row[at].cell,
                   .output = row[at].output, .out = &positioned);
        framed->label_length = positioned.at - framed->label;
    }
    g_platform_guard->buf_release(scratch, g_notebook_open_owner);
    if (frame == EMBED_NULL)
    {
        return 0;
    }
    if (model->focused != CLI_NOTEBOOK_NONE)
    {
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = model->focused,
                   .output = CLI_NOTEBOOK_NONE, .out = key);
        frame->view_bytes = view_frame_build(&(ViewAtCfg){.key = key});
    }
    *args->frame_out = frame;
    return 1;
}

void cli_notebook_model_frame_release(const CliNotebookCellsFrameCfg *args)
{
    CliNotebookFrame *const frame = *args->frame_out;
    if (frame == EMBED_NULL)
    {
        return;
    }
    g_platform_guard->buf_release(frame, g_notebook_open_owner);
    *args->frame_out = EMBED_NULL;
}
