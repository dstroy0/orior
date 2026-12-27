// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_cells.c: the open notebooks as models. The call reads each notebook from the text of its file into a tree
// of its own. The document store keeps the sources of its cells and the texts of its outputs, and the notebook writer
// writes them back. On the thread of the kernel, the receiver copies each message of the kernel into the ring of the
// model. On the thread of the view, the step applies each message to the cell whose run it answers
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "notebook_cells_internal.h"
#include "notebook_internal.h"

// The nodes and text bytes that the tree of a notebook has past the count of its text. The most times that the call
// reads again into a tree twice as large. The milliseconds that a kernel has to stop when its notebook closes. The
// nodes and bytes that the tree of a message has for the type of its output
#define CELLS_NODES_MORE 64u
#define CELLS_NODES_LINE 16u
#define CELLS_TEXT_MORE 4096ULL
#define CELLS_READS 4u
#define CELLS_MESSAGE_NODES 8u
#define CELLS_MESSAGE_TEXT 64ULL

// the models open, a pointer each in one movable cell taken once at their max, and what wakes the view's thread
static const CarcerMovableEntry *s_model_cell;
static unsigned int s_models;
static void (*s_woken)(void);

typedef struct
{
    CliNotebookModel *model;
    const Json *json_read;
    unsigned int node;
    const char *name;
    unsigned int cell;
    unsigned int output;
    unsigned int type;
    int stderr_stream;
    const char *text;
    unsigned long long size;
    const char *json_text;
    unsigned long long json_size;
    unsigned long long *length_pointer;
    VerbaLinea *out;
    Json *json_out;
    CfgJsonToken *token;
    unsigned int tokens;
} NotebookCellsCtx;

// the member `name` of the node `node` of the tree, JSON_NONE for none
EMBED_INLINE unsigned int member_of(const NotebookCellsCtx *args)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json_read,
                      .object = args->node, .name = args->name);
}

// the characters of the string member `name` of the node `node`, the empty text where it is none, its bytes into
// `length_pointer` where that is not EMBED_NULL
EMBED_INLINE const char *string_of(const NotebookCellsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json_read,
                   .node = EMBED_CALL(member_of, NotebookCellsCtx, .json_read = args->json_read, .node = args->node,
                                      .name = args->name),
                   .length_pointer = &length);
    if (args->length_pointer != EMBED_NULL)
    {
        *args->length_pointer = (text != EMBED_NULL) ? length : 0ULL;
    }
    return (text != EMBED_NULL) ? text : "";
}

// the whole number the member `name` of the node `node` writes, CLI_NOTEBOOK_NONE where it is no number
EMBED_INLINE unsigned int number_of(const NotebookCellsCtx *args)
{
    const unsigned int node =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = args->json_read, .node = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json_read, .node = node,
                    .type = CFG_JSON_NUMBER))
    {
        return CLI_NOTEBOOK_NONE;
    }
    const JsonTreeJsonNode *const number = &args->json_read->node[node];
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; at < number->length; at += 1ULL)
    {
        const char digit = args->json_read->text[number->text + at];
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit})))
        {
            break;
        }
        value = (value * 10ULL) + (unsigned long long)(digit - '0');
    }
    // a run count is far below the 32-bit place no count reaches
    return (value < CLI_NOTEBOOK_NONE) ? (unsigned int)value : CLI_NOTEBOOK_NONE;
}

// The call takes the movable cell of the ring again at `capacity` bytes. It carries the pending messages into it
// through a cell of this call, and gives back their old cell. 1, or 0 where the cells cannot meet it, with the ring as
// it was
EMBED_INLINE int ring_grown(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(args->size, g_notebook_open_owner);
    if (grown == EMBED_NULL)
    {
        return 0;
    }
    if (model->ring_used != 0ULL)
    {
        unsigned char *const carried = g_platform_guard->temporary_buf_alloc(model->ring_used, g_notebook_open_owner);
        if (carried == EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_notebook_open_owner);
            return 0;
        }
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->ring_cell, .offset = 0ULL, .dst = carried, .bytes = (embed_word)model->ring_used});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = carried, .bytes = (embed_word)model->ring_used});
        g_platform_guard->buf_release(carried, g_notebook_open_owner);
    }
    if (model->ring_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(model->ring_cell, g_notebook_open_owner);
    }
    model->ring_cell = grown;
    model->ring_capacity = args->size;
    return 1;
}

// A message of `size` bytes of `text` that the step keeps for a later step, put after the kept messages, its size
// before it. The store's cell goes anew at twice its capacity, or the bytes pending where that is more, where it does
// not fit. The step alone calls this. 1, or 0 where the cells cannot meet it, the message lost
EMBED_INLINE int ring_put(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned long long need = model->ring_used + EMBED_SIZEOF(unsigned long long) + args->size;
    int put = 1;
    if (need > model->ring_capacity)
    {
        const unsigned long long doubled = model->ring_capacity * 2ULL;
        const unsigned long long least = (doubled > CLI_NOTEBOOK_RING_LEAST) ? doubled : CLI_NOTEBOOK_RING_LEAST;
        put = EMBED_CALL(ring_grown, NotebookCellsCtx, .model = model, .size = (need > least) ? need : least);
    }
    if (put)
    {
        const unsigned long long size = args->size;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->ring_cell,
                                                                      .offset = (embed_word)model->ring_used,
                                                                      .src = &size,
                                                                      .bytes = EMBED_SIZEOF(size)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = model->ring_cell,
                                .offset = (embed_word)(model->ring_used + EMBED_SIZEOF(size)),
                                .src = args->text,
                                .bytes = (embed_word)args->size});
        model->ring_used = need;
    }
    return put;
}

// The message of `size` bytes of `text` from the kernel's receiver, in a movable cell of its own with its size. The
// call pushes the cell on the ring of the messages under the next ticket. The receiver waits while the place of the
// ticket holds the ticket of one lap before. 1, or 0 where the cells cannot meet it, the message lost
EMBED_INLINE int message_sent(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned long long size = args->size;
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(size) + size, g_notebook_open_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &size, .bytes = EMBED_SIZEOF(size)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(size), .src = args->text, .bytes = (embed_word)size});
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&model->message_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &model->message_wake);
        if (ticket_order_room(&model->messages, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &model->message_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &model->message_turnstiles, address,
                     &model->messages, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &model->message_turnstiles, address,
                     &model->messages, stamp, (void *)(embed_word)cell, &found);
    return 1;
}

// The cell of the next message on the ring of the messages, which the step pops, and its place released. The cell, or
// EMBED_NULL where no message waits. The caller gives the cell back
EMBED_INLINE const CarcerMovableEntry *message_taken(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&model->messages, model->message_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &model->message_turnstiles, address,
                     &model->messages, stamp, &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &model->message_turnstiles,
                     &model->messages, stamp, &found);
    model->message_taken += 1u;
    // the receiver that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &model->message_wake);
    // Explicit cast reads the job of the place as the token of the cell that the receiver pushed
    return (const CarcerMovableEntry *)popped;
}

// every message that waits on the ring of the messages popped and its cell given back, unread
EMBED_INLINE void messages_dropped(const NotebookCellsCtx *args)
{
    for (const CarcerMovableEntry *cell = EMBED_CALL(message_taken, NotebookCellsCtx, .model = args->model);
         cell != EMBED_NULL; cell = EMBED_CALL(message_taken, NotebookCellsCtx, .model = args->model))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_notebook_open_owner);
    }
}

void cli_notebook_model_received(const KernelRecvCfg *args)
{
    CliNotebookModel *const model = args->context;
    if ((model == EMBED_NULL) ||
        !EMBED_CALL(message_sent, NotebookCellsCtx, .model = model, .text = args->message, .size = args->size))
    {
        return;
    }
    cli_notebook_model_woken();
}

