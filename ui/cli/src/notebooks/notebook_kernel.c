// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_kernel.c: the kernel of an open notebook. The code reads the machine's kernels once from Jupyter's specs
// into one cell, a row each, with their texts after the rows. It starts the kernel with the notebook receiver and the
// model as its context. It runs cells on the kernel and binds them to the ids that their messages answer. It also
// interrupts, restarts and stops the kernel.
//
// A kernel can take seconds to start and to stop. A thread does both, one job for a model at a time, and the step takes
// its end. The cells that run in the meantime wait for the kernel
#include "notebook_kernel.h"

#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "notebook_cells_internal.h"
#include "notebook_edit.h"

// the bytes that the specs go into at first, and the max times that the code writes them again into twice as many. Also
// the milliseconds that a kernel has to stop before the code ends its process
#define KERNEL_SPECS_BYTES (1ULL << 20u)
#define KERNEL_SPECS_TRIES 4u
#define KERNEL_STOP_MS 2000ULL

// the kernels the machine has, a row each in one movable cell read out by copy, how many, and whether the code read
// them
static const CarcerMovableEntry *s_kernel_cell;
static unsigned int s_kernels;
static int s_kernels_read;

typedef struct
{
    CliNotebookModel *model;
    const char *name;
    unsigned int at;
    unsigned int cell;
    VerbaLinea *err_msg;
} NotebookKernelCtx;

// `text` written after the line's text and posted as a notice, failed where `at` is 1
EMBED_INLINE void notice_posted(const NotebookKernelCtx *args)
{
    char sentence[ERR_MSG_MAX_LEN];
    VerbaLinea line = {sentence, EMBED_SIZEOF(sentence), 0ULL};
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = sentence, .failed = args->at == 1u});
}

// the specs that Jupyter writes, into a cell sized to them. The code takes a new cell twice as large while they do not
// fit, and reads them into the kernels' cell
EMBED_INLINE void kernels_read(const NotebookKernelCtx *args)
{
    (void)args;
    if (s_kernels_read)
    {
        return;
    }
    s_kernels_read = 1;
    unsigned long long bytes = KERNEL_SPECS_BYTES;
    char *specs = EMBED_NULL;
    VerbaLinea out = {EMBED_NULL, 0ULL, 0ULL};
    for (unsigned int tried = 0u; tried < KERNEL_SPECS_TRIES; tried += 1u)
    {
        specs = g_platform_guard->temporary_buf_alloc(bytes, g_notebook_open_owner);
        if (specs == EMBED_NULL)
        {
            return;
        }
        out = (VerbaLinea){specs, bytes, 0ULL};
        EMBED_CALL(jupyter_out.specs_write, JupyterOutCfg, .out = &out);
        if (mmgr_line_ok(&out))
        {
            break;
        }
        g_platform_guard->buf_release(specs, g_notebook_open_owner);
        specs = EMBED_NULL;
        bytes *= 2ULL;
    }
    if (specs == EMBED_NULL)
    {
        return;
    }
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = specs, .size = out.at, .err_msg = &err_msg,
                                         .owner = g_notebook_open_owner, .nodes_more = 0u, .text_more = 0ULL);
    g_platform_guard->buf_release(specs, g_notebook_open_owner);
    const unsigned int count = (root != JSON_NONE) ? json.node[root].count : 0u;
    static const char *const s_fields[4] = {"name", "display_name", "language", "install"};
    // the rows positioned in a cell of this call, each text cut to its field, then written once into the kernels' cell
    CliNotebookKernelRow *const positioned =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                            (unsigned long long)count * EMBED_SIZEOF(CliNotebookKernelRow), g_notebook_open_owner)
                      : EMBED_NULL;
    unsigned int at = 0u;
    for (unsigned int spec = (positioned != EMBED_NULL) ? json.node[root].first : JSON_NONE; spec != JSON_NONE;
         spec = json.node[spec].next)
    {
        CliNotebookKernelRow *const row = &positioned[at];
        memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = EMBED_SIZEOF(*row)});
        char *const field_text[4] = {row->name, row->display, row->language, row->install};
        const unsigned long long field_max[4] = {EMBED_SIZEOF(row->name), EMBED_SIZEOF(row->display),
                                                 EMBED_SIZEOF(row->language), EMBED_SIZEOF(row->install)};
        for (unsigned int field = 0u; field < 4u; field += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const value =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = spec, .name = s_fields[field]),
                           .length_pointer = &length);
            if (value == EMBED_NULL)
            {
                continue;
            }
            VerbaLinea line = {field_text[field], field_max[field], 0ULL};
            mmgr_line_put_max(&line, value, (length < field_max[field]) ? length : field_max[field] - 1ULL);
            (void)mmgr_line_finish(&line);
            row->lacks = (field == 3u) ? 1 : row->lacks;
        }
        at += 1u;
    }
    s_kernel_cell = (at != 0u) ? g_platform_guard->movable_buf_alloc(
                                     (unsigned long long)at * EMBED_SIZEOF(CliNotebookKernelRow), g_notebook_open_owner)
                               : EMBED_NULL;
    s_kernels = (s_kernel_cell != EMBED_NULL) ? at : 0u;
    if (s_kernel_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_kernel_cell,
                                .offset = 0u,
                                .src = positioned,
                                .bytes = (unsigned long long)at * EMBED_SIZEOF(*positioned)});
    }
    g_platform_guard->buf_release(positioned, g_notebook_open_owner);
    g_platform_guard->buf_release(json.node, g_notebook_open_owner);
}

