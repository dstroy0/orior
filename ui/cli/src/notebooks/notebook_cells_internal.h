// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_cells_internal.h: what notebook_cells.c, notebook_cells_rows.c, notebook_edit.c and notebook_kernel.c share.
// That is the model of an open notebook, found by its key, and the settle step that every change of it runs
#ifndef NOTEBOOK_CELLS_INTERNAL_H
#define NOTEBOOK_CELLS_INTERNAL_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/jupyter/jupyter.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "notebook_cells.h"

typedef struct CliNotebookModelCtx CliNotebookModelCtx;

// an output's types: a stream, a run's value, data displayed, and an error
#define CLI_NOTEBOOK_STREAM 0u
#define CLI_NOTEBOOK_RESULT 1u
#define CLI_NOTEBOOK_DISPLAY 2u
#define CLI_NOTEBOOK_ERROR 3u
// a kernel's states: none, at its start, idle, and at work
#define CLI_NOTEBOOK_KERNEL_NONE 0u
#define CLI_NOTEBOOK_KERNEL_STARTING 1u
#define CLI_NOTEBOOK_KERNEL_IDLE 2u
#define CLI_NOTEBOOK_KERNEL_BUSY 3u
// the bytes a cell's or an output's document key takes past the model's key: `#`, two numbers of ten digits, `.`, and
// the end
#define CLI_NOTEBOOK_KEY_MORE 24u

// the places of the ring of the messages of a notebook's kernel as a shift, also the max messages in flight
#define CLI_NOTEBOOK_MESSAGES_SHIFT 8u

// A cell of a model: the serial that its document's key holds, and its type. Also its node among the cells of the tree
// read, JSON_NONE for one added. Also its source's lines, its outputs' place among the model's and how many, and
// the rows its outputs take. Also its run count, CLI_NOTEBOOK_NONE before one, and the clock of its last edit, of its
// first and of its last run, 0 for none. Also whether it runs, failed and is out of date. Also its turn among the cells
// that wait for the kernel, 0 for none, and the id that its run's messages answer, empty for none
typedef struct
{
    unsigned int serial;
    unsigned int type;
    unsigned int origin;
    unsigned int lines;
    unsigned int output_first;
    unsigned int outputs;
    unsigned int output_rows;
    unsigned int count;
    unsigned int edited;
    unsigned int first_run;
    unsigned int last_run;
    int running;
    int failed;
    int stale;
    unsigned int queued;
    char run_id[KERNEL_ID];
} CliNotebookCell;

// An output: the serial that its document's key holds, its type, whether it is a stream written to stderr, and its
// lines. Also the rows it takes, the rows before it among its cell's outputs, and whether the code displays it whole
// past its cut. Also whether its text ends a line, which its document leaves off. Also its JSON as a notebook stores
// it, where it starts among the model's output texts, and its bytes
typedef struct
{
    unsigned int serial;
    unsigned int type;
    int stderr_stream;
    unsigned int lines;
    unsigned int rows;
    unsigned int row;
    int whole;
    int line_ended;
    unsigned long long json;
    unsigned long long json_length;
} CliNotebookOutput;

// A cell deleted after it ran: the clocks of its first and its last run, for the cells that stand on it
typedef struct
{
    unsigned int first_run;
    unsigned int last_run;
} CliNotebookGone;

// the max bytes of the sentence last asked of a model, with its end
#define CLI_NOTEBOOK_SENTENCE 4096u

// the least bytes the ring of a model's kernel messages holds once a message comes
#define CLI_NOTEBOOK_RING_LEAST 16384u

// the notebooks open as models at once, at max, and the place in the models' cell of the model `at_`
#define CLI_NOTEBOOK_MODELS_MAX 64u
#define CLI_NOTEBOOK_MODEL_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliNotebookModel *))