void cli_notebook_model_woken(void)
{
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

void cli_notebook_model_ring_cleared(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    EMBED_CALL(messages_dropped, NotebookCellsCtx, .model = model);
    const CarcerMovableEntry *const ring = model->ring_cell;
    model->ring_cell = EMBED_NULL;
    model->ring_used = 0ULL;
    model->ring_capacity = 0ULL;
    if (ring != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(ring, g_notebook_open_owner);
    }
}

CliNotebookModel *cli_notebook_model_of(const CliNotebookModelCtx *args)
{
    for (unsigned int at = 0u; (args->key != EMBED_NULL) && (at < s_models); at += 1u)
    {
        CliNotebookModel *model = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                     .offset = CLI_NOTEBOOK_MODEL_AT(at),
                                                                     .dst = &model,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookModel *)});
        if (!model->closing &&
            cellul.eq(&(CatenaFinitaCfg){.src = model->key, .other = args->key, .cap = PATH_MAX_LEN}))
        {
            return model;
        }
    }
    return EMBED_NULL;
}

CliNotebookModel *cli_notebook_model_at(const CliNotebookModelCtx *args)
{
    CliNotebookModel *model = EMBED_NULL;
    if (args->at < s_models)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                     .offset = CLI_NOTEBOOK_MODEL_AT(args->at),
                                                                     .dst = &model,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookModel *)});
    }
    return model;
}

unsigned int cli_notebook_model_first_row(const CliNotebookModelCtx *args)
{
    unsigned int row = 0u;
    if (args->model->cells_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->model->cells_cell,
                                .offset = CLI_NOTEBOOK_FIRST_ROW_AT(args->model, args->cell),
                                .dst = &row,
                                .bytes = EMBED_SIZEOF(row)});
    }
    return row;
}

void cli_notebook_model_key(const CliNotebookModelCtx *args)
{
    const CliNotebookModel *const model = args->model;
    VerbaLinea line = {args->out,
                       cellul.len(&(CatenaFinitaCfg){.src = model->key, .cap = PATH_MAX_LEN}) + CLI_NOTEBOOK_KEY_MORE,
                       0ULL};
    mmgr_line_put(&line, model->key);
    mmgr_line_ch(&line, '#');
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    mmgr_line_decimal(&line, cell.serial, 1u);
    if (args->output != CLI_NOTEBOOK_NONE)
    {
        CliNotebookOutput output;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->outputs_cell,
                                                                     .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                                                     .dst = &output,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookOutput)});
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, output.serial, 1u);
    }
    (void)mmgr_line_finish(&line);
}

// the text under `text` colored by the grammar of the language plugin `name`, none where the plugin has none
EMBED_INLINE void text_colored(const NotebookCellsCtx *args)
{
    char grammar[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    grammar[0] = '\0';
    if ((args->name[0] == '\0') || !EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = args->name,
                                               .key = grammar, .err_msg = &err_msg))
    {
        grammar[0] = '\0';
    }
    (void)EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = args->text, .grammar = grammar);
}

int cli_notebook_model_source_stored(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    EditorShape shape = {0ULL, 0ULL};
    if (!EMBED_CALL(document_text.store, DocumentTextCfg, .text = args->text, .size = args->size, .key = key,
                    .shape = &shape))
    {
        return 0;
    }
    const char *const grammar = (cell.type == CLI_NOTEBOOK_CODE)       ? model->kernel_language
                                : (cell.type == CLI_NOTEBOOK_MARKDOWN) ? "markdown"
                                                                       : "";
    EMBED_CALL(text_colored, NotebookCellsCtx, .name = grammar, .text = key);
    // the lines of the document store bound the lines of a cell, far below the 32-bit place that no count reaches
    cell.lines = (shape.lines != 0ULL) ? (unsigned int)shape.lines : 1u;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    return 1;
}

void cli_notebook_model_lines_read(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    EditorShape shape = {0ULL, 0ULL};
    (void)EMBED_CALL(document_text.shape, DocumentTextCfg, .key = key, .shape = &shape);
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    // the lines of the document store bound the lines of a cell, far below the 32-bit place that no count reaches
    cell.lines = (shape.lines != 0ULL) ? (unsigned int)shape.lines : 1u;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
}

int cli_notebook_model_cells_positioned(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned int count = args->count;
    const unsigned long long cell_bytes = CLI_NOTEBOOK_CELL_AT(count);
    const unsigned long long bytes = cell_bytes + ((count + 1ULL) * EMBED_SIZEOF(unsigned int));
    // The call positions the cells in a cell of this call. It reads the cells before and after the change out of
    // their cell. Then it writes them once into a movable cell sized to them, with the starts of the rows after them
    unsigned char *const positioned = g_platform_guard->temporary_buf_alloc(bytes, g_notebook_open_owner);
    if (positioned == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = positioned, .val = 0, .bytes = bytes});
    const unsigned int before = (args->cell < model->cells) ? args->cell : model->cells;
    if (before != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->cells_cell, .offset = 0ULL, .dst = positioned, .bytes = CLI_NOTEBOOK_CELL_AT(before)});
    }
    // one more: a cell of none at `cell`; one fewer: the cell at `cell` left out; as many: every cell as it is
    const unsigned int skipped = (count < model->cells) ? 1u : 0u;
    const unsigned int opened = (count > model->cells) ? 1u : 0u;
    const unsigned int after = model->cells - before - ((skipped && (before < model->cells)) ? 1u : 0u);
    if (after != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->cells_cell,
                                .offset = CLI_NOTEBOOK_CELL_AT(before + skipped),
                                .dst = positioned + CLI_NOTEBOOK_CELL_AT(before + opened),
                                .bytes = CLI_NOTEBOOK_CELL_AT(after)});
    }
    const CarcerMovableEntry *const cells_cell = g_platform_guard->movable_buf_alloc(bytes, g_notebook_open_owner);
    if (cells_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cells_cell, .offset = 0ULL, .src = positioned, .bytes = bytes});
        if (model->cells_cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(model->cells_cell, g_notebook_open_owner);
        }
        model->cells_cell = cells_cell;
        model->first_row_at = cell_bytes;
        model->cells = count;
    }
    g_platform_guard->buf_release(positioned, g_notebook_open_owner);
    return cells_cell != EMBED_NULL;
}

void cli_notebook_model_bound(const CliNotebookModelCtx *args)
{
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    VerbaLinea line = {cell.run_id, EMBED_SIZEOF(cell.run_id), 0ULL};
    mmgr_line_put(&line, args->id);
    (void)mmgr_line_finish(&line);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
}

// The call positions the output texts again in a movable cell sized to them. The output `output` takes `json_size`
// bytes of `json_text` in place of its own, and the call finds the text of every other output. It writes the place of
// each output in them. 1, or 0 where the cells cannot meet it, with the texts as they were
EMBED_INLINE int texts_positioned(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned long long records = CLI_NOTEBOOK_OUTPUT_AT(model->outputs);
    unsigned long long bytes = 0ULL;
    // The call reads the outputs into a cell of this call, and moves their places as it positions the texts. Then it
    // writes them back whole
    CliNotebookOutput *const output =
        (model->outputs != 0u) ? g_platform_guard->temporary_buf_alloc(records, g_notebook_open_owner) : EMBED_NULL;
    if ((model->outputs != 0u) && (output == EMBED_NULL))
    {
        return 0;
    }
    if (output != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->outputs_cell, .offset = 0ULL, .dst = output, .bytes = records});
    }
    for (unsigned int at = 0u; at < model->outputs; at += 1u)
    {
        bytes += (at == args->output) ? args->json_size : output[at].json_length;
    }
    char *const positioned =
        (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_notebook_open_owner) : EMBED_NULL;
    const CarcerMovableEntry *const text_cell =
        (bytes != 0ULL) ? g_platform_guard->movable_buf_alloc(bytes, g_notebook_open_owner) : EMBED_NULL;
    if ((bytes != 0ULL) && ((positioned == EMBED_NULL) || (text_cell == EMBED_NULL)))
    {
        if (text_cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(text_cell, g_notebook_open_owner);
        }
        g_platform_guard->buf_release(positioned, g_notebook_open_owner);
        g_platform_guard->buf_release(output, g_notebook_open_owner);
        return 0;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < model->outputs; at += 1u)
    {
        const unsigned long long length = (at == args->output) ? args->json_size : output[at].json_length;
        if ((length != 0ULL) && (at == args->output))
        {
            memor.cpy(&(MemoriaCfg){.dst = positioned + used, .src = args->json_text, .bytes = length});
        }
        else if (length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = model->text_cell, .offset = output[at].json, .dst = positioned + used, .bytes = length});
        }
        output[at].json = used;
        output[at].json_length = length;
        used += length;
    }
    if (bytes != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = text_cell, .offset = 0ULL, .src = positioned, .bytes = bytes});
    }
    if (output != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = model->outputs_cell, .offset = 0ULL, .src = output, .bytes = records});
    }
    if (model->text_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(model->text_cell, g_notebook_open_owner);
    }
    model->text_cell = text_cell;
    model->output_used = used;
    g_platform_guard->buf_release(positioned, g_notebook_open_owner);
    g_platform_guard->buf_release(output, g_notebook_open_owner);
    return 1;
}