// the kernel row `name`, else the first of the model's language that lacks nothing: its place, CLI_NOTEBOOK_NONE for
// none
EMBED_INLINE unsigned int kernel_found(const NotebookKernelCtx *args)
{
    EMBED_CALL(kernels_read, NotebookKernelCtx, .model = args->model);
    for (unsigned int at = 0u; (args->name[0] != '\0') && (at < s_kernels); at += 1u)
    {
        CliNotebookKernelRow row = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_kernel_cell,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(row),
                                .dst = &row,
                                .bytes = EMBED_SIZEOF(row)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = row.name, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    for (unsigned int at = 0u; at < s_kernels; at += 1u)
    {
        CliNotebookKernelRow row = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_kernel_cell,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(row),
                                .dst = &row,
                                .bytes = EMBED_SIZEOF(row)});
        if (!row.lacks && cellul.eq(&(CatenaFinitaCfg){
                              .src = row.language, .other = args->model->kernel_language, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return CLI_NOTEBOOK_NONE;
}

// Every cell of the model marked as not in a run, its run unbound, and the messages that wait for them let go. The
// cells that wait for the kernel stay in their runs where `at` is 0
EMBED_INLINE void runs_ended(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        CliNotebookCell cell;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                     .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                     .dst = &cell,
                                                                     .bytes = EMBED_SIZEOF(CliNotebookCell)});
        if ((cell.queued != 0u) && (args->at == 0u))
        {
            continue;
        }
        cell.running = 0;
        cell.queued = 0u;
        cell.run_id[0] = '\0';
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
    }
    EMBED_CALL(cli_notebook_model_internal.ring_cleared, CliNotebookModelCtx, .model = model);
}

// ---- the jobs of the kernels ----

// The jobs out at once: a stop for each kernel that can run, and as many starts
#define KERNEL_JOBS (2u * KERNELS_MAX)

// One job of a kernel, which a thread of the jobs' ring runs for `model`. It stops `old` and lets it go, where that is
// not EMBED_NULL. Then, with `starts`, it starts the kernel of `row` in `folder` into `kernel`, with why not in `why`.
// The spec of the kernel is in the movable cell `spec`. The thread alone has the record until `ended` is 1.
//
// `forced` tells that the code had to end the process of the old kernel, and `posts` that the step gives a notice of
// that. `chosen` tells that the reader chose the kernel, and the notebook then records it
typedef struct
{
    CliNotebookModel *model;
    Thread thread;
    embed_atomic_u32 ended;
    JupyterKernel *old;
    int starts;
    int posts;
    int chosen;
    const CarcerMovableEntry *spec;
    CliNotebookKernelRow row;
    char folder[PATH_MAX_LEN];
    JupyterKernel *kernel;
    int forced;
    char why[ERR_MSG_MAX_LEN];
} KernelJob;

static KernelJob s_kernel_jobs[KERNEL_JOBS];