// A notebook open as a model, in one cell of its own with its key and its path after it. Its place stays fixed while it
// stands open, and the kernel's receiver gets it as its context. Also the tree that the code read its file into, and
// the root of it. Also the cells and the row that each starts at, one more than the cells, in one movable cell, with
// the rows' starts from `first_row_at`. Also the outputs, in the order of their cells, in a movable cell, and their
// JSON texts in another.
//
// Also the cells deleted after they ran, in a movable cell. The code reads each movable cell by copy and writes it in
// place. Also the next serial, the clock that its edits and runs count by, the top row, and the rows that the work
// shows. Also the cell under edit and the cell that the code built its menu for, CLI_NOTEBOOK_NONE for none, and
// whether it changed since its save. Also its kernel, the kernel's state, and the kernel's name, display text and
// language, each in the model's own bytes. Also the sentence last asked of it in the model's own bytes, with its bytes.
//
// Also whether a job has its kernel, and the text of the kernel that the job starts, EMBED_NULL for none. Also whether
// the notebook let that kernel go. Also the row of the kernel to start after the job, one more than its place, 0 for
// none, and whether the reader chose that one. Also the last turn given to a cell, and whether the notebook closed.
// A closed one stays in its place until the job ends, because the receiver of the kernel has it as its context.
//
// Also the ring that its kernel's messages wait on. Also the store of the messages that the step keeps: its cell, the
// bytes the messages take, and the bytes it has
typedef struct
{
    int reserved;
    char key_text[PATH_MAX_LEN];
    char path_text[PATH_MAX_LEN];
    const char *key;
    const char *path;
    Json json;
    unsigned int root;
    const CarcerMovableEntry *cells_cell;
    unsigned long long first_row_at;
    unsigned int cells;
    const CarcerMovableEntry *outputs_cell;
    unsigned int outputs;
    const CarcerMovableEntry *text_cell;
    unsigned long long output_used;
    const CarcerMovableEntry *gone_cell;
    unsigned int gone_count;
    unsigned int next_serial;
    unsigned int clock;
    unsigned long long top;
    unsigned int displayed;
    unsigned int focused;
    unsigned int menu_cell;
    int dirty;
    JupyterKernel *kernel;
    int job;
    const char *starting;
    int cancelled;
    unsigned int wanted;
    int wanted_chosen;
    unsigned int queue;
    int closing;
    unsigned int state;
    char kernel_name[NAME_MAX_LEN];
    char kernel_display[NAME_MAX_LEN];
    char kernel_language[NAME_MAX_LEN];
    char sentence[CLI_NOTEBOOK_SENTENCE];
    unsigned long long sentence_length;
    // The messages of the kernel's receiver: a ticket ring of embedded_types over its places, behind its turnstiles.
    // The receiver pushes each message's cell under the next ticket, and the step pops them in order. The wake
    // moves at each pop. `ring_cell` holds the messages that the step keeps for a later step, which the step alone
    // reads and writes
    EmbedTicketRingSlot message_slots[1u << CLI_NOTEBOOK_MESSAGES_SHIFT];
    EmbedTicketRing messages;
    EmbedTurnstiles message_turnstiles;
    embed_atomic_u32 message_ticket;
    embed_u32 message_taken;
    Wake message_wake;
    const CarcerMovableEntry *ring_cell;
    unsigned long long ring_used;
    unsigned long long ring_capacity;
} CliNotebookModel;

// the places in the model's movable cells of the cell `at_`, of the row the cell `at_` starts at, of the output `at_`
// and of the gone cell `at_`
#define CLI_NOTEBOOK_CELL_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliNotebookCell))
#define CLI_NOTEBOOK_FIRST_ROW_AT(model_, at_)                                                                         \
    ((model_)->first_row_at + ((unsigned long long)(at_) * EMBED_SIZEOF(unsigned int)))
#define CLI_NOTEBOOK_OUTPUT_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliNotebookOutput))
#define CLI_NOTEBOOK_GONE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliNotebookGone))