void cli_notebook_model_outputs_settled(const CliNotebookModelCtx *args)
{
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    unsigned int rows = 0u;
    for (unsigned int at = 0u; at < cell.outputs; at += 1u)
    {
        CliNotebookOutput output;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(cell.output_first + at),
                                .dst = &output,
                                .bytes = EMBED_SIZEOF(CliNotebookOutput)});
        output.rows = ((output.lines > (2u * CLI_NOTEBOOK_CUT_LINES)) && !output.whole)
                          ? ((2u * CLI_NOTEBOOK_CUT_LINES) + 1u)
                          : output.lines;
        output.row = rows;
        rows += output.rows;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(cell.output_first + at),
                                .src = &output,
                                .bytes = EMBED_SIZEOF(CliNotebookOutput)});
    }
    cell.output_rows = rows;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
}

// the cells from `cell` on each moved `count` outputs along, the outputs before theirs put in or taken out, `at` 1
// for put in and 0 for taken out
EMBED_INLINE void outputs_shifted(const NotebookCellsCtx *args)
{
    for (unsigned int at = args->cell; at < args->model->cells; at += 1u)
    {
        CliNotebookCell cell;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                     .dst = &cell,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        cell.output_first = (args->type != 0u) ? cell.output_first + args->tokens : cell.output_first - args->tokens;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
    }
}

// The call stores `size` bytes of `text` as the text of the output `output`, without its last line end. The xterm
// grammar colors it, and the call counts its lines. 1, or 0 where the store refused it
EMBED_INLINE int output_text_stored(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = args->output, .out = key);
    const unsigned long long size =
        ((args->size != 0ULL) && (args->text[args->size - 1ULL] == '\n')) ? args->size - 1ULL : args->size;
    EditorShape shape = {0ULL, 0ULL};
    if (!EMBED_CALL(document_text.store, DocumentTextCfg, .text = args->text, .size = size, .key = key,
                    .shape = &shape))
    {
        return 0;
    }
    EMBED_CALL(text_colored, NotebookCellsCtx, .name = "xterm", .text = key);
    CliNotebookOutput output;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                 .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                                                 .dst = &output,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookOutput)});
    // the lines of the document store bound the lines of an output, far below the 32-bit place that no count
    // reaches
    output.lines = (shape.lines != 0ULL) ? (unsigned int)shape.lines : 1u;
    output.line_ended = size != args->size;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                  .offset = CLI_NOTEBOOK_OUTPUT_AT(args->output),
                                                                  .src = &output,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookOutput)});
    return 1;
}

// The call positions the outputs again in a movable cell of `tokens` records. The records before the place `output`
// stay as they are, and the call leaves out `node` records at the place. The records after them come after a gap of
// the records that the change puts in. 1, or 0 where the cells cannot meet it, with the outputs as they were
EMBED_INLINE int outputs_positioned(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned long long bytes = CLI_NOTEBOOK_OUTPUT_AT(args->tokens);
    const unsigned int before = args->output;
    const unsigned int after = model->outputs - before - args->node;
    const unsigned int opened = args->tokens - before - after;
    const CarcerMovableEntry *const grown =
        (args->tokens != 0u) ? g_platform_guard->movable_buf_alloc(bytes, g_notebook_open_owner) : EMBED_NULL;
    unsigned char *const positioned =
        (args->tokens != 0u) ? g_platform_guard->temporary_buf_alloc(bytes, g_notebook_open_owner) : EMBED_NULL;
    if ((args->tokens != 0u) && ((grown == EMBED_NULL) || (positioned == EMBED_NULL)))
    {
        if (grown != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_notebook_open_owner);
        }
        g_platform_guard->buf_release(positioned, g_notebook_open_owner);
        return 0;
    }
    if (positioned != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = positioned, .val = 0, .bytes = bytes});
    }
    if (before != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->outputs_cell, .offset = 0ULL, .dst = positioned, .bytes = CLI_NOTEBOOK_OUTPUT_AT(before)});
    }
    if (after != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(before + args->node),
                                .dst = positioned + CLI_NOTEBOOK_OUTPUT_AT(before + opened),
                                .bytes = CLI_NOTEBOOK_OUTPUT_AT(after)});
    }
    if (positioned != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = positioned, .bytes = bytes});
    }
    if (model->outputs_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(model->outputs_cell, g_notebook_open_owner);
    }
    model->outputs_cell = grown;
    model->outputs = args->tokens;
    g_platform_guard->buf_release(positioned, g_notebook_open_owner);
    return 1;
}

// The call puts an output of `type` after the outputs of the cell `cell`, and takes the outputs again with one more.
// Its text is `size` bytes of `text`, and its JSON is `json_size` bytes of `json_text`. 1, or 0 where the cells cannot
// meet it
EMBED_INLINE int output_put(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    const unsigned int place = cell.output_first + cell.outputs;
    if (!EMBED_CALL(outputs_positioned, NotebookCellsCtx, .model = model, .output = place, .node = 0u,
                    .tokens = model->outputs + 1u))
    {
        return 0;
    }
    const CliNotebookOutput put = {model->next_serial, args->type, args->stderr_stream, 1u, 1u, 0u, 0, 0, 0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                  .offset = CLI_NOTEBOOK_OUTPUT_AT(place),
                                                                  .src = &put,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookOutput)});
    model->next_serial += 1u;
    cell.outputs += 1u;
    cell.failed = cell.failed || (args->type == CLI_NOTEBOOK_ERROR);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    EMBED_CALL(outputs_shifted, NotebookCellsCtx, .model = model, .cell = args->cell + 1u, .tokens = 1u, .type = 1u);
    (void)EMBED_CALL(texts_positioned, NotebookCellsCtx, .model = model, .output = place, .json_text = args->json_text,
                     .json_size = args->json_size);
    (void)EMBED_CALL(output_text_stored, NotebookCellsCtx, .model = model, .cell = args->cell, .output = place,
                     .text = args->text, .size = args->size);
    EMBED_CALL(cli_notebook_model_internal.outputs_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    return 1;
}

void cli_notebook_model_outputs_released(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    for (unsigned int at = 0u; at < cell.outputs; at += 1u)
    {
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
                   .output = cell.output_first + at, .out = key);
        EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
    }
    const unsigned int gone = cell.outputs;
    if (gone != 0u)
    {
        (void)EMBED_CALL(outputs_positioned, NotebookCellsCtx, .model = model, .output = cell.output_first,
                         .node = gone, .tokens = model->outputs - gone);
    }
    EMBED_CALL(outputs_shifted, NotebookCellsCtx, .model = model, .cell = args->cell + 1u, .tokens = gone, .type = 0u);
    cell.outputs = 0u;
    cell.output_rows = 0u;
    cell.failed = 0;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                  .src = &cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    (void)EMBED_CALL(texts_positioned, NotebookCellsCtx, .model = model, .output = CLI_NOTEBOOK_NONE);
}