// the old kernel stopped, then the new one started, as the job tells. The run holds a pass of the pool
static void kernel_job_run(void *context)
{
    KernelJob *const job = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    VerbaLinea err_msg = {job->why, EMBED_SIZEOF(job->why), 0ULL};
    if (job->old != EMBED_NULL)
    {
        job->forced = EMBED_CALL(jupyter_err_msg.stop, JupyterErrMsgCfg, .kernel = job->old, .wait = KERNEL_STOP_MS,
                                 .err_msg = &err_msg);
        EMBED_CALL(jupyter_err_msg_kernel_file.free, JupyterErrMsgKernelFileCfg, .kernel = job->old,
                   .err_msg = &err_msg);
        err_msg.at = 0ULL;
    }
    if (job->starts)
    {
        KernelSpec *const spec = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(KernelSpec), g_notebook_open_owner);
        if (spec != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = job->spec, .offset = 0ULL, .dst = spec, .bytes = EMBED_SIZEOF(*spec)});
            job->kernel = EMBED_CALL(jupyter_spec.start, JupyterSpecCfg, .spec_read = spec, .folder = job->folder,
                                     .recv = cli_notebook_model_received, .context = job->model, .err_msg = &err_msg);
        }
        g_platform_guard->buf_release(spec, g_notebook_open_owner);
    }
    (void)mmgr_line_finish(&err_msg);
    EMBED_ATOMIC_STORE(&job->ended, 1u);
    cli_notebook_model_woken();
    platform_pool_pass_left(&pass);
}

// a record of a job that is not out, all zero, EMBED_NULL where each is out
static KernelJob *kernel_job_free(void)
{
    KernelJob *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < KERNEL_JOBS); at += 1u)
    {
        found = (s_kernel_jobs[at].model == EMBED_NULL) ? &s_kernel_jobs[at] : EMBED_NULL;
    }
    if (found != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = found, .val = 0, .bytes = EMBED_SIZEOF(*found)});
    }
    return found;
}

// the job `job` given to a thread. It takes the kernel of the model, and the step drops the messages of that kernel
// from here on. Where the jobs' ring cannot start a thread, this call runs the job
static void kernel_job_begun(KernelJob *job, CliNotebookModel *model)
{
    job->model = model;
    job->old = model->kernel;
    model->kernel = EMBED_NULL;
    model->job = 1;
    model->cancelled = 0;
    model->wanted = 0u;
    model->state = job->starts ? CLI_NOTEBOOK_KERNEL_STARTING : CLI_NOTEBOOK_KERNEL_NONE;
    model->starting = EMBED_NULL;
    if (job->starts)
    {
        model->starting = (job->row.display[0] != '\0') ? job->row.display : job->row.name;
    }
    EMBED_CALL(runs_ended, NotebookKernelCtx, .model = model, .at = 0u);
    job->thread = (Thread){kernel_job_run, job, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &job->thread))
    {
        kernel_job_run(job);
    }
}

// The kernel of the model stopped by a job, with a notice where `at` is 1 and the code had to end its process. 1, or 0
// where each job is out
EMBED_INLINE int kernel_stopped(const NotebookKernelCtx *args)
{
    KernelJob *const job = kernel_job_free();
    if (job == EMBED_NULL)
    {
        return 0;
    }
    job->posts = args->at == 1u;
    kernel_job_begun(job, args->model);
    return 1;
}

// The kernel row `at` started by a job for the model, in the folder of its file. The job first stops the kernel that
// the model runs. The model's context goes to its receiver. `cell` is 1 where the reader chose the kernel. 1, or 0
// with why written
EMBED_INLINE int kernel_started(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    CliNotebookKernelRow row = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_kernel_cell,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(row),
                            .dst = &row,
                            .bytes = EMBED_SIZEOF(row)});
    KernelSpec *const spec = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(KernelSpec), g_notebook_open_owner);
    // the thread reads the spec out of a cell that the step gives back
    const CarcerMovableEntry *const spec_cell =
        ((spec != EMBED_NULL) && EMBED_CALL(jupyter_name.spec_by_name, JupyterNameCfg, .name = row.name, .spec = spec))
            ? g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(*spec), g_notebook_open_owner)
            : EMBED_NULL;
    if (spec_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = spec_cell, .offset = 0ULL, .src = spec, .bytes = EMBED_SIZEOF(*spec)});
    }
    g_platform_guard->buf_release(spec, g_notebook_open_owner);
    if (spec_cell == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-kernel.no-kernel-s-spec",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){row.name},
                                               .count = 1u});
        return 0;
    }
    KernelJob *const job = kernel_job_free();
    if (job == EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(spec_cell, g_notebook_open_owner);
        mmgr_line_put(args->err_msg, command_line_message("jupyter.no-more-kernels-run"));
        return 0;
    }
    // the folder: the path up to its last part, the working folder where it has none
    VerbaLinea folder_line = {job->folder, EMBED_SIZEOF(job->folder), 0ULL};
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = model->path, .cap = PATH_MAX_LEN});
    unsigned long long cut = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        cut = ((model->path[at] == '/') || (model->path[at] == '\\')) ? at : cut;
    }
    if (cut != 0ULL)
    {
        mmgr_line_put_n(&folder_line, model->path, cut);
    }
    else
    {
        mmgr_line_ch(&folder_line, '.');
    }
    (void)mmgr_line_finish(&folder_line);
    job->starts = 1;
    job->chosen = args->cell == 1u;
    job->spec = spec_cell;
    job->row = row;
    kernel_job_begun(job, model);
    return 1;
}

