// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_start.c: a run started on a thread of its own, waited on, and stopped with all it started
#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "runner_internal.h"

// a free place of the runs taken for a new run, given the next number, and marked used and not stopped. The call runs
// as a job of the runs. The context is where the place goes, NULL where every place runs
static void runs_taken_job(void *context)
{
    // Explicit cast reads the context as where the place goes
    CliRun **const taken = (CliRun **)context;
    for (unsigned int at = 0u; (*taken == NULL) && (at < RUNNER_RUNS_MAX); at += 1u)
    {
        CliRun *const run = &g_cli_runs[at];
        if (!run->used || run->ended)
        {
            g_cli_next_run += 1ULL;
            run->run = g_cli_next_run;
            run->used = 1;
            run->ended = 0;
            EMBED_ATOMIC_STORE(&run->stopped, 0u);
            run->process = 0ULL;
            run->group = 0ULL;
            *taken = run;
        }
    }
}

// The numbers of the runs that still go, which the close of the pool stops
typedef struct
{
    unsigned long long number[RUNNER_RUNS_MAX];
    unsigned int count;
} CliRunsClosing;

// the number of each run that still goes read, as a job of the runs
static void runs_closing_job(void *context)
{
    // Explicit cast reads the context as the numbers that the close stops
    CliRunsClosing *const closing = (CliRunsClosing *)context;
    for (unsigned int at = 0u; at < RUNNER_RUNS_MAX; at += 1u)
    {
        const CliRun *const run = &g_cli_runs[at];
        if (run->used && !run->ended)
        {
            closing->number[closing->count] = run->run;
            closing->count += 1u;
        }
    }
}

// The hook that the close of the pool runs before it drains the passes. The hook stops each run that still goes, its
// processes with it. The thread of a run holds a pass of the pool for its run (cli_run_steps). Thus the drain waits
// for the stop and not for the run's programs
static void runs_closed(void)
{
    CliRunsClosing closing = {{0ULL}, 0u};
    cli_runs_run(runs_closing_job, &closing);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    for (unsigned int at = 0u; at < closing.count; at += 1u)
    {
        (void)runner_runs_stop(&(RunnerErrMsgRunNumberCfg){.err_msg = &err_msg, .run_number = closing.number[at]});
    }
}

// the place of a run that did not start given back, as a job of the runs
static void runs_given_back_job(void *context)
{
    // Explicit cast reads the context as the run
    CliRun *const run = (CliRun *)context;
    run->ended = 1;
}

// A look at the run of a number: the number, whether it still goes, and its process and its group
typedef struct
{
    unsigned long long run_number;
    int going;
    unsigned long long process;
    unsigned long long group;
} CliRunsLook;

// whether the run of the number still goes, as a job of the runs
static void runs_going_job(void *context)
{
    // Explicit cast reads the context as the look
    CliRunsLook *const look = (CliRunsLook *)context;
    for (unsigned int at = 0u; at < RUNNER_RUNS_MAX; at += 1u)
    {
        const CliRun *const run = &g_cli_runs[at];
        look->going = look->going || (run->used && (run->run == look->run_number) && !run->ended);
    }
}

// the run of the number marked stopped, and its process and its group read, as a job of the runs
static void runs_stopped_job(void *context)
{
    // Explicit cast reads the context as the look
    CliRunsLook *const look = (CliRunsLook *)context;
    for (unsigned int at = 0u; at < RUNNER_RUNS_MAX; at += 1u)
    {
        CliRun *const run = &g_cli_runs[at];
        if (run->used && (run->run == look->run_number))
        {
            EMBED_ATOMIC_STORE(&run->stopped, 1u);
            look->process = run->process;
            look->group = run->group;
        }
    }
}

typedef struct
{
    unsigned char **at;
    unsigned long long bytes;
} RunnerStartCtx;

// the next part of a cell, `bytes` long, taken from `*at`, its start aligned to a word's boundary: its start
EMBED_INLINE void *run_part(const RunnerStartCtx *args)
{
    unsigned char **at = args->at;
    void *const part = *at;
    *at += (args->bytes + 7ULL) & ~7ULL;
    return part;
}