// the JSON of the stream `name` of `size` bytes of `text`, as a notebook stores one, written into `out`
EMBED_INLINE void stream_json_written(const NotebookCellsCtx *args)
{
    mmgr_line_put(args->out, "{\"name\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN}));
    mmgr_line_put(args->out, ",\"output_type\":\"stream\",\"text\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->text,
               .length = args->size);
    mmgr_line_ch(args->out, '}');
}

// The stream that goes into a cell's output. It holds the new text and its bytes. It holds whether the store left
// the last line end off the stream it joins, and whether the text of that stream came. It also holds the scratch
// cell, the bytes of the joined text in it, and the room after them for the JSON
typedef struct
{
    const char *text;
    unsigned long long size;
    int line_ended;
    int located;
    char *scratch;
    unsigned long long bytes;
    unsigned long long json_capacity;
} CellsStreamJoined;

// The scratch cell of `stream` with the stream's text in it. The `before` bytes of `located` go first where a stream
// comes before. Its last line end goes back where the store left it off. The new text goes last
static void cells_stream_scratch(CellsStreamJoined *stream, const char *located, unsigned long long before)
{
    const int line_ended = (located != EMBED_NULL) && stream->line_ended;
    const unsigned long long ended = (located != EMBED_NULL) ? (before + (line_ended ? 1ULL : 0ULL)) : 0ULL;
    const unsigned long long bytes = ended + stream->size;
    const unsigned long long json_capacity = (6ULL * bytes) + CELLS_MESSAGE_TEXT;
    char *const scratch = g_platform_guard->temporary_buf_alloc(bytes + json_capacity + 1ULL, g_notebook_open_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    if (located != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = scratch, .src = located, .bytes = before});
    }
    if (line_ended)
    {
        scratch[before] = '\n';
    }
    memor.cpy(&(MemoriaCfg){.dst = scratch + ended, .src = stream->text, .bytes = stream->size});
    stream->scratch = scratch;
    stream->bytes = bytes;
    stream->json_capacity = json_capacity;
}

// the text of the stream that comes before, as the document gives it, joined into the scratch cell
static void cells_stream_located(const EachTextLengthCfg *args)
{
    CellsStreamJoined *const stream = (CellsStreamJoined *)args->context;
    stream->located = 1;
    cells_stream_scratch(stream, args->text, args->length);
}

// The call puts the stream `name` of `size` bytes of `text` after the outputs of the cell `cell`. It joins the stream
// to the last output where that is a stream of the same name. 1, or 0 where the cells cannot meet it
EMBED_INLINE int stream_put(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    CliNotebookCell cell;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    const int stderr_stream = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "stderr", .cap = 8ULL});
    const unsigned int last = (cell.outputs != 0u) ? (cell.output_first + cell.outputs - 1u) : CLI_NOTEBOOK_NONE;
    CliNotebookOutput last_output = {0};
    if (last != CLI_NOTEBOOK_NONE)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                     .offset = CLI_NOTEBOOK_OUTPUT_AT(last),
                                                                     .dst = &last_output,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookOutput)});
    }
    const int joined = (last != CLI_NOTEBOOK_NONE) && (last_output.type == CLI_NOTEBOOK_STREAM) &&
                       (last_output.stderr_stream == stderr_stream);
    CellsStreamJoined stream = {args->text, args->size, last_output.line_ended, 0, EMBED_NULL, 0ULL, 0ULL};
    if (joined)
    {
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
                   .output = last, .out = key);
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = cells_stream_located,
                         .context = &stream);
    }
    if (!stream.located)
    {
        cells_stream_scratch(&stream, EMBED_NULL, 0ULL);
    }
    char *const scratch = stream.scratch;
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long bytes = stream.bytes;
    const unsigned long long json_capacity = stream.json_capacity;
    VerbaLinea json = {scratch + bytes, json_capacity, 0ULL};
    EMBED_CALL(stream_json_written, NotebookCellsCtx, .out = &json, .name = args->name, .text = scratch, .size = bytes);
    int put = 0;
    if (!joined)
    {
        put = EMBED_CALL(output_put, NotebookCellsCtx, .model = model, .cell = args->cell, .type = CLI_NOTEBOOK_STREAM,
                         .stderr_stream = stderr_stream, .text = scratch, .size = bytes, .json_text = json.out,
                         .json_size = json.at);
    }
    else
    {
        put = EMBED_CALL(texts_positioned, NotebookCellsCtx, .model = model, .output = last, .json_text = json.out,
                         .json_size = json.at) &&
              EMBED_CALL(output_text_stored, NotebookCellsCtx, .model = model, .cell = args->cell, .output = last,
                         .text = scratch, .size = bytes);
        EMBED_CALL(cli_notebook_model_internal.outputs_settled, CliNotebookModelCtx, .model = model,
                   .cell = args->cell);
    }
    g_platform_guard->buf_release(scratch, g_notebook_open_owner);
    return put;
}

// The call puts the output node `node` of the tree after the outputs of the cell `cell` as `type`. The tree is the
// content of a notebook or of a message. Its text is the text of the stream, the traceback of the error, or the
// text/plain of its data. Its JSON is the node as the call writes it. 1, or 0 where the cells cannot meet it
EMBED_INLINE int node_output_put(const NotebookCellsCtx *args)
{
    const Json *const json = args->json_read;
    const unsigned int node = args->node;
    if (args->type == CLI_NOTEBOOK_STREAM)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = node,
                                            .name = "text", .length_pointer = &size);
        const char *const name = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = node,
                                            .name = "name", .length_pointer = EMBED_NULL);
        return EMBED_CALL(stream_put, NotebookCellsCtx, .model = args->model, .cell = args->cell,
                          .name = (name[0] != '\0') ? name : "stdout", .text = text, .size = size);
    }
    // the displayed text: the traceback's lines joined, or the data's text/plain
    const unsigned int traceback =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = node, .name = "traceback");
    unsigned long long displayed = 0ULL;
    for (unsigned int line = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = traceback, .type = CFG_JSON_ARRAY)
                                 ? json->node[traceback].first
                                 : JSON_NONE;
         line != JSON_NONE; line = json->node[line].next)
    {
        displayed += json->node[line].length + 1ULL;
    }
    unsigned long long plain = 0ULL;
    const char *const plain_text =
        EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json,
                   .node = EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = node, .name = "data"),
                   .name = "text/plain", .length_pointer = &plain);
    displayed += (args->type == CLI_NOTEBOOK_ERROR) ? 0ULL : plain;
    const unsigned long long json_capacity =
        EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = json, .node = node,
                   .out = EMBED_NULL, .indent = 0u, .sorted = 0);
    char *const scratch =
        g_platform_guard->temporary_buf_alloc(displayed + json_capacity + 1ULL, g_notebook_open_owner);
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea text = {scratch, displayed + 1ULL, 0ULL};
    if (args->type == CLI_NOTEBOOK_ERROR)
    {
        for (unsigned int line = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                            .node = traceback, .type = CFG_JSON_ARRAY)
                                     ? json->node[traceback].first
                                     : JSON_NONE;
             line != JSON_NONE; line = json->node[line].next)
        {
            if (text.at != 0ULL)
            {
                mmgr_line_ch(&text, '\n');
            }
            mmgr_line_put_n(&text, json->text + json->node[line].text, json->node[line].length);
        }
    }
    else
    {
        mmgr_line_put_n(&text, plain_text, plain);
    }
    VerbaLinea written = {scratch + displayed + 1ULL, json_capacity, 0ULL};
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = node, .out = &written,
               .indent = 0u, .sorted = 0);
    const int put = EMBED_CALL(output_put, NotebookCellsCtx, .model = args->model, .cell = args->cell,
                               .type = args->type, .stderr_stream = args->type == CLI_NOTEBOOK_ERROR, .text = scratch,
                               .size = text.at, .json_text = written.out, .json_size = written.at);
    g_platform_guard->buf_release(scratch, g_notebook_open_owner);
    return put;
}

// the type an output's type `name` is for, CLI_NOTEBOOK_NONE for none
EMBED_INLINE unsigned int output_type(const NotebookCellsCtx *args)
{
    static const char *const s_types[] = {"stream", "execute_result", "display_data", "error"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_types) / EMBED_SIZEOF(s_types[0])); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_types[at], .cap = 16ULL}))
        {
            return at;
        }
    }
    return CLI_NOTEBOOK_NONE;
}

int cli_notebook_model_kernel_positioned(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    // the three texts, each ended by a 0, copied into the model's own bytes in turn, each cut to its bytes
    char *const texts[3] = {model->kernel_name, model->kernel_display, model->kernel_language};
    unsigned long long at = 0ULL;
    for (unsigned int which = 0u; which < 3u; which += 1u)
    {
        const unsigned long long left = (at < args->size) ? args->size - at : 0ULL;
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text + at, .cap = left});
        const unsigned long long copied = (length < NAME_MAX_LEN) ? length : NAME_MAX_LEN - 1ULL;
        if (copied != 0ULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = texts[which], .src = args->text + at, .bytes = copied});
        }
        texts[which][copied] = '\0';
        at += length + 1ULL;
    }
    return 1;
}