// The kernel that the notebook records, else the first of its language that lacks nothing: its place, or
// CLI_NOTEBOOK_NONE with why written and posted
EMBED_INLINE unsigned int kernel_known(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    const unsigned int found = EMBED_CALL(kernel_found, NotebookKernelCtx, .model = model, .name = model->kernel_name);
    if (found == CLI_NOTEBOOK_NONE)
    {
        const unsigned long long said = args->err_msg->at;
        command_line_message_put(&(MessageCfg){.id = "notebook-kernel.no-kernel-machine-runs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"kernel_language"},
                                               .values = (const char *const[]){model->kernel_language},
                                               .count = 1u});
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = args->err_msg->out + said, .at = 1u);
    }
    return found;
}

// A kernel on its way for the model, which the start of a job brings. Where a job stops the kernel of the model, the
// start follows at its end. 1, or 0 with why written and posted
EMBED_INLINE int kernel_coming(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    if ((model->starting != EMBED_NULL) || (model->wanted != 0u))
    {
        return 1;
    }
    const unsigned int found = EMBED_CALL(kernel_known, NotebookKernelCtx, .model = model, .err_msg = args->err_msg);
    if (found == CLI_NOTEBOOK_NONE)
    {
        return 0;
    }
    if (model->job)
    {
        model->wanted = found + 1u;
        model->wanted_chosen = 0;
        return 1;
    }
    if (!EMBED_CALL(kernel_started, NotebookKernelCtx, .model = model, .at = found, .err_msg = args->err_msg))
    {
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = args->err_msg->out, .at = 1u);
        return 0;
    }
    return 1;
}

// the cells that wait for the kernel run on it, in the order of their asks. A cell that does not run ends the runs of
// those after it
EMBED_INLINE void runs_begun(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    for (;;)
    {
        unsigned int next = CLI_NOTEBOOK_NONE;
        CliNotebookCell first = {0};
        for (unsigned int at = 0u; at < model->cells; at += 1u)
        {
            CliNotebookCell cell = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                         .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                         .dst = &cell,
                                                                         .bytes = EMBED_SIZEOF(cell)});
            if ((cell.queued != 0u) && ((next == CLI_NOTEBOOK_NONE) || (cell.queued < first.queued)))
            {
                next = at;
                first = cell;
            }
        }
        if (next == CLI_NOTEBOOK_NONE)
        {
            return;
        }
        first.queued = 0u;
        first.running = 0;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(next),
                                                                      .src = &first,
                                                                      .bytes = EMBED_SIZEOF(first)});
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        if (!EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = model->key, .cell = next,
                        .err_msg = &err_msg))
        {
            EMBED_CALL(runs_ended, NotebookKernelCtx, .model = model, .at = 1u);
            return;
        }
    }
}

