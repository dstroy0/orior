// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_edit.c: an open notebook's cells edited. That is the cell that has the keys and its view, and the notebook's
// keys. Also the cells laid out anew as the reader adds or deletes one, and their outputs moved with them as the reader
// moves one. Last, a cell's menu
#include "notebook_edit.h"

#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "notebook_cells_internal.h"
#include "notebook_kernel.h"

typedef struct
{
    CliNotebookModel *model;
    unsigned int cell;
    unsigned int other;
    unsigned int place;
    unsigned long long rows;
} NotebookEditCtx;

// the view of the cell `cell` sized to `rows` rows
EMBED_INLINE void view_sized(const NotebookEditCtx *args)
{
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = args->model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    // a cell's lines are far below the 32-bit place no count reaches
    const ViewInput sized = {.type = VIEW_SIZE, .rows = (unsigned int)args->rows, .columns = CLI_NOTEBOOK_EDIT_COLUMNS};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
}

// the model's cells marked changed: the cell `cell` edited at the next clock where it is one, the out of date marks
// settled
EMBED_INLINE void edited(const NotebookEditCtx *args)
{
    CliNotebookModel *const model = args->model;
    model->dirty = 1;
    if (args->cell < model->cells)
    {
        model->clock += 1u;
        CliNotebookCell cell;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                     .dst = &cell,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        cell.edited = model->clock;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
    }
    EMBED_CALL(cli_notebook_model_internal.stale_settled, CliNotebookModelCtx, .model = model);
}

int cli_notebook_cell_focus(const CliNotebookEditFocusCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->cell >= model->cells))
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-edit.no-such-cell-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = args->err_msg);
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    if (!EMBED_CALL(view_table.open, ViewCfg, .key = key, .path = ""))
    {
        mmgr_line_put(args->err_msg, command_line_message("notebook-edit.no-view-can-open"));
        return 0;
    }
    model->focused = args->cell;
    CliNotebookCell one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &one,
                                                                 .bytes = EMBED_SIZEOF(one)});
    EMBED_CALL(view_sized, NotebookEditCtx, .model = model, .cell = args->cell, .rows = one.lines + 1ULL);
    const ViewInput placed = {.type = VIEW_POSITION, .row = args->line, .column = args->column};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = args->err_msg);
    (void)EMBED_CALL(view_table.changed_clear, ViewCfg, .key = key);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    return 1;
}

void cli_notebook_cell_blur(const CliNotebookEditFocusCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->focused == CLI_NOTEBOOK_NONE))
    {
        return;
    }
    const unsigned int cell = model->focused;
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    EMBED_CALL(view_table.close, ViewCfg, .key = key);
    model->focused = CLI_NOTEBOOK_NONE;
    EMBED_CALL(cli_notebook_model_internal.lines_read, CliNotebookModelCtx, .model = model, .cell = cell);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = cell);
}

int cli_notebook_cell_input(const CliNotebookEditFocusCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->focused == CLI_NOTEBOOK_NONE))
    {
        return 0;
    }
    const unsigned int cell = model->focused;
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = args->input, .err_msg = args->err_msg);
    if (!EMBED_CALL(view_table.changed_clear, ViewCfg, .key = key))
    {
        return 1;
    }
    CliNotebookCell one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(cell), .dst = &one, .bytes = EMBED_SIZEOF(one)});
    const unsigned int was = one.lines;
    EMBED_CALL(cli_notebook_model_internal.lines_read, CliNotebookModelCtx, .model = model, .cell = cell);
    CliNotebookCell after = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(cell), .dst = &after, .bytes = EMBED_SIZEOF(after)});
    const unsigned int lines = after.lines;
    if (lines != was)
    {
        EMBED_CALL(view_sized, NotebookEditCtx, .model = model, .cell = cell, .rows = lines + 1ULL);
        EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = cell);
    }
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = cell);
    return 1;
}