// the kernel the notebook's metadata records and its language, the script's language where it records no kernel
EMBED_INLINE int kernel_read(const NotebookCellsCtx *args)
{
    const Json *const json = &args->model->json;
    const unsigned int metadata =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = args->model->root, .name = "metadata");
    const unsigned int spec =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = metadata, .name = "kernelspec");
    const unsigned int info =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = metadata, .name = "language_info");
    const char *const name = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = spec, .name = "name",
                                        .length_pointer = EMBED_NULL);
    const char *const display = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = spec,
                                           .name = "display_name", .length_pointer = EMBED_NULL);
    const char *const spec_language = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = spec,
                                                 .name = "language", .length_pointer = EMBED_NULL);
    const char *const info_language = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = info,
                                                 .name = "name", .length_pointer = EMBED_NULL);
    const char *const script_language = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = metadata,
                                                   .name = "language", .length_pointer = EMBED_NULL);
    const char *const language = (spec_language[0] != '\0')     ? spec_language
                                 : (info_language[0] != '\0')   ? info_language
                                 : (script_language[0] != '\0') ? script_language
                                                                : "python";
    char text[3u * NAME_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put_max(&line, name, NAME_MAX_LEN - 1u);
    mmgr_line_ch(&line, '\0');
    mmgr_line_put_max(&line, display, NAME_MAX_LEN - 1u);
    mmgr_line_ch(&line, '\0');
    mmgr_line_put_max(&line, language, NAME_MAX_LEN - 1u);
    mmgr_line_ch(&line, '\0');
    return EMBED_CALL(cli_notebook_model_internal.kernel_positioned, CliNotebookModelCtx, .model = args->model,
                      .text = text, .size = line.at);
}

// the cells of the tree read positioned into the model, each source stored and colored, each output put: 1, or 0 where
// the cells cannot meet them
EMBED_INLINE int cells_read(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const Json *const json = &model->json;
    const unsigned int cells =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = model->root, .name = "cells");
    const unsigned int count = json->node[cells].count;
    if (!EMBED_CALL(cli_notebook_model_internal.cells_positioned, CliNotebookModelCtx, .model = model, .count = count,
                    .cell = 0u))
    {
        return 0;
    }
    unsigned int at = 0u;
    for (unsigned int node = json->node[cells].first; (node != JSON_NONE) && (at < count); node = json->node[node].next)
    {
        CliNotebookCell cell = {0};
        const char *const type_name = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = node,
                                                 .name = "cell_type", .length_pointer = EMBED_NULL);
        cell.serial = model->next_serial;
        model->next_serial += 1u;
        cell.type = cellul.eq(&(CatenaFinitaCfg){.src = type_name, .other = "markdown", .cap = 16ULL})
                        ? CLI_NOTEBOOK_MARKDOWN
                    : cellul.eq(&(CatenaFinitaCfg){.src = type_name, .other = "raw", .cap = 16ULL}) ? CLI_NOTEBOOK_RAW
                                                                                                    : CLI_NOTEBOOK_CODE;
        cell.origin = node;
        cell.count =
            EMBED_CALL(number_of, NotebookCellsCtx, .json_read = json, .node = node, .name = "execution_count");
        cell.output_first = model->outputs;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
        unsigned long long size = 0ULL;
        const char *const source = EMBED_CALL(cli_notebook_json_cell_internal.source, CliNotebookJsonCellCtx,
                                              .json_read = json, .cell = node, .length_pointer = &size);
        if (!EMBED_CALL(cli_notebook_model_internal.source_stored, CliNotebookModelCtx, .model = model, .cell = at,
                        .text = source, .size = size))
        {
            return 0;
        }
        const unsigned int outputs =
            EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = node, .name = "outputs");
        for (unsigned int output = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                              .node = outputs, .type = CFG_JSON_ARRAY)
                                       ? json->node[outputs].first
                                       : JSON_NONE;
             output != JSON_NONE; output = json->node[output].next)
        {
            const unsigned int type =
                EMBED_CALL(output_type, NotebookCellsCtx,
                           .name = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = json, .node = output,
                                              .name = "output_type", .length_pointer = EMBED_NULL));
            if ((type != CLI_NOTEBOOK_NONE) && !EMBED_CALL(node_output_put, NotebookCellsCtx, .model = model,
                                                           .json_read = json, .node = output, .cell = at, .type = type))
            {
                return 0;
            }
        }
        at += 1u;
    }
    return 1;
}

// The call reads the notebook in the text of the model into a tree of its own. While the text does not fit, it takes
// the tree again twice as large. Its root, or JSON_NONE with why written
EMBED_INLINE unsigned int tree_read(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned long long lines =
        1ULL + EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = args->text, .size = args->size, .byte = '\n');
    const unsigned int tokens = EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = args->text,
                                           .size = args->size, .out = EMBED_NULL) +
                                1u;
    // the lines and tokens of the document store bound those of a notebook, far below the 32-bit place that no count
    // reaches
    unsigned int nodes = tokens + (CELLS_NODES_LINE * (unsigned int)lines) + CELLS_NODES_MORE;
    unsigned long long text_max = (2ULL * args->size) + CELLS_TEXT_MORE;
    CfgJsonToken *const token = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens * EMBED_SIZEOF(CfgJsonToken), g_notebook_open_owner);
    unsigned int root = JSON_NONE;
    for (unsigned int tried = 0u; (token != EMBED_NULL) && (root == JSON_NONE) && (tried < CELLS_READS); tried += 1u)
    {
        g_platform_guard->buf_release(model->json.node, g_notebook_open_owner);
        model->json = (Json){0};
        if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &model->json, .nodes_max = nodes,
                        .text_max = text_max, .owner = g_notebook_open_owner))
        {
            break;
        }
        const unsigned long long said = args->out->at;
        root = EMBED_CALL(cli_notebook_path.read, CliNotebookPathCfg, .path = model->path, .text = args->text,
                          .size = args->size, .json = &model->json, .tokens = token, .tokens_max = tokens,
                          .err_msg = args->out);
        if ((root == JSON_NONE) && model->json.full && (tried + 1u < CELLS_READS))
        {
            args->out->at = said;
            nodes *= 2u;
            text_max *= 2ULL;
        }
        else if (root == JSON_NONE)
        {
            break;
        }
    }
    g_platform_guard->buf_release(token, g_notebook_open_owner);
    return root;
}

// the model's cells and every text it stored let go, and its cells released
EMBED_INLINE void model_emptied(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    EMBED_CALL(messages_dropped, NotebookCellsCtx, .model = model);
    for (unsigned int cell = 0u; cell < model->cells; cell += 1u)
    {
        EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model, .cell = cell);
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = cell,
                   .output = CLI_NOTEBOOK_NONE, .out = key);
        EMBED_CALL(editor_document.release, DocumentCfg, .key = key);
    }
    const CarcerMovableEntry *const cells[5] = {model->cells_cell, model->outputs_cell, model->text_cell,
                                                model->gone_cell, model->ring_cell};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(cells[at], g_notebook_open_owner);
        }
    }
    g_platform_guard->buf_release(model->json.node, g_notebook_open_owner);
    model->json.node = EMBED_NULL;
    model->cells = 0u;
    model->cells_cell = EMBED_NULL;
    model->outputs_cell = EMBED_NULL;
    model->text_cell = EMBED_NULL;
    model->gone_cell = EMBED_NULL;
    model->ring_cell = EMBED_NULL;
    model->ring_used = 0ULL;
}