// the model open under `key`, EMBED_NULL for none (notebook_cells.c)
CliNotebookModel *cli_notebook_model_of(const CliNotebookModelCtx *args);
// the model that a model's place stands for, EMBED_NULL past the last, for the step and the kernels (notebook_cells.c)
CliNotebookModel *cli_notebook_model_at(const CliNotebookModelCtx *args);
// the key of the cell `cell`'s document, or of its output `output` where that is not CLI_NOTEBOOK_NONE, written into
// `out`. The size of `out` is for the model's key and CLI_NOTEBOOK_KEY_MORE (notebook_cells.c)
void cli_notebook_model_key(const CliNotebookModelCtx *args);
// the row the cell `cell` starts at
unsigned int cli_notebook_model_first_row(const CliNotebookModelCtx *args);
// the rows that each cell starts at, settled after a cell's rows changed, from the cell `cell` on
// (notebook_cells_rows.c)
void cli_notebook_model_rows_settled(const CliNotebookModelCtx *args);
// every cell's out of date mark, settled after a run, an edit or a deletion (notebook_cells_rows.c)
void cli_notebook_model_stale_settled(const CliNotebookModelCtx *args);
// the source lines of the cell `cell` read again from its document after an edit
void cli_notebook_model_lines_read(const CliNotebookModelCtx *args);
// the outputs of the cell `cell` let go, their documents and their texts, with the cell's failed mark cleared
// (notebook_cells.c)
void cli_notebook_model_outputs_released(const CliNotebookModelCtx *args);
// the rows that the cell's outputs take, settled after the code displayed an output whole. That is each output's rows
// before it among them too (notebook_cells.c)
void cli_notebook_model_outputs_settled(const CliNotebookModelCtx *args);
// the model's kernel name, display text and language, laid from `size` bytes of `text`, each of the three with its end.
// Returns 1, or 0 where the cells cannot meet them (notebook_cells.c)
int cli_notebook_model_kernel_positioned(const CliNotebookModelCtx *args);
// every message that waits in the model's ring, let go (notebook_cells.c)
void cli_notebook_model_ring_cleared(const CliNotebookModelCtx *args);
// the cell `cell`'s document stored with `size` bytes of `text`, and colored by the grammar that its type and the
// kernel's language take. Returns 1, or 0 where the store refused it (notebook_cells.c)
int cli_notebook_model_source_stored(const CliNotebookModelCtx *args);
// the cells laid again for `count` cells, with the cells before `cell` where they stand. Where `count` is one more than
// the cells, a cell of none goes at `cell`. Where it is one fewer, the code takes the cell `cell` out. Returns 1, or 0
// where the cells cannot meet it, with the model as it was (notebook_cells.c)
int cli_notebook_model_cells_positioned(const CliNotebookModelCtx *args);
// the run `id` bound to the cell `cell`, its messages applied to it from the next step
void cli_notebook_model_bound(const CliNotebookModelCtx *args);
// What a kernel sent, pushed on the ring of the model that is its context, and the view's thread woken. Every kernel
// of a notebook starts with this receiver
void cli_notebook_model_received(const KernelRecvCfg *args);
// the view's thread woken, for the step to take the end of a job (notebook_cells.c)
void cli_notebook_model_woken(void);
// the place of a closed model given back, once no kernel has it as its context (notebook_cells.c)
void cli_notebook_model_forgotten(const CliNotebookModelCtx *args);
// The jobs of the kernels that ended taken: a kernel given to its model, or a refusal in a notice. 1 where one ended
// (notebook_kernel.c)
int cli_notebook_kernel_landed(void);
// The kernel of a model that closes stopped by a job. 1 where the model stays in its place until the job ends, and 0
// where it has no kernel (notebook_kernel.c)
int cli_notebook_kernel_closes(const CliNotebookModelCtx *args);

struct CliNotebookModelCtx
{
    const char *key;
    CliNotebookModel *model;
    unsigned int at;
    unsigned int cell;
    unsigned int output;
    unsigned int count;
    const char *id;
    const char *text;
    unsigned long long size;
    char *out;
    CliNotebookCell *cell_out;
    const CliNotebookCell *cell_read;
    CliNotebookOutput *output_out;
    const CliNotebookOutput *output_read;
    CliNotebookGone *gone_out;
};

typedef struct
{
    CliNotebookModel *(*of)(const CliNotebookModelCtx *args);
    CliNotebookModel *(*at)(const CliNotebookModelCtx *args);
    void (*key)(const CliNotebookModelCtx *args);
    unsigned int (*first_row)(const CliNotebookModelCtx *args);
    void (*rows_settled)(const CliNotebookModelCtx *args);
    void (*stale_settled)(const CliNotebookModelCtx *args);
    void (*lines_read)(const CliNotebookModelCtx *args);
    void (*outputs_released)(const CliNotebookModelCtx *args);
    void (*outputs_settled)(const CliNotebookModelCtx *args);
    int (*kernel_positioned)(const CliNotebookModelCtx *args);
    void (*ring_cleared)(const CliNotebookModelCtx *args);
    int (*source_stored)(const CliNotebookModelCtx *args);
    int (*cells_positioned)(const CliNotebookModelCtx *args);
    void (*bound)(const CliNotebookModelCtx *args);
} CliNotebookModelNs;
EMBED_TABLE_LAYOUT(CliNotebookModelNs, of, at, key, first_row, rows_settled, stale_settled, lines_read,
                   outputs_released, outputs_settled, kernel_positioned, ring_cleared, source_stored, cells_positioned,
                   bound);
EMBED_TABLE_STORAGE CliNotebookModelNs cli_notebook_model_internal EMBED_UNUSED = {
    .of = cli_notebook_model_of,
    .at = cli_notebook_model_at,
    .key = cli_notebook_model_key,
    .first_row = cli_notebook_model_first_row,
    .rows_settled = cli_notebook_model_rows_settled,
    .stale_settled = cli_notebook_model_stale_settled,
    .lines_read = cli_notebook_model_lines_read,
    .outputs_released = cli_notebook_model_outputs_released,
    .outputs_settled = cli_notebook_model_outputs_settled,
    .kernel_positioned = cli_notebook_model_kernel_positioned,
    .ring_cleared = cli_notebook_model_ring_cleared,
    .source_stored = cli_notebook_model_source_stored,
    .cells_positioned = cli_notebook_model_cells_positioned,
    .bound = cli_notebook_model_bound,
};

#endif