int cli_notebook_cell_key(const CliNotebookEditKeyCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->focused == CLI_NOTEBOOK_NONE))
    {
        return 0;
    }
    const unsigned int cell = model->focused;
    const int next = cellul.eq(&(CatenaFinitaCfg){.src = args->pressed, .other = "Shift+Enter", .cap = 32ULL});
    const int stay = cellul.eq(&(CatenaFinitaCfg){.src = args->pressed, .other = "Ctrl+Enter", .cap = 32ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->pressed, .other = "Meta+Enter", .cap = 32ULL});
    const int escape = cellul.eq(&(CatenaFinitaCfg){.src = args->pressed, .other = "Escape", .cap = 32ULL});
    if (!next && !stay && !escape)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (escape)
    {
        EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = &err_msg);
        return 1;
    }
    (void)EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = args->key, .cell = cell,
                     .err_msg = &err_msg);
    if (next && ((cell + 1u) < model->cells))
    {
        err_msg.at = 0ULL;
        (void)EMBED_CALL(cli_notebook_edit_focus.focus, CliNotebookEditFocusCfg, .key = args->key, .cell = cell + 1u,
                         .line = 0ULL, .column = 0ULL, .err_msg = &err_msg);
    }
    else if (next)
    {
        EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = &err_msg);
    }
    return 1;
}

// the place `place` of a cell, moved after the call put the cell `cell` in, `other` 1, or took it out, `other` 0. A
// place at or past it moves one on or one back. The place of the cell taken out is none
EMBED_INLINE unsigned int place_moved(const NotebookEditCtx *args)
{
    const unsigned int place = args->place;
    if ((place == CLI_NOTEBOOK_NONE) || (place < args->cell))
    {
        return place;
    }
    if (args->other == 1u)
    {
        return place + 1u;
    }
    return (place == args->cell) ? CLI_NOTEBOOK_NONE : (place - 1u);
}

int cli_notebook_cell_add(const CliNotebookEditCellCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = &err_msg);
    const unsigned int place = (args->cell < model->cells) ? (args->cell + 1u) : model->cells;
    if (!EMBED_CALL(cli_notebook_model_internal.cells_positioned, CliNotebookModelCtx, .model = model,
                    .count = model->cells + 1u, .cell = place))
    {
        return 0;
    }
    CliNotebookCell cell = {0};
    cell.serial = model->next_serial;
    model->next_serial += 1u;
    cell.type = (args->type == CLI_NOTEBOOK_MARKDOWN) ? CLI_NOTEBOOK_MARKDOWN : CLI_NOTEBOOK_CODE;
    cell.origin = JSON_NONE;
    cell.count = CLI_NOTEBOOK_NONE;
    cell.lines = 1u;
    CliNotebookCell one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(place + 1u),
                                                                 .dst = &one,
                                                                 .bytes = EMBED_SIZEOF(one)});
    cell.output_first = ((place + 1u) < model->cells) ? one.output_first : model->outputs;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(place),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    model->menu_cell = EMBED_CALL(place_moved, NotebookEditCtx, .cell = place, .other = 1u, .place = model->menu_cell);
    (void)EMBED_CALL(cli_notebook_model_internal.source_stored, CliNotebookModelCtx, .model = model, .cell = place,
                     .text = "", .size = 0ULL);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = place);
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = CLI_NOTEBOOK_NONE);
    return EMBED_CALL(cli_notebook_edit_focus.focus, CliNotebookEditFocusCfg, .key = args->key, .cell = place,
                      .line = 0ULL, .column = 0ULL, .err_msg = &err_msg);
}

// The cell a retype turns: the model and the cell's number
typedef struct
{
    CliNotebookModel *model;
    unsigned int cell;
} EditRetyped;