// The kernel that the job `job` started given to its model, or its refusal in a notice. A model that let the kernel go
// in the meantime stops it, and starts the kernel that the reader asked for since
static void kernel_job_landed(KernelJob *job)
{
    CliNotebookModel *const model = job->model;
    // the job ended as its last act but the wake, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &job->thread);
    const int cancelled = model->cancelled;
    const unsigned int wanted = model->wanted;
    const int wanted_chosen = model->wanted_chosen;
    model->job = 0;
    model->cancelled = 0;
    model->wanted = 0u;
    model->starting = EMBED_NULL;
    model->kernel = job->kernel;
    model->state = (job->kernel != EMBED_NULL) ? CLI_NOTEBOOK_KERNEL_IDLE : CLI_NOTEBOOK_KERNEL_NONE;
    EMBED_CALL(cli_notebook_model_internal.ring_cleared, CliNotebookModelCtx, .model = model);
    if (job->spec != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(job->spec, g_notebook_open_owner);
        job->spec = EMBED_NULL;
    }
    if (job->forced && job->posts)
    {
        EMBED_CALL(notice_posted, NotebookKernelCtx,
                   .name = command_line_message("notebook-kernel.kernel-did-not-stop"), .at = 1u);
    }
    if (job->starts && (job->kernel != EMBED_NULL) && !cancelled && !model->closing)
    {
        char text[3u * NAME_MAX_LEN];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put_max(&line, job->row.name, NAME_MAX_LEN - 1u);
        mmgr_line_ch(&line, '\0');
        mmgr_line_put_max(&line, job->row.display, NAME_MAX_LEN - 1u);
        mmgr_line_ch(&line, '\0');
        mmgr_line_put_max(&line, job->row.language, NAME_MAX_LEN - 1u);
        mmgr_line_ch(&line, '\0');
        (void)EMBED_CALL(cli_notebook_model_internal.kernel_positioned, CliNotebookModelCtx, .model = model,
                         .text = text, .size = line.at);
        model->dirty = model->dirty || job->chosen;
        job->model = EMBED_NULL;
        EMBED_CALL(runs_begun, NotebookKernelCtx, .model = model);
        EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = 0u);
        return;
    }
    if (job->starts && (job->kernel == EMBED_NULL) && !cancelled && !model->closing)
    {
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = job->why, .at = 1u);
    }
    // the record is free from here on, for the job that follows
    job->model = EMBED_NULL;
    if (model->closing)
    {
        if ((model->kernel == EMBED_NULL) || !EMBED_CALL(kernel_stopped, NotebookKernelCtx, .model = model, .at = 0u))
        {
            cli_notebook_model_forgotten(&(CliNotebookModelCtx){.model = model});
        }
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int follows = 0;
    if (wanted != 0u)
    {
        follows = EMBED_CALL(kernel_started, NotebookKernelCtx, .model = model, .at = wanted - 1u,
                             .cell = wanted_chosen ? 1u : 0u, .err_msg = &err_msg);
        if (!follows)
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(notice_posted, NotebookKernelCtx, .name = why, .at = 1u);
        }
    }
    if (!follows)
    {
        // no kernel comes for the cells that wait
        EMBED_CALL(runs_ended, NotebookKernelCtx, .model = model, .at = 1u);
        if (model->kernel != EMBED_NULL)
        {
            (void)EMBED_CALL(kernel_stopped, NotebookKernelCtx, .model = model, .at = 0u);
        }
    }
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = 0u);
}

int cli_notebook_kernel_landed(void)
{
    int landed = 0;
    for (unsigned int at = 0u; at < KERNEL_JOBS; at += 1u)
    {
        KernelJob *const job = &s_kernel_jobs[at];
        if ((job->model != EMBED_NULL) && (EMBED_ATOMIC_LOAD(&job->ended) != 0u))
        {
            kernel_job_landed(job);
            landed = 1;
        }
    }
    return landed;
}

int cli_notebook_kernel_closes(const CliNotebookModelCtx *args)
{
    CliNotebookModel *const model = args->model;
    if (!model->job &&
        ((model->kernel == EMBED_NULL) || !EMBED_CALL(kernel_stopped, NotebookKernelCtx, .model = model, .at = 0u)))
    {
        return 0;
    }
    model->closing = 1;
    return 1;
}

// The kernel of the model let go, with the runs of its cells. A start that is on its way ends, and its kernel stops as
// it comes. 1 where the model had one
EMBED_INLINE int kernel_let_go(const NotebookKernelCtx *args)
{
    CliNotebookModel *const model = args->model;
    EMBED_CALL(runs_ended, NotebookKernelCtx, .model = model, .at = 1u);
    if (model->job)
    {
        const int came = (model->starting != EMBED_NULL) || (model->wanted != 0u);
        model->cancelled = 1;
        model->wanted = 0u;
        model->starting = EMBED_NULL;
        model->state = CLI_NOTEBOOK_KERNEL_NONE;
        return came;
    }
    return model->kernel != EMBED_NULL;
}