void cli_notebook_model_forgotten(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    EMBED_CALL(messages_dropped, NotebookCellsCtx, .model = model);
    unsigned int place = s_models;
    for (unsigned int at = 0u; at < s_models; at += 1u)
    {
        CliNotebookModel *one = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                     .offset = CLI_NOTEBOOK_MODEL_AT(at),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookModel *)});
        place = (one == model) ? at : place;
    }
    model->reserved = 0;
    // The open puts the model in the list before its read can fail, and the close finds it through the list. Thus the
    // model that the call takes out is in the list
    if (place == s_models) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        return; // GCOVR_EXCL_LINE
    }
    // the models after the one taken out moved down a place, each read and written one place lower
    for (unsigned int at = place + 1u; at < s_models; at += 1u)
    {
        CliNotebookModel *moved = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                     .offset = CLI_NOTEBOOK_MODEL_AT(at),
                                                                     .dst = &moved,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookModel *)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                      .offset = CLI_NOTEBOOK_MODEL_AT(at - 1u),
                                                                      .src = &moved,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookModel *)});
    }
    s_models -= 1u;
    if (s_models == 0u)
    {
        (void)g_platform_guard->movable_buf_release(s_model_cell, g_notebook_open_owner);
        s_model_cell = EMBED_NULL;
    }
}

int cli_notebook_model_open(const CliNotebookCellsOpenCfg *args)
{
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = args->key);
    const unsigned long long key_bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = PATH_MAX_LEN}) + 1ULL;
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN}) + 1ULL;
    if (s_models == CLI_NOTEBOOK_MODELS_MAX)
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-cells.no-more-notebooks-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    // A model holds the ring that the receiver of its kernel pushes on. The models stay at a fixed place outside the
    // pool, one place for each notebook open at once. There they punch no hole in the persistent tier
    static CliNotebookModel s_places[CLI_NOTEBOOK_MODELS_MAX];
    CliNotebookModel *model = EMBED_NULL;
    for (unsigned int at = 0u; (model == EMBED_NULL) && (at < CLI_NOTEBOOK_MODELS_MAX); at += 1u)
    {
        model = (s_places[at].reserved == 0) ? &s_places[at] : EMBED_NULL;
    }
    if ((model != EMBED_NULL) && (s_model_cell == EMBED_NULL))
    {
        s_model_cell =
            g_platform_guard->movable_buf_alloc(CLI_NOTEBOOK_MODEL_AT(CLI_NOTEBOOK_MODELS_MAX), g_notebook_open_owner);
    }
    if ((model == EMBED_NULL) || (s_model_cell == EMBED_NULL) || (key_bytes > EMBED_SIZEOF(model->key_text)) ||
        (path_bytes > EMBED_SIZEOF(model->path_text)))
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-cells.not-enough-memory-notebook",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    *model = (CliNotebookModel){0};
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &model->messages, model->message_slots,
               CLI_NOTEBOOK_MESSAGES_SHIFT);
    model->message_wake = (Wake)WAKE_INIT;
    model->reserved = 1;
    memor.cpy(&(MemoriaCfg){.dst = model->key_text, .src = args->key, .bytes = key_bytes});
    memor.cpy(&(MemoriaCfg){.dst = model->path_text, .src = args->path, .bytes = path_bytes});
    model->key = model->key_text;
    model->path = model->path_text;
    model->focused = CLI_NOTEBOOK_NONE;
    model->menu_cell = CLI_NOTEBOOK_NONE;
    model->next_serial = 1u;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                  .offset = CLI_NOTEBOOK_MODEL_AT(s_models),
                                                                  .src = &model,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookModel *)});
    s_models += 1u;
    model->root = EMBED_CALL(tree_read, NotebookCellsCtx, .model = model, .text = args->text, .size = args->size,
                             .out = args->err_msg);
    const int read = (model->root != JSON_NONE) && EMBED_CALL(kernel_read, NotebookCellsCtx, .model = model) &&
                     EMBED_CALL(cells_read, NotebookCellsCtx, .model = model);
    if (!read)
    {
        if (model->root != JSON_NONE)
        {
            command_line_message_put(&(MessageCfg){.id = "notebook-cells.not-enough-memory-notebook",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){args->path},
                                                   .count = 1u});
        }
        EMBED_CALL(model_emptied, NotebookCellsCtx, .model = model);
        cli_notebook_model_forgotten(&(CliNotebookModelCtx){.model = model});
        return 0;
    }
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = 0u);
    EMBED_CALL(cli_notebook_model_internal.stale_settled, CliNotebookModelCtx, .model = model);
    return 1;
}

void cli_notebook_model_close(const CliNotebookCellsOpenCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        return;
    }
    if (model->focused != CLI_NOTEBOOK_NONE)
    {
        char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
        EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = model->focused,
                   .output = CLI_NOTEBOOK_NONE, .out = key);
        EMBED_CALL(view_table.close, ViewCfg, .key = key);
    }
    // a thread stops the kernel, and the place of the model stays until that job ends
    const int stays = cli_notebook_kernel_closes(&(CliNotebookModelCtx){.model = model});
    EMBED_CALL(model_emptied, NotebookCellsCtx, .model = model);
    if (!stays)
    {
        cli_notebook_model_forgotten(&(CliNotebookModelCtx){.model = model});
    }
}

// The place a cell's source goes in the save's tree: the tree and the cell's node
typedef struct
{
    Json *json;
    unsigned int node;
} CellsSourceWritten;

// the text the document gives set as the source of the cell's node
static void cells_source_written(const EachTextLengthCfg *args)
{
    const CellsSourceWritten *const source = (const CellsSourceWritten *)args->context;
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = source->json, .object = source->node,
               .name = "source",
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                   .json = source->json, .text = args->text, .length = args->length));
}

// The call writes the cell `cell` of the model into the tree `json` of the save, as a notebook stores it. Its node,
// or JSON_NONE where the tree or the cells cannot meet it
EMBED_INLINE unsigned int cell_written(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    Json *const json = args->json_out;
    CliNotebookCell cell_read;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell_read,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    const CliNotebookCell *const cell = &cell_read;
    const unsigned int node =
        (cell->origin != JSON_NONE)
            ? EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .node = cell->origin, .to = json,
                         .from = &model->json)
            : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_OBJECT);
    if (cell->origin == JSON_NONE)
    {
        EMBED_CALL(
            json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = node, .name = "metadata",
            .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_OBJECT));
        // Format 4.5 and later needs an id on each cell. A new cell takes eight hex digits of the system's randomness,
        // as Jupyter gives one. A system that gives none leaves the cell with no id
        unsigned char random[4];
        if (EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = random,
                       .size = EMBED_SIZEOF(random)))
        {
            char id[(EMBED_SIZEOF(random) * 2u) + 1u];
            VerbaLinea id_line = {id, EMBED_SIZEOF(id), 0ULL};
            for (unsigned int at = 0u; at < EMBED_SIZEOF(random); at += 1u)
            {
                mmgr_line_ch(&id_line, "0123456789abcdef"[random[at] >> 4u]);
                mmgr_line_ch(&id_line, "0123456789abcdef"[random[at] & 15u]);
            }
            (void)mmgr_line_finish(&id_line);
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = node,
                       .name = "id",
                       .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                           .json = json, .text = id, .length = id_line.at));
        }
    }
    const char *const type_name = (cell->type == CLI_NOTEBOOK_MARKDOWN) ? "markdown"
                                  : (cell->type == CLI_NOTEBOOK_RAW)    ? "raw"
                                                                        : "code";
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = node, .name = "cell_type",
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = json,
                                   .text = type_name,
                                   .length = cellul.len(&(CatenaFinitaCfg){.src = type_name, .cap = 16ULL})));
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    CellsSourceWritten source = {json, node};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = cells_source_written,
                    .context = &source))
    {
        EMBED_CALL(cells_source_written, EachTextLengthCfg, .context = &source, .text = "", .length = 0ULL);
    }
    if (cell->type != CLI_NOTEBOOK_CODE)
    {
        EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = json, .object = node,
                   .name = "outputs");
        EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = json, .object = node,
                   .name = "execution_count");
        return json->full ? JSON_NONE : node;
    }
    const unsigned int outputs =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_ARRAY);
    for (unsigned int at = 0u; at < cell->outputs; at += 1u)
    {
        CliNotebookOutput output;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->outputs_cell,
                                .offset = CLI_NOTEBOOK_OUTPUT_AT(cell->output_first + at),
                                .dst = &output,
                                .bytes = EMBED_SIZEOF(CliNotebookOutput)});
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        // the output's JSON read out of the texts the save copied out of their cell
        const unsigned int read = EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg,
                                             .json = json, .text = args->text + output.json, .size = output.json_length,
                                             .tokens = args->token, .tokens_max = args->tokens, .err_msg = &err_msg);
        if (read != JSON_NONE)
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = json, .array = outputs, .value = read);
        }
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = node, .name = "outputs",
               .value = outputs);
    char count[16];
    VerbaLinea count_line = {count, EMBED_SIZEOF(count), 0ULL};
    mmgr_line_decimal(&count_line, cell->count, 1u);
    EMBED_CALL(
        json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = node, .name = "execution_count",
        .value = (cell->count != CLI_NOTEBOOK_NONE)
                     ? EMBED_CALL(json_tree_text_length_type.json_number_init, JsonTreeTextLengthTypeCfg, .json = json,
                                  .text = count, .length = count_line.at)
                     : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_NULL));
    return json->full ? JSON_NONE : node;
}