// the cell turned from code to markdown or back, its outputs let go, and its source stored again from the text the
// document gives
static void edit_retyped(const EachTextLengthCfg *args)
{
    const EditRetyped *const retyped = (const EditRetyped *)args->context;
    CliNotebookModel *const model = retyped->model;
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(retyped->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(cell)});
    cell.type = (cell.type == CLI_NOTEBOOK_CODE) ? CLI_NOTEBOOK_MARKDOWN : CLI_NOTEBOOK_CODE;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(retyped->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model,
               .cell = retyped->cell);
    (void)EMBED_CALL(cli_notebook_model_internal.source_stored, CliNotebookModelCtx, .model = model,
                     .cell = retyped->cell, .text = args->text, .size = args->length);
}

int cli_notebook_cell_retype(const CliNotebookEditCellCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->cell >= model->cells))
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int focused = model->focused == args->cell;
    EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = &err_msg);
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    EditRetyped retyped = {model, args->cell};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = edit_retyped, .context = &retyped))
    {
        return 0;
    }
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = args->cell);
    if (focused)
    {
        (void)EMBED_CALL(cli_notebook_edit_focus.focus, CliNotebookEditFocusCfg, .key = args->key, .cell = args->cell,
                         .line = 0ULL, .column = 0ULL, .err_msg = &err_msg);
    }
    return 1;
}

int cli_notebook_cell_move(const CliNotebookEditCellCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    const long long target = (long long)args->cell + (long long)((args->by < 0) ? -1 : 1);
    if ((model == EMBED_NULL) || (args->cell >= model->cells) || (target < 0LL) || (target >= (long long)model->cells))
    {
        return 0;
    }
    // the target is among the cells, which an unsigned int counts
    const unsigned int other = (unsigned int)target;
    const unsigned int upper = (other < args->cell) ? other : args->cell;
    const unsigned int lower = upper + 1u;
    // the two cells' outputs swapped with them, the outputs in the order of their cells. That goes through a cell of
    // this call, read out of the outputs and written back swapped
    CliNotebookCell up_cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(upper),
                                                                 .dst = &up_cell,
                                                                 .bytes = EMBED_SIZEOF(up_cell)});
    CliNotebookCell down_cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(lower),
                                                                 .dst = &down_cell,
                                                                 .bytes = EMBED_SIZEOF(down_cell)});
    CliNotebookCell *const up = &up_cell;
    CliNotebookCell *const down = &down_cell;
    const unsigned int count = up->outputs + down->outputs;
    CliNotebookOutput *const swapped =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(CLI_NOTEBOOK_OUTPUT_AT(count), g_notebook_open_owner)
                      : EMBED_NULL;
    if ((count != 0u) && (swapped == EMBED_NULL))
    {
        return 0;
    }
    if (down->outputs != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(down->output_first),
                                .dst = swapped,
                                .bytes = CLI_NOTEBOOK_OUTPUT_AT(down->outputs)});
    }
    if (up->outputs != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                     .offset = CLI_NOTEBOOK_OUTPUT_AT(up->output_first),
                                                                     .dst = &swapped[down->outputs],
                                                                     .bytes = CLI_NOTEBOOK_OUTPUT_AT(up->outputs)});
    }
    if (count != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(up->output_first),
                                .src = swapped,
                                .bytes = CLI_NOTEBOOK_OUTPUT_AT(count)});
    }
    g_platform_guard->buf_release(swapped, g_notebook_open_owner);
    const unsigned int first = up->output_first;
    const CliNotebookCell upper_cell = *up;
    *up = *down;
    *down = upper_cell;
    up->output_first = first;
    down->output_first = first + up->outputs;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(upper),
                                                                  .src = up,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(lower),
                                                                  .src = down,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    model->focused = (model->focused == upper) ? lower : ((model->focused == lower) ? upper : model->focused);
    model->menu_cell = (model->menu_cell == upper) ? lower : ((model->menu_cell == lower) ? upper : model->menu_cell);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = upper);
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = CLI_NOTEBOOK_NONE);
    return 1;
}