const char *cli_notebook_kernel_label(const CliNotebookKernelStateCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    const char *const starting = (model != EMBED_NULL) ? model->starting : EMBED_NULL;
    const char *const none =
        (starting != EMBED_NULL) ? starting : command_line_message("notebook-cells-rows.no-kernel");
    const char *const label = ((model != EMBED_NULL) && (model->kernel != EMBED_NULL))
                                  ? EMBED_CALL(jupyter.display_name, JupyterCfg, .kernel_read = model->kernel)
                                  : none;
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = NAME_MAX_LEN});
    return label;
}

unsigned int cli_notebook_kernel_tools(const CliNotebookKernelStateCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if (model == EMBED_NULL)
    {
        return 0u;
    }
    int code = 0;
    for (unsigned int at = 0u; !code && (at < model->cells); at += 1u)
    {
        CliNotebookCell one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = ((CliNotebookModel *)(embed_word)model)->cells_cell,
                                .offset = CLI_NOTEBOOK_CELL_AT(at),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        code = one.type == CLI_NOTEBOOK_CODE;
    }
    const unsigned int running =
        (model->kernel != EMBED_NULL)
            ? (CLI_NOTEBOOK_TOOL_INTERRUPT | CLI_NOTEBOOK_TOOL_RESTART | CLI_NOTEBOOK_TOOL_STOP)
            : ((model->starting != EMBED_NULL) ? CLI_NOTEBOOK_TOOL_STOP : 0u);
    return (code ? (CLI_NOTEBOOK_TOOL_RUN_ALL | CLI_NOTEBOOK_TOOL_RESTART_RUN_ALL) : 0u) | running;
}

const char *cli_notebook_kernel_language(const CliNotebookKernelStateCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    return (model != EMBED_NULL) ? model->kernel_language : "";
}

unsigned int cli_notebook_kernels(const CliNotebookKernelPickCfg *args)
{
    EMBED_CALL(kernels_read, NotebookKernelCtx, .name = args->key);
    return s_kernels;
}

int cli_notebook_kernel_at(const CliNotebookKernelPickCfg *args)
{
    EMBED_CALL(kernels_read, NotebookKernelCtx, .name = args->key);
    if (args->at >= s_kernels)
    {
        return 0;
    }
    *args->row = (CliNotebookKernelRow){0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_kernel_cell,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(*args->row),
                            .dst = args->row,
                            .bytes = EMBED_SIZEOF(*args->row)});
    return 1;
}

int cli_notebook_kernels_menu(const CliNotebookKernelPickCfg *args)
{
    EMBED_CALL(kernels_read, NotebookKernelCtx, .name = args->key);
    if (s_kernels == 0u)
    {
        return 0;
    }
    // the rows run with the kernel's name, which the menus copy into their own rows
    menus_own_begin();
    for (unsigned int at = 0u; at < s_kernels; at += 1u)
    {
        CliNotebookKernelRow row = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_kernel_cell,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(row),
                                .dst = &row,
                                .bytes = EMBED_SIZEOF(row)});
        const char *const label = (row.display[0] != '\0') ? row.display : row.name;
        menus_own_row(
            &(MenusCfg){.item = &(CommandLineItem){label, "notebook-kernel", "", row.name, "", "", 0, 0, 0, 0, 0u}});
    }
    return 1;
}