int cli_run_cells_alloc(const CliRunnerRunCtx *args)
{
    CatalogExtent extent;
    EMBED_CALL(catalog_from_index.job_extent, CatalogFromIndexCfg, .from = args->catalog, .index = args->job,
               .extent = &extent);
    if ((extent.steps > CLI_RUN_STEPS) || (extent.text >= 0xffffffffULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.job-contains-more-than"));
        return 0;
    }
    const unsigned long long bytes =
        sizeof(CatalogJob) + ((unsigned long long)extent.params * sizeof(Param)) +
        ((unsigned long long)extent.steps * sizeof(CatalogStep)) + ((unsigned long long)extent.args * sizeof(Arg)) +
        ((unsigned long long)extent.lists * sizeof(unsigned int)) + extent.text + sizeof(Values) + 64ULL;
    // the job positioned in a cell of this call, then written into the run's movable cell
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_runs_owner);
    if (cell == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.not-enough-memory-run"));
        return 0;
    }
    // the run's lines are rings over the run place's span of the rings block, where they punch no hole in the
    // persistent tier. The call empties them for this run
    static RunLines s_lines[RUNNER_RUNS_MAX];
    const unsigned long long place = (unsigned long long)(args->run - g_cli_runs);
    RunLines *const lines = &s_lines[place];
    memor.set(&(MemoriaCfg){.dst = lines, .val = 0, .bytes = sizeof(*lines)});
    unsigned char *const span =
        EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_RUNNER_LINES) + (place * RUN_LINES_SET_BYTES);
    lines->text_bytes = span + RUN_LINES_TEXT_AT;
    lines->line_bytes = (RunnerLine *)(void *)(span + RUN_LINES_LINE_AT);
    unsigned char *at = cell;
    Values *const values = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = sizeof(Values));
    memor.set(&(MemoriaCfg){.dst = values, .val = 0, .bytes = sizeof(*values)});
    CatalogJob *const jobs = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = sizeof(CatalogJob));
    Param *const params =
        EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = (unsigned long long)extent.params * sizeof(Param));
    CatalogStep *const steps = EMBED_CALL(run_part, RunnerStartCtx, .at = &at,
                                          .bytes = (unsigned long long)extent.steps * sizeof(CatalogStep));
    Arg *const arguments =
        EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = (unsigned long long)extent.args * sizeof(Arg));
    unsigned int *const lists = EMBED_CALL(run_part, RunnerStartCtx, .at = &at,
                                           .bytes = (unsigned long long)extent.lists * sizeof(unsigned int));
    char *const text = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = extent.text);
    // the job's text is below an unsigned int's reach, as checked above
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &args->run->catalog, .jobs = jobs, .jobs_max = 1u,
               .params = params, .params_max = extent.params, .steps = steps, .steps_max = extent.steps,
               .request = arguments, .args_max = extent.args, .lists = lists, .lists_max = extent.lists,
               .text_out = text, .text_max = (unsigned int)extent.text);
    const CarcerMovableEntry *const stored = (EMBED_CALL(catalog_from.copy, CatalogFromCfg, .from = args->catalog,
                                                         .index = args->job, .to = &args->run->catalog) != CATALOG_NONE)
                                                 ? g_platform_guard->movable_buf_alloc(bytes, g_runs_owner)
                                                 : NULL;
    if (stored != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = cell, .bytes = bytes});
    }
    args->run->job_cell = stored;
    args->run->job_bytes = bytes;
    args->run->values_at = (unsigned long long)((unsigned char *)values - cell);
    args->run->job_at = (unsigned long long)((unsigned char *)jobs - cell);
    args->run->param_at = (unsigned long long)((unsigned char *)params - cell);
    args->run->step_at = (unsigned long long)((unsigned char *)steps - cell);
    args->run->arg_at = (unsigned long long)((unsigned char *)arguments - cell);
    args->run->list_at = (unsigned long long)((unsigned char *)lists - cell);
    args->run->text_at = (unsigned long long)((unsigned char *)text - cell);
    // the catalog's lists point into no cell between pins; its counts are
    args->run->catalog.job = NULL;
    args->run->catalog.param = NULL;
    args->run->catalog.step = NULL;
    args->run->catalog.arg = NULL;
    args->run->catalog.list = NULL;
    args->run->catalog.text = NULL;
    g_platform_guard->buf_release(cell, g_runs_owner);
    args->run->lines = lines;
    if (stored == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.job-contains-more-than"));
        return 0;
    }
    return 1;
}

int cli_run_pinned(const CliRunnerRunCtx *args)
{
    CliRunPinned *const pinned = args->pinned;
    const CliRun *const run = args->run;
    pinned->cell = (run->job_cell != NULL) ? g_platform_guard->temporary_buf_alloc(run->job_bytes, g_runs_owner) : NULL;
    if (pinned->cell == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = run->job_cell, .offset = 0ULL, .dst = pinned->cell, .bytes = run->job_bytes});
    pinned->catalog = run->catalog;
    pinned->catalog.job = (CatalogJob *)(void *)(pinned->cell + run->job_at);
    pinned->catalog.param = (Param *)(void *)(pinned->cell + run->param_at);
    pinned->catalog.step = (CatalogStep *)(void *)(pinned->cell + run->step_at);
    pinned->catalog.arg = (Arg *)(void *)(pinned->cell + run->arg_at);
    pinned->catalog.list = (unsigned int *)(void *)(pinned->cell + run->list_at);
    pinned->catalog.text = (char *)(void *)(pinned->cell + run->text_at);
    pinned->values = (Values *)(void *)(pinned->cell + run->values_at);
    return 1;
}