int cli_notebook_cell_outputs_clear(const CliNotebookEditCellCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->cell >= model->cells))
    {
        return 0;
    }
    EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model, .cell = args->cell);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = CLI_NOTEBOOK_NONE);
    return 1;
}

int cli_notebook_cell_remove(const CliNotebookEditCellCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->cell >= model->cells))
    {
        return 0;
    }
    CliNotebookCell cell = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(cell)});
    // a cell that ran joins the gone cells. The call reads the gone cells into a cell of this call one longer, with the
    // cell's runs after them. It writes them once into a movable cell in place of theirs
    const unsigned long long gone_bytes = CLI_NOTEBOOK_GONE_AT(model->gone_count + 1u);
    CliNotebookGone *const gone =
        (cell.first_run != 0u) ? g_platform_guard->temporary_buf_alloc(gone_bytes, g_notebook_open_owner) : EMBED_NULL;
    const CarcerMovableEntry *const gone_cell =
        (gone != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(gone_bytes, g_notebook_open_owner) : EMBED_NULL;
    if ((cell.first_run != 0u) && (gone_cell == EMBED_NULL))
    {
        g_platform_guard->buf_release(gone, g_notebook_open_owner);
        return 0;
    }
    if (model->focused == args->cell)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key, .err_msg = &err_msg);
    }
    if (gone != EMBED_NULL)
    {
        if (model->gone_count != 0u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = model->gone_cell,
                                    .offset = 0ULL,
                                    .dst = gone,
                                    .bytes = CLI_NOTEBOOK_GONE_AT(model->gone_count)});
        }
        gone[model->gone_count] = (CliNotebookGone){cell.first_run, cell.last_run};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = gone_cell, .offset = 0ULL, .src = gone, .bytes = gone_bytes});
        if (model->gone_cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(model->gone_cell, g_notebook_open_owner);
        }
        model->gone_cell = gone_cell;
        model->gone_count += 1u;
        g_platform_guard->buf_release(gone, g_notebook_open_owner);
    }
    EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model, .cell = args->cell);
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
    if (!EMBED_CALL(cli_notebook_model_internal.cells_positioned, CliNotebookModelCtx, .model = model,
                    .count = model->cells - 1u, .cell = args->cell))
    {
        return 0;
    }
    model->focused = EMBED_CALL(place_moved, NotebookEditCtx, .cell = args->cell, .other = 0u, .place = model->focused);
    model->menu_cell =
        EMBED_CALL(place_moved, NotebookEditCtx, .cell = args->cell, .other = 0u, .place = model->menu_cell);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    EMBED_CALL(edited, NotebookEditCtx, .model = model, .cell = CLI_NOTEBOOK_NONE);
    return 1;
}

int cli_notebook_cell_menu(const CliNotebookEditMenuCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (args->cell >= model->cells))
    {
        return 0;
    }
    model->menu_cell = args->cell;
    CliNotebookCell one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &one,
                                                                 .bytes = EMBED_SIZEOF(one)});
    const int code = one.type == CLI_NOTEBOOK_CODE;
    // the rows run with the notebook's key, which is in its model while the menu is open
    menus_own_begin();
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.tab.notebook-run"), "notebook-run",
                                                         "Shift+Enter", model->key, "", "", 0, 0, 0, 0, 0u}});
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.tab.notebook-debug"), "notebook-debug", "",
                                               model->key, "never", "", 0, 0, 0, 0, 0u}});
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){code ? command_line_message("own-menu.change-to-markdown")
                                                              : command_line_message("own-menu.change-to-code"),
                                                         "notebook-retype", "", model->key, "", "", 0, 0, 0, 0, 0u}});
    menus_own_line();
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.tab.notebook-up"), "notebook-up", "",
                                               model->key, (args->cell == 0u) ? "never" : "", "", 0, 0, 0, 0, 0u}});
    menus_own_row(&(MenusCfg){
        .item = &(CommandLineItem){command_line_message("menu.tab.notebook-down"), "notebook-down", "", model->key,
                                   ((args->cell + 1u) >= model->cells) ? "never" : "", "", 0, 0, 0, 0, 0u}});
    menus_own_line();
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.tab.notebook-clear"), "notebook-clear", "",
                                               model->key, code ? "" : "never", "", 0, 0, 0, 0, 0u}});
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.tab.notebook-delete"),
                                                         "notebook-delete", "", model->key, "", "", 0, 0, 0, 0, 0u}});
    return 1;
}