// the kernel picked written into the metadata of the save's tree's root `node` as a notebook's kernelspec
EMBED_INLINE void kernelspec_written(const NotebookCellsCtx *args)
{
    const CliNotebookModel *const model = args->model;
    Json *const json = args->json_out;
    unsigned int metadata =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = json, .node = args->node, .name = "metadata");
    if (metadata == JSON_NONE)
    {
        metadata = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = args->node,
                   .name = "metadata", .value = metadata);
    }
    const unsigned int spec =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_OBJECT);
    const char *const field[3] = {"display_name", "language", "name"};
    const char *const value[3] = {model->kernel_display, model->kernel_language, model->kernel_name};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(
            json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = spec, .name = field[at],
            .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = json,
                                .text = value[at],
                                .length = cellul.len(&(CatenaFinitaCfg){.src = value[at], .cap = NAME_MAX_LEN})));
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = metadata,
               .name = "kernelspec", .value = spec);
}

int cli_notebook_model_save(const CliNotebookCellsSaveCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-cells.no-notebook-open-under",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    // The call copies the texts of the outputs out of their cell for the save. It sizes the tree of the save to the
    // tree that it read, the sources as they are and the texts of the outputs
    char *const texts = g_platform_guard->temporary_buf_alloc(model->output_used + 1ULL, g_notebook_open_owner);
    if (texts == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-cells.not-enough-memory-notebook-2",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"full"},
                                               .values = (const char *const[]){args->full},
                                               .count = 1u});
        return 0;
    }
    if (model->output_used != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = model->text_cell, .offset = 0ULL, .dst = texts, .bytes = model->output_used});
    }
    texts[model->output_used] = '\0';
    unsigned int nodes = 0u;
    unsigned long long text = 0ULL;
    EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = &model->json, .node = model->root,
               .nodes_pointer = &nodes, .text_u64s = &text);
    unsigned int tokens = 1u;
    for (unsigned int at = 0u; at < model->outputs; at += 1u)
    {
        CliNotebookOutput output;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->outputs_cell,
                                                                     .offset = CLI_NOTEBOOK_OUTPUT_AT(at),
                                                                     .dst = &output,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookOutput)});
        const unsigned int counted =
            EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = texts + output.json,
                       .size = output.json_length, .out = EMBED_NULL);
        tokens = (counted > tokens) ? counted : tokens;
        nodes += counted;
    }
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        CliNotebookCell cell;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                     .dst = &cell,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        text += (4ULL * CELLS_MESSAGE_TEXT) + (3ULL * cell.lines * ERR_MSG_MAX_LEN);
    }
    nodes += (CELLS_NODES_LINE * (model->cells + 1u)) + CELLS_NODES_MORE;
    text += model->output_used + CELLS_TEXT_MORE + (3ULL * NAME_MAX_LEN);
    Json json = {0};
    CfgJsonToken *const token = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens * EMBED_SIZEOF(CfgJsonToken), g_notebook_open_owner);
    if ((token == EMBED_NULL) || !EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &json,
                                             .nodes_max = nodes, .text_max = text, .owner = g_notebook_open_owner))
    {
        g_platform_guard->buf_release(token, g_notebook_open_owner);
        g_platform_guard->buf_release(texts, g_notebook_open_owner);
        command_line_message_put(&(MessageCfg){.id = "notebook-cells.not-enough-memory-notebook-2",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"full"},
                                               .values = (const char *const[]){args->full},
                                               .count = 1u});
        return 0;
    }
    const unsigned int root = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .node = model->root,
                                         .to = &json, .from = &model->json);
    const unsigned int cells =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_ARRAY);
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        const unsigned int written = EMBED_CALL(cell_written, NotebookCellsCtx, .model = model, .cell = at,
                                                .json_out = &json, .token = token, .tokens = tokens, .text = texts);
        if (written != JSON_NONE)
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = &json, .array = cells, .value = written);
        }
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = root, .name = "cells",
               .value = cells);
    if (model->kernel_name[0] != '\0')
    {
        EMBED_CALL(kernelspec_written, NotebookCellsCtx, .model = model, .json_out = &json, .node = root);
    }
    g_platform_guard->buf_release(token, g_notebook_open_owner);
    g_platform_guard->buf_release(texts, g_notebook_open_owner);
    // the file's text, Jupyter's lines a line end and a level's space past the tree's one line each
    const unsigned long long capacity =
        (2ULL * EMBED_CALL(json_tree_node_out.json_pretty_capacity, JsonTreeNodeOutCfg, .json_read = &json,
                           .node = root, .out = EMBED_NULL, .indent = 1u, .sorted = 0)) +
        (4ULL * json.used) + CELLS_TEXT_MORE;
    char *const file = json.full ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(capacity, g_notebook_open_owner);
    int saved = 0;
    if (file != EMBED_NULL)
    {
        VerbaLinea out = {file, capacity, 0ULL};
        EMBED_CALL(cli_notebook_path_book.write, CliNotebookPathBookCfg, .path = model->path, .json = &json,
                   .book = root, .out = &out);
        const FilePiece piece = {file, out.at};
        saved = mmgr_line_ok(&out) &&
                ((args->each != EMBED_NULL) || EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx,
                                                          .path = args->full, .count = 1u, .pieces = &piece));
        if (saved && (args->each != EMBED_NULL))
        {
            args->each(&(EachTextLengthCfg){.context = args->context, .text = file, .length = out.at});
        }
    }
    g_platform_guard->buf_release(file, g_notebook_open_owner);
    g_platform_guard->buf_release(json.node, g_notebook_open_owner);
    if (!saved)
    {
        command_line_message_put(&(MessageCfg){.id = "view-serve.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"full"},
                                               .values = (const char *const[]){args->full},
                                               .count = 1u});
        return 0;
    }
    model->dirty = 0;
    return 1;
}

int cli_notebook_model_is_open(const CliNotebookCellsOpenCfg *args)
{
    return EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key) != EMBED_NULL;
}

int cli_notebook_model_dirty(const CliNotebookCellsSaveCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    return (model != EMBED_NULL) && model->dirty;
}

void cli_notebook_model_begin(const CliNotebookCellsStepCfg *args)
{
    s_woken = args->woken;
}

// the cell whose run `id` answers, CLI_NOTEBOOK_NONE for none
EMBED_INLINE unsigned int cell_answered(const NotebookCellsCtx *args)
{
    CliNotebookCell cell;
    for (unsigned int at = 0u; (args->name[0] != '\0') && (at < args->model->cells); at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                     .dst = &cell,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = cell.run_id, .other = args->name, .cap = KERNEL_ID}))
        {
            return at;
        }
    }
    return CLI_NOTEBOOK_NONE;
}

// The type of a message `name` of the run of a cell: the output types, then one more for each other message of the
// run. CLI_NOTEBOOK_NONE for a message of no run
#define CELLS_INPUT 4u
#define CELLS_CLEAR 5u
#define CELLS_REPLY 6u
EMBED_INLINE unsigned int message_type(const NotebookCellsCtx *args)
{
    static const char *const s_messages[] = {"stream",        "execute_result", "display_data", "error",
                                             "execute_input", "clear_output",   "execute_reply"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_messages) / EMBED_SIZEOF(s_messages[0])); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_messages[at], .cap = 16ULL}))
        {
            return at;
        }
    }
    return CLI_NOTEBOOK_NONE;
}