int cli_notebook_kernel_choose(const CliNotebookKernelPickCfg *args)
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
    EMBED_CALL(kernels_read, NotebookKernelCtx, .model = model);
    unsigned int at = args->at;
    for (unsigned int place = 0u; (args->name != EMBED_NULL) && (place < s_kernels); place += 1u)
    {
        CliNotebookKernelRow row = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_kernel_cell,
                                .offset = (unsigned long long)place * EMBED_SIZEOF(row),
                                .dst = &row,
                                .bytes = EMBED_SIZEOF(row)});
        at = cellul.eq(&(CatenaFinitaCfg){.src = row.name, .other = args->name, .cap = NAME_MAX_LEN}) ? place : at;
    }
    if (at >= s_kernels)
    {
        mmgr_line_put(args->err_msg, command_line_message("notebook-kernel.no-such-kernel-machine"));
        return 0;
    }
    CliNotebookKernelRow chosen = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_kernel_cell,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(chosen),
                            .dst = &chosen,
                            .bytes = EMBED_SIZEOF(chosen)});
    if (chosen.lacks)
    {
        const unsigned long long said = args->err_msg->at;
        command_line_message_put(&(MessageCfg){.id = "notebook-kernel.lacks-ipykernel-which-line",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"display", "install"},
                                               .values = (const char *const[]){chosen.display, chosen.install},
                                               .count = 2u});
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = args->err_msg->out + said, .at = 1u);
        return 0;
    }
    (void)EMBED_CALL(kernel_let_go, NotebookKernelCtx, .model = model);
    if (model->job)
    {
        model->wanted = at + 1u;
        model->wanted_chosen = 1;
        return 1;
    }
    if (!EMBED_CALL(kernel_started, NotebookKernelCtx, .model = model, .at = at, .cell = 1u, .err_msg = args->err_msg))
    {
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = args->err_msg->out, .at = 1u);
        return 0;
    }
    return 1;
}

// A cell's run: the ask, the model, the cell's record, the request's id, and whether the kernel took the code
typedef struct
{
    const CliNotebookKernelRunCfg *ask;
    CliNotebookModel *model;
    CliNotebookCell *cell;
    char *id;
    int sent;
} KernelCodeSent;

// the cell's outputs let go, the cell written with its run, and the code the document gives sent to the kernel
static void kernel_code_sent(const EachTextLengthCfg *args)
{
    KernelCodeSent *const send = (KernelCodeSent *)args->context;
    CliNotebookModel *const model = send->model;
    CliNotebookCell *const cell = send->cell;
    EMBED_CALL(cli_notebook_model_internal.outputs_released, CliNotebookModelCtx, .model = model,
               .cell = send->ask->cell);
    // the cell read again, because the release of the outputs writes it, and then written with its run
    *cell = (CliNotebookCell){0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(send->ask->cell),
                                                                 .dst = cell,
                                                                 .bytes = EMBED_SIZEOF(CliNotebookCell)});
    model->clock += 1u;
    cell->first_run = (cell->first_run != 0u) ? cell->first_run : model->clock;
    cell->last_run = model->clock;
    cell->running = 1;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                  .offset = CLI_NOTEBOOK_CELL_AT(send->ask->cell),
                                                                  .src = cell,
                                                                  .bytes = EMBED_SIZEOF(CliNotebookCell)});
    send->sent =
        EMBED_CALL(jupyter_err_msg_kernel_length.execute, JupyterErrMsgKernelLengthCfg, .kernel = model->kernel,
                   .code = args->text, .length = args->length, .id = send->id, .err_msg = send->ask->err_msg);
}

int cli_notebook_kernel_execute(const CliNotebookKernelRunCfg *args)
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
    CliNotebookCell cell_read = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                 .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                 .dst = &cell_read,
                                                                 .bytes = EMBED_SIZEOF(cell_read)});
    CliNotebookCell *const cell = &cell_read;
    if (cell->type != CLI_NOTEBOOK_CODE)
    {
        if (model->focused == args->cell)
        {
            EMBED_CALL(cli_notebook_edit_focus.blur, CliNotebookEditFocusCfg, .key = args->key,
                       .err_msg = args->err_msg);
        }
        return 1;
    }
    if (model->kernel == EMBED_NULL)
    {
        if (!EMBED_CALL(kernel_coming, NotebookKernelCtx, .model = model, .err_msg = args->err_msg))
        {
            return 0;
        }
        // The cell waits for the kernel, and shows as in a run. A cell that waits already keeps its turn
        model->queue += (cell->queued == 0u) ? 1u : 0u;
        cell->queued = (cell->queued == 0u) ? model->queue : cell->queued;
        cell->running = 1;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                      .src = cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
        EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
        return 1;
    }
    char key[PATH_MAX_LEN + CLI_NOTEBOOK_KEY_MORE];
    EMBED_CALL(cli_notebook_model_internal.key, CliNotebookModelCtx, .model = model, .cell = args->cell,
               .output = CLI_NOTEBOOK_NONE, .out = key);
    char id[KERNEL_ID];
    id[0] = '\0';
    const unsigned long long said = args->err_msg->at;
    KernelCodeSent send = {args, model, cell, id, 0};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = kernel_code_sent, .context = &send))
    {
        mmgr_line_put(args->err_msg, command_line_message("notebook-kernel.cannot-read-text-cell"));
        return 0;
    }
    const int sent = send.sent;
    if (sent)
    {
        EMBED_CALL(cli_notebook_model_internal.bound, CliNotebookModelCtx, .model = model, .cell = args->cell,
                   .id = id);
    }
    else
    {
        cell->running = 0;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(args->cell),
                                                                      .src = cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
        (void)mmgr_line_finish(args->err_msg);
        EMBED_CALL(notice_posted, NotebookKernelCtx, .name = args->err_msg->out + said, .at = 1u);
    }
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = args->cell);
    EMBED_CALL(cli_notebook_model_internal.stale_settled, CliNotebookModelCtx, .model = model);
    return sent;
}