// the commands of a cell, each a row of commands.json, at the place that cli_notebook_cell_command's switch takes
static const char *const s_cell_commands[] = {"notebook-run",   "notebook-retype",  "notebook-up",
                                              "notebook-down",  "notebook-clear",   "notebook-delete",
                                              "notebook-debug", "notebook-show-all"};
#define NOTEBOOK_CELL_COMMANDS (EMBED_SIZEOF(s_cell_commands) / EMBED_SIZEOF(s_cell_commands[0]))

// the place of the command `word` in s_cell_commands, or CLI_NOTEBOOK_NONE where it is none of them
EMBED_INLINE unsigned int cell_command_at(const char *word)
{
    unsigned int named_at = CLI_NOTEBOOK_NONE;
    for (unsigned int at = 0u; at < NOTEBOOK_CELL_COMMANDS; at += 1u)
    {
        named_at =
            cellul.eq(&(CatenaFinitaCfg){.src = word, .other = s_cell_commands[at], .cap = 32ULL}) ? at : named_at;
    }
    return named_at;
}

int cli_notebook_cell_named(const CliNotebookEditMenuCfg *args)
{
    return cell_command_at(args->menu_word) != CLI_NOTEBOOK_NONE;
}

int cli_notebook_cell_command(const CliNotebookEditMenuCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int cell = (args->cell != CLI_NOTEBOOK_NONE) ? args->cell : model->menu_cell;
    const unsigned int named_at = cell_command_at(args->menu_word);
    if ((named_at == CLI_NOTEBOOK_NONE) || (cell >= model->cells))
    {
        return named_at != CLI_NOTEBOOK_NONE;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    switch (named_at)
    {
    case 0u: {
        (void)EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = args->key, .cell = cell,
                         .err_msg = &err_msg);
        break;
    }
    case 1u: {
        (void)EMBED_CALL(cli_notebook_edit_cell.retype, CliNotebookEditCellCfg, .key = args->key, .cell = cell);
        break;
    }
    case 2u:
    case 3u: {
        (void)EMBED_CALL(cli_notebook_edit_cell.move, CliNotebookEditCellCfg, .key = args->key, .cell = cell,
                         .by = (named_at == 2u) ? -1 : 1);
        break;
    }
    case 4u: {
        (void)EMBED_CALL(cli_notebook_edit_cell.outputs_clear, CliNotebookEditCellCfg, .key = args->key, .cell = cell);
        break;
    }
    case 5u: {
        (void)EMBED_CALL(cli_notebook_edit_cell.remove, CliNotebookEditCellCfg, .key = args->key, .cell = cell);
        break;
    }
    case 7u: {
        CliNotebookCell one = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(cell), .dst = &one, .bytes = EMBED_SIZEOF(one)});
        if ((args->output >= one.output_first) && (args->output < (one.output_first + one.outputs)))
        {
            CliNotebookOutput output;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                         .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                                                         .dst = &output,
                                                                         .bytes = EMBED_SIZEOF(CliNotebookOutput)});
            output.whole = 1;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = model->outputs_cell,
                                    .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                    .src = &output,
                                    .bytes = EMBED_SIZEOF(CliNotebookOutput)});
            EMBED_CALL(cli_notebook_model_internal.outputs_settled, CliNotebookModelCtx, .model = model, .cell = cell);
            EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = cell);
        }
        break;
    }
    default: {
        break;
    }
    }
    return 1;
}