void cli_run_unpinned(const CliRunnerRunCtx *args)
{
    g_platform_guard->buf_release(args->pinned->cell, g_runs_owner);
    args->pinned->cell = NULL;
}

// What one call of runner_runs_start works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Command checked;
    char displayed[COMMAND_TEXT];
} CliRunsStartCell;

// runner_runs_start, working in `cell`
static int cli_runs_start_with(const RunnerErrMsgCfg *args, CliRunsStartCell *cell)
{
    RunSink sink = args->sink;
    unsigned long long *run_number = args->run_number_pointer;
    if (!runner_err_msg.check(args))
    {
        return 0;
    }
    // the call makes every step that runs once, now: a step that the call cannot make refuses the run before it starts
    const CatalogJob *const job_at = &args->catalog->job[args->job];
    for (unsigned int at = 0u; at < job_at->steps; at += 1u)
    {
        const CatalogStep *const step = &args->catalog->step[job_at->step_first + at];
        VerbaLinea displayed = {cell->displayed, sizeof(cell->displayed), 0ULL};
        if ((step->program != PROGRAM_CREATED) &&
            EMBED_CALL(runner_command_table.runs, RunnerCommandCfg, .catalog = args->catalog, .step = step,
                       .values = args->values) &&
            !EMBED_CALL(runner_command_table.command, RunnerCommandCfg, .root = args->root, .catalog = args->catalog,
                        .step = step, .values = args->values, .command = &cell->checked, .displayed = &displayed,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
    }
    // a free place taken and given its number in one job of the runs
    CliRun *run = NULL;
    cli_runs_run(runs_taken_job, &run);
    if (run == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.too-many-runs-same"));
        return 0;
    }
    if (!EMBED_CALL(cli_runner_run_internal.run_cells_alloc, CliRunnerRunCtx, .run = run, .catalog = args->catalog,
                    .job = args->job, .err_msg = args->err_msg))
    {
        cli_runs_run(runs_given_back_job, run);
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = run->job_cell, .offset = run->values_at, .src = args->values, .bytes = sizeof(*args->values)});
    memor.cpy(&(MemoriaCfg){.dst = run->root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    run->sink = sink;
    lines_clear(&(RunLinesCfg){.lines = run->lines});
    run->has_first = 0;
    run->began = clock_milliseconds();
    // the run's start, reported before any line of it. Thus a reader knows the run and its job first. The call reads
    // the job out of the run's cell for the report
    CliRunPinned pinned;
    const int pinned_read =
        EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned);
    const RunEvent start = {RUN_EVENT_START,
                            run->run,
                            pinned_read
                                ? EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &pinned.catalog,
                                             .text_u32 = pinned.catalog.job[0].id)
                                : "",
                            NULL,
                            NULL,
                            0,
                            0LL,
                            0,
                            NULL,
                            0u,
                            NULL,
                            0.0};
    EMBED_CALL(sink.emit, EachEventCfg, .context = sink.context, .event = &start);
    if (pinned_read)
    {
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    *run_number = run->run;
    // the hook that stops each run as the pool closes, added once
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(runs_closed);
    }
    run->thread.run = cli_run_steps;
    run->thread.context = run;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &run->thread))
    {
        cli_run_steps(run);
    }
    return 1;
}

int runner_runs_start(const RunnerErrMsgCfg *args)
{
    CliRunsStartCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_runs_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_runs_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_runs_owner);
    return done;
}

void runner_runs_wait(const RunnerErrMsgRunNumberCfg *args)
{
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &g_cli_runs_wake);
        CliRunsLook look = {args->run_number, 0, 0ULL, 0ULL};
        cli_runs_run(runs_going_job, &look);
        if (!look.going)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &g_cli_runs_wake, .seen = wake_seen);
    }
}

int runner_runs_stop(const RunnerErrMsgRunNumberCfg *args)
{
    // the run marked stopped and its process read in one job of the runs, then ended outside it
    CliRunsLook look = {args->run_number, 0, 0ULL, 0ULL};
    cli_runs_run(runs_stopped_job, &look);
    const unsigned long long process = look.process;
    const unsigned long long group = look.group;
    EMBED_CALL(group_internal.spawn_group_end, GroupCtx, .group = group);
    if (process != 0ULL)
    {
        EMBED_CALL(id_internal.spawn_tree_end, IdCtx, .id_u64 = process);
    }
    return 1;
}