int cli_notebook_kernel_execute_all(const CliNotebookKernelRunCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    int ran = model != EMBED_NULL;
    for (unsigned int at = 0u; ran && (at < model->cells); at += 1u)
    {
        CliNotebookCell one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = ((CliNotebookModel *)(embed_word)model)->cells_cell,
                                .offset = CLI_NOTEBOOK_CELL_AT(at),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.type == CLI_NOTEBOOK_CODE)
        {
            ran = EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = args->key, .cell = at,
                             .err_msg = args->err_msg);
        }
    }
    return ran;
}

int cli_notebook_kernel_restart_execute_all(const CliNotebookKernelRunCfg *args)
{
    return EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = args->key,
                      .err_msg = args->err_msg) &&
           EMBED_CALL(cli_notebook_kernel_run.run_all, CliNotebookKernelRunCfg, .key = args->key,
                      .err_msg = args->err_msg);
}

int cli_notebook_kernel_interrupt(const CliNotebookKernelStopCfg *args)
{
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || (model->kernel == EMBED_NULL))
    {
        command_line_message_put(&(MessageCfg){.id = "notebook-kernel.no-kernel-runs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    return EMBED_CALL(jupyter_err_msg_kernel_file.interrupt, JupyterErrMsgKernelFileCfg, .kernel = model->kernel,
                      .err_msg = args->err_msg);
}

int cli_notebook_kernel_restart(const CliNotebookKernelStopCfg *args)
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
    // a start on its way brings a fresh kernel, and it goes on
    const char *const starting = model->starting;
    EMBED_CALL(runs_ended, NotebookKernelCtx, .model = model, .at = 1u);
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        CliNotebookCell cell = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = model->cells_cell, .offset = CLI_NOTEBOOK_CELL_AT(at), .dst = &cell, .bytes = EMBED_SIZEOF(cell)});
        cell.first_run = 0u;
        cell.last_run = 0u;
        cell.edited = 0u;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = model->cells_cell,
                                                                      .offset = CLI_NOTEBOOK_CELL_AT(at),
                                                                      .src = &cell,
                                                                      .bytes = EMBED_SIZEOF(CliNotebookCell)});
    }
    if (model->gone_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(model->gone_cell, g_notebook_open_owner);
    }
    model->gone_cell = EMBED_NULL;
    model->gone_count = 0u;
    EMBED_CALL(cli_notebook_model_internal.stale_settled, CliNotebookModelCtx, .model = model);
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = 0u);
    if ((starting != EMBED_NULL) ||
        EMBED_CALL(kernel_coming, NotebookKernelCtx, .model = model, .err_msg = args->err_msg))
    {
        return 1;
    }
    // no kernel starts, and the one that ran the forgotten cells stops
    if (model->kernel != EMBED_NULL)
    {
        (void)EMBED_CALL(kernel_stopped, NotebookKernelCtx, .model = model, .at = 1u);
    }
    return 0;
}

int cli_notebook_kernel_end(const CliNotebookKernelStopCfg *args)
{
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = args->key);
    if ((model == EMBED_NULL) || !EMBED_CALL(kernel_let_go, NotebookKernelCtx, .model = model))
    {
        return 0;
    }
    if (model->kernel != EMBED_NULL)
    {
        (void)EMBED_CALL(kernel_stopped, NotebookKernelCtx, .model = model, .at = 1u);
    }
    EMBED_CALL(cli_notebook_model_internal.rows_settled, CliNotebookModelCtx, .model = model, .cell = 0u);
    return 1;
}