// the kernel's state a status message's content sets, the state as it was where it sets none known
EMBED_INLINE void status_read(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    const char *const state = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = args->json_read, .node = args->node,
                                         .name = "execution_state", .length_pointer = EMBED_NULL);
    model->state =
        cellul.eq(&(CatenaFinitaCfg){.src = state, .other = "busy", .cap = 16ULL})       ? CLI_NOTEBOOK_KERNEL_BUSY
        : cellul.eq(&(CatenaFinitaCfg){.src = state, .other = "idle", .cap = 16ULL})     ? CLI_NOTEBOOK_KERNEL_IDLE
        : cellul.eq(&(CatenaFinitaCfg){.src = state, .other = "starting", .cap = 16ULL}) ? CLI_NOTEBOOK_KERNEL_STARTING
                                                                                         : model->state;
}

// The call applies one message of `size` bytes of `text` to the model. 1 where it changed it, and 0 where it is of no
// run or of no type that a cell takes. 2 where the run that it answers has no binding yet, and the message stays in
// the ring
EMBED_INLINE unsigned int message_applied(const NotebookCellsCtx *args)
{
    CliNotebookModel *const model = args->model;
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = args->size, .err_msg = &err_msg, .owner = g_notebook_open_owner,
                   .nodes_more = CELLS_MESSAGE_NODES, .text_more = CELLS_MESSAGE_TEXT);
    const char *const type_name = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = &json, .node = root,
                                             .name = "msg_type", .length_pointer = EMBED_NULL);
    const char *const parent = EMBED_CALL(string_of, NotebookCellsCtx, .json_read = &json, .node = root,
                                          .name = "parent", .length_pointer = EMBED_NULL);
    const unsigned int content =
        EMBED_CALL(member_of, NotebookCellsCtx, .json_read = &json, .node = root, .name = "content");
    const unsigned int type = EMBED_CALL(message_type, NotebookCellsCtx, .name = type_name);
    const unsigned int cell = EMBED_CALL(cell_answered, NotebookCellsCtx, .model = model, .name = parent);
    unsigned int applied = 0u;
    if (cellul.eq(&(CatenaFinitaCfg){.src = type_name, .other = "status", .cap = 16ULL}))
    {
        EMBED_CALL(status_read, NotebookCellsCtx, .model = model, .json_read = &json, .node = content);
        // The kernel goes idle for a request after it publishes each of its outputs on IOPub (the Jupyter protocol,
        // "Kernel status"). The reply comes on the shell channel, in no order with them. Thus the idle of its request
        // ends a cell's run, and the cell stays bound for a reply or an output that comes after
        if ((cell != CLI_NOTEBOOK_NONE) && (model->state == CLI_NOTEBOOK_KERNEL_IDLE))
        {
            CliNotebookCell one;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                         .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                         .dst = &one,
                                                                         .bytes = EMBED_SIZEOF(CliNotebookCell)});
            one.running = 0;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                          .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                          .src = &one,
                                                                          .bytes = EMBED_SIZEOF(CliNotebookCell)});
        }
        applied = 1u;
    }
    else if ((type != CLI_NOTEBOOK_NONE) && (cell == CLI_NOTEBOOK_NONE))
    {
        applied = (parent[0] != '\0') ? 2u : 0u;
    }
    else if (type == CELLS_INPUT)
    {
        CliNotebookCell one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        one.count =
            EMBED_CALL(number_of, NotebookCellsCtx, .json_read = &json, .node = content, .name = "execution_count");
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                      .src = &one,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
        applied = 1u;
    }
    else if (type == CELLS_CLEAR)
    {
        EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model, .cell = cell);
        applied = 1u;
    }
    else if (type == CELLS_REPLY)
    {
        const unsigned int count =
            EMBED_CALL(number_of, NotebookCellsCtx, .json_read = &json, .node = content, .name = "execution_count");
        CliNotebookCell one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        one.count = (count != CLI_NOTEBOOK_NONE) ? count : one.count;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(cell),
                                                                      .src = &one,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
        applied = 1u;
    }
    else if (type != CLI_NOTEBOOK_NONE)
    {
        // an output's content becomes the output a notebook stores, its type put into it and its transient data let go
        const char *const output_type = (type == CLI_NOTEBOOK_STREAM)   ? "stream"
                                        : (type == CLI_NOTEBOOK_RESULT) ? "execute_result"
                                        : (type == CLI_NOTEBOOK_ERROR)  ? "error"
                                                                        : "display_data";
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = content,
                   .name = "output_type",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = &json, .text = output_type,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = output_type, .cap = 16ULL})));
        EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = &json, .object = content,
                   .name = "transient");
        (void)EMBED_CALL(node_output_put, NotebookCellsCtx, .model = model, .json_read = &json, .node = content,
                         .cell = cell, .type = type);
        applied = 1u;
    }
    if ((applied == 1u) && (cell != CLI_NOTEBOOK_NONE))
    {
        EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = cell);
    }
    g_platform_guard->buf_release(json.node, g_notebook_open_owner);
    return applied;
}

int cli_notebook_model_step(const CliNotebookCellsStepCfg *args)
{
    (void)args;
    int changed = cli_notebook_kernel_landed();
    for (unsigned int place = 0u; place < s_models; place += 1u)
    {
        CliNotebookModel *model = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_model_cell,
                                                                     .offset = CLI_NOTEBOOK_MODEL_AT(place),
                                                                     .dst = &model,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookModel *)});
        if (model->job)
        {
            // the messages of a kernel that stops, or that starts, are of no run of a cell
            EMBED_CALL(messages_dropped, NotebookCellsCtx, .model = model);
            continue;
        }
        // the messages that the last step kept, read into a cell of this call and their store emptied
        const unsigned long long used = model->ring_used;
        unsigned char *const ring =
            (used != 0ULL) ? g_platform_guard->temporary_buf_alloc(used, g_notebook_open_owner) : EMBED_NULL;
        if (ring != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = model->ring_cell, .offset = 0ULL, .dst = ring, .bytes = (embed_word)used});
            model->ring_used = 0ULL;
        }
        int ran = 0;
        for (unsigned long long at = 0ULL; (ring != EMBED_NULL) && (at + EMBED_SIZEOF(unsigned long long) <= used);)
        {
            unsigned long long size = 0ULL;
            memor.cpy(&(MemoriaCfg){.dst = &size, .src = ring + at, .bytes = EMBED_SIZEOF(size)});
            const char *const message = (const char *)(ring + at + EMBED_SIZEOF(size));
            const unsigned int applied =
                EMBED_CALL(message_applied, NotebookCellsCtx, .model = model, .text = message, .size = size);
            if (applied == 2u)
            {
                (void)EMBED_CALL(ring_put, NotebookCellsCtx, .model = model, .text = message, .size = size);
            }
            ran = ran || (applied == 1u);
            at += EMBED_SIZEOF(size) + size;
        }
        g_platform_guard->buf_release(ring, g_notebook_open_owner);
        // then each message that the receiver pushed since, in the order of its ticket
        for (const CarcerMovableEntry *cell = EMBED_CALL(message_taken, NotebookCellsCtx, .model = model);
             cell != EMBED_NULL; cell = EMBED_CALL(message_taken, NotebookCellsCtx, .model = model))
        {
            unsigned long long size = 0ULL;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &size, .bytes = EMBED_SIZEOF(size)});
            char *const message =
                g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_notebook_open_owner);
            if (message != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = cell, .offset = EMBED_SIZEOF(size), .dst = message, .bytes = (embed_word)size});
                const unsigned int applied =
                    EMBED_CALL(message_applied, NotebookCellsCtx, .model = model, .text = message, .size = size);
                if (applied == 2u)
                {
                    (void)EMBED_CALL(ring_put, NotebookCellsCtx, .model = model, .text = message, .size = size);
                }
                ran = ran || (applied == 1u);
            }
            g_platform_guard->buf_release(message, g_notebook_open_owner);
            (void)g_platform_guard->movable_buf_release(cell, g_notebook_open_owner);
        }
        if (ran)
        {
            EMBED_CALL(cli_notebook_model_internal.stale_settled, CliNotebookModelCtx, .model = model);
        }
        changed = changed || ran;
    }
    return changed;
}
