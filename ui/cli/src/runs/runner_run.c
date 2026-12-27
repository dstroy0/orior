// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_run.c: the steps of a job, which run one after another on a thread of their own. The code starts the process
// of each step, carries its lines and reads its exit. It finds, signs and runs the program that a build made. It also
// stops a run with all that the run started
#include "../../../../includes/base/arith/arith.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../programs/binary.h"

#include "embed_dispatch_layout.h"

typedef struct CliRunnerRunCtx CliRunnerRunCtx;
typedef struct CliRunnerRootCtx CliRunnerRootCtx;
typedef struct CliRunnerRunStreamCtx CliRunnerRunStreamCtx;
typedef struct CliRunnerRunSpawnedCtx CliRunnerRunSpawnedCtx;
typedef struct CliRunnerCtx CliRunnerCtx;

// the max steps a run's job takes
#define CLI_RUN_STEPS 256u

// A run: its number, sink and tree. Also its job, its catalog's counts kept on the run, and its lists and the values
// that it runs with. The call lays these out in one movable cell sized to the job, each part at its place from the
// cell's start. A reader reads them into a cell of its own call. Then its thread, whether it ended, and whether a
// reader stopped it. Also the process of its step that still runs, and the job that it heads.
//
// Then the lines that its steps wrote, which stay fixed outside the pool. Also when it began, and when the running step
// began and wrote its first line. The call takes the job's cell as the run starts and gives it back as it ends
typedef struct
{
    int used;
    unsigned long long run;
    RunSink sink;
    char root[PATH_MAX_LEN];
    Catalog catalog;
    const CarcerMovableEntry *job_cell;
    unsigned long long job_bytes;
    unsigned long long values_at;
    unsigned long long job_at;
    unsigned long long param_at;
    unsigned long long step_at;
    unsigned long long arg_at;
    unsigned long long list_at;
    unsigned long long text_at;
    Thread thread;
    int ended;
    embed_atomic_u32 stopped;
    unsigned long long process;
    unsigned long long group;
    RunLines *lines;
    unsigned long long began;
    double first;
    int has_first;
} CliRun;

// A run's job and values read into a cell of the call's own: the cell, and the catalog with its lists pointed into it.
// Also the values
typedef struct
{
    unsigned char *cell;
    Catalog catalog;
    Values *values;
} CliRunPinned;

// the run's job copied from `catalog` into a cell sized to it, and a cell taken for its lines. 1, or 0 with why given
// and neither taken (runner_run.c)
static int cli_run_cells_alloc(const CliRunnerRunCtx *args);
// the run's job and values read out of its cell into `pinned`, a cell of this call. 1, or 0 where the pool cannot give
// the cell (runner_run.c)
static int cli_run_pinned(const CliRunnerRunCtx *args);
// `pinned` given back
static void cli_run_unpinned(const CliRunnerRunCtx *args);

// the milliseconds since a run began, to the microsecond (runner_run.c)
static double cli_run_since(const CliRunnerCtx *args);
// a line printed on a run's stream, stored among its lines where it is output (runner_run.c)
static void cli_run_line(const CliRunnerRunStreamCtx *args);
// each line of a started process's output and errors, carried to the run as it comes, until both end. The errors go on
// a thread of their own
static void cli_run_output_relay(const CliRunnerRunSpawnedCtx *args);
// the pages that a job wrote: every .html file in its view folder, and every .html path that its output names that is a
// file. Each goes by its path in the tree, in order and each once, into `views`, sized for VIEWS_MAX. Their count
static unsigned int cli_run_pages(const CliRunnerRootCtx *args);

static void cli_runs_run(void (*run)(void *context), void *context);
// a run's steps taken in turn, its end reported after the last: the function its thread runs
static void cli_run_steps(void *context);

struct CliRunnerRunCtx
{
    CliRun *run;
    const Catalog *catalog;
    unsigned int job;
    VerbaLinea *err_msg;
    CliRunPinned *pinned;
};

struct CliRunnerRootCtx
{
    const char *root;
    const char *view_out;
    const RunLines *lines;
    char (*views)[PATH_MAX_LEN];
};

struct CliRunnerRunStreamCtx
{
    CliRun *run;
    const char *stream;
    const char *text;
};

struct CliRunnerRunSpawnedCtx
{
    CliRun *run;
    const PlatformProgram *spawned;
};

struct CliRunnerCtx
{
    const CliRun *run_read;
};

typedef struct
{
    int (*run_cells_alloc)(const CliRunnerRunCtx *args);
    int (*run_pinned)(const CliRunnerRunCtx *args);
    void (*run_unpinned)(const CliRunnerRunCtx *args);
} CliRunnerRunNs;
EMBED_TABLE_LAYOUT(CliRunnerRunNs, run_cells_alloc, run_pinned, run_unpinned);
EMBED_TABLE_STORAGE CliRunnerRunNs cli_runner_run_internal EMBED_UNUSED = {
    .run_cells_alloc = cli_run_cells_alloc,
    .run_pinned = cli_run_pinned,
    .run_unpinned = cli_run_unpinned,
};

typedef struct
{
    void (*run_output_relay)(const CliRunnerRunSpawnedCtx *args);
} CliRunnerRunSpawnedNs;
EMBED_TABLE_LAYOUT(CliRunnerRunSpawnedNs, run_output_relay);
EMBED_TABLE_STORAGE CliRunnerRunSpawnedNs cli_runner_run_spawned_internal EMBED_UNUSED = {
    .run_output_relay = cli_run_output_relay,
};

typedef struct
{
    double (*run_since)(const CliRunnerCtx *args);
} CliRunnerNsTable;
EMBED_TABLE_LAYOUT(CliRunnerNsTable, run_since);
EMBED_TABLE_STORAGE CliRunnerNsTable cli_runner_internal EMBED_UNUSED = {
    .run_since = cli_run_since,
};

typedef struct
{
    void (*run_line)(const CliRunnerRunStreamCtx *args);
} CliRunnerRunStreamNs;
EMBED_TABLE_LAYOUT(CliRunnerRunStreamNs, run_line);
EMBED_TABLE_STORAGE CliRunnerRunStreamNs cli_runner_run_stream_internal EMBED_UNUSED = {
    .run_line = cli_run_line,
};

typedef struct
{
    unsigned int (*run_pages)(const CliRunnerRootCtx *args);
} CliRunnerRootNs;
EMBED_TABLE_LAYOUT(CliRunnerRootNs, run_pages);
EMBED_TABLE_STORAGE CliRunnerRootNs cli_runner_root_internal EMBED_UNUSED = {
    .run_pages = cli_run_pages,
};

// the runs open and the next run's number, each read and written in a job of the runs. Then whether runs share this
// process's console, an atomic word, and the wake over the runs
static CliRun s_cli_runs[RUNNER_RUNS_MAX];

static unsigned long long s_cli_next_run;

static Wake s_cli_runs_wake = WAKE_INIT;

// The program that the build made. The code finds it one time, from the lines of the steps before. When the code finds
// it, the report tells what it loads and how it compares. The result is 1 with its path in `file`, or 0 with why in
// `why`
typedef struct
{
    int looked;
    int found;
    char file[PATH_MAX_LEN];
    char why[PATH_MAX_LEN];
} CliCreated;

static embed_atomic_u32 s_attached;

// The jobs of the runs, one at a time, on a claim and job ring of their own
static JobRing s_runs_jobs = JOB_RING_INIT(s_runs_jobs);

static void cli_runs_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_runs_jobs, run, context);
}

void runs_attach(void)
{
    EMBED_ATOMIC_STORE(&s_attached, 1u);
}

static double cli_run_since(const CliRunnerCtx *args)
{
    // the clock that only goes forward, read to the millisecond
    return (double)(clock_milliseconds() - args->run_read->began);
}

typedef struct
{
    const CliRun *run_read;
    CliRun *run;
    const char *text;
    CliCreated *made;
    Command *command;
    const char *displayed;
    const char *view_out;
    int *has_code;
    long long *code;
    double *step_began;
    int created_step;
    double step_began_value;
    int has_code_value;
    long long code_value;
    int *built;
    const char (*pages_found)[PATH_MAX_LEN];
    unsigned int pages;
    const char *created_text;
    unsigned int (*ready)[2];
    int program;
    unsigned int step;
    char *displayed_out;
    char *created_out;
} RunnerRunCtx;
// whether a reader stopped the run
EMBED_INLINE int cli_stopping(const RunnerRunCtx *args)
{
    const int stopped = (int)EMBED_ATOMIC_LOAD(&args->run_read->stopped);
    return stopped;
}

// One step's spawn: the run and its command, and the process and why it failed. Then whether a reader stopped the run
// first, and whether the process started
typedef struct
{
    CliRun *run;
    const Command *command;
    PlatformProgram *spawned;
    VerbaLinea *err_msg;
    int stopped;
    int started;
} CliRunSpawn;

// the step's process started and joined to its run, where no reader stopped the run, as a job of the runs
static void run_spawn_job(void *context)
{
    // Explicit cast reads the context as the step's spawn
    CliRunSpawn *const spawn = (CliRunSpawn *)context;
    CliRun *const run = spawn->run;
    const Command *const command = spawn->command;
    spawn->stopped = (EMBED_ATOMIC_LOAD(&run->stopped) != 0u);
    if (spawn->stopped)
    {
        return;
    }
    spawn->started = EMBED_CALL(
        words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = spawn->spawned, .words = command->words.word_text,
        .folder = command->has_folder ? command->folder : EMBED_NULL, .settings = command->setting,
        .count = command->settings, .detached = (EMBED_ATOMIC_LOAD(&s_attached) == 0u), .err_msg = spawn->err_msg);
    if (spawn->started)
    {
        run->process = spawn->spawned->id;
        run->group = spawn->spawned->group;
    }
}

// the step's process let go of its run once it ended, as a job of the runs
static void run_unspawned_job(void *context)
{
    // Explicit cast reads the context as the run
    CliRun *const run = (CliRun *)context;
    run->process = 0ULL;
    run->group = 0ULL;
}

// the run marked ended, its place free again, as a job of the runs
static void run_ended_job(void *context)
{
    // Explicit cast reads the context as the run
    CliRun *const run = (CliRun *)context;
    run->ended = 1;
}

// A line the run prints of its own, on its errors
static void cli_run_print(const EachLineSizeCfg *args)
{
    const char *text = args->line;
    char line[PATH_MAX_LEN * 4u];
    VerbaLinea line_out = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put_n(&line_out, text, args->size);
    mmgr_line_finish(&line_out);
    EMBED_CALL(cli_runner_run_stream_internal.run_line, CliRunnerRunStreamCtx, .run = (CliRun *)args->context,
               .stream = "stderr", .text = line);
}

EMBED_INLINE void cli_run_print_text(const RunnerRunCtx *args)
{
    EMBED_CALL(cli_run_print, EachLineSizeCfg, .context = args->run, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

static int cli_find_init(const RunnerRunCtx *args)
{
    const QuerySink sink = {cli_run_print, args->run};
    if (args->made->looked)
    {
        return args->made->found;
    }
    args->made->looked = 1;
    // the job read out of the run's cell for the look
    CliRunPinned pinned;
    if (!EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = args->run, .pinned = &pinned))
    {
        return 0;
    }
    const char *const id = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &pinned.catalog,
                                      .text_u32 = pinned.catalog.job[0].id);
    VerbaLinea why = {args->made->why, EMBED_SIZEOF(args->made->why), 0ULL};
    args->made->found =
        EMBED_CALL(executables_path.init, ExecutablesPathCfg, .root = args->run->root, .id = id,
                   .values = pinned.values, .lines = args->run->lines, .path = args->made->file, .err_msg = &why);
    mmgr_line_finish(&why);
    if (args->made->found)
    {
        // the folders of the PATH every step runs with, in the cell the process holds them in
        const ToolchainsFolders folders = toolchains_run_folders();
        EMBED_CALL(cli_binary_path_orior_path_count.print, CliBinaryPathOriorPathCountCfg, .path = args->made->file,
                   .orior_path = folders.cell, .count = folders.count, .sink = sink);
        EMBED_CALL(executables_root.built_advice, ExecutablesRootCfg, .root = args->run->root, .id = id,
                   .lines = args->run->lines, .sink = sink);
        EMBED_CALL(executables_table.compare_build, ExecutablesCfg, .root = args->run->root, .id = id,
                   .file = args->made->file, .sink = sink);
    }
    else
    {
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run, .text = args->made->why);
    }
    EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    return args->made->found;
}

// The run of the command of one step. The code prints its line and starts its process, in a group of its own where the
// run has no terminal. It carries the lines, reads the exit into `code` and the start time into `step_began`. The
// result is 1 where the command ran, or 0 where it did not start or a stop came first
static int cli_step(const RunnerRunCtx *args)
{
    CliRun *run = args->run;
    Command *command = args->command;
    int *has_code = args->has_code;
    long long *code = args->code;
    double *step_began = args->step_began;
    const RunEvent line = {RUN_EVENT_LINE,
                           run->run,
                           EMBED_NULL,
                           "command",
                           args->displayed,
                           0,
                           0LL,
                           0,
                           EMBED_NULL,
                           0u,
                           EMBED_NULL,
                           EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run)};
    EMBED_CALL(run->sink.emit, EachEventCfg, .context = run->sink.context, .event = &line);
    // the job read out of the run's cell for what it opens
    CliRunPinned pinned;
    const int opens_views =
        EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned) &&
        cellul.eq(&(CatenaFinitaCfg){.src = pinned.catalog.job[0].opens, .other = "views", .cap = POOL_BYTES});
    if (pinned.cell != EMBED_NULL)
    {
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    if (opens_views)
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->view_out);
        EMBED_CALL(runner_command_name.command_set, RunnerCommandNameCfg, .command = command, .name = "VIEW_OUT",
                   .value = args->view_out);
    }
    EMBED_CALL(runner_command_name.command_set, RunnerCommandNameCfg, .command = command, .name = "PYTHONUNBUFFERED",
               .value = "1");
    EMBED_CALL(runner_command_name.command_set, RunnerCommandNameCfg, .command = command, .name = "PYTHONIOENCODING",
               .value = "utf-8");
    if (!EMBED_CALL(runner_name_command.command_sets, RunnerNameCommandCfg, .command_read = command, .name = "PATH"))
    {
        // the PATH every step runs with, in a cell of the temporary tier for the call; the command keeps its own copy
        char *const path = g_platform_guard->temporary_buf_alloc(PATH_TEXT, g_runs_owner);
        if (path != EMBED_NULL)
        {
            EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = path, .size = PATH_TEXT);
            EMBED_CALL(runner_command_name.command_set, RunnerCommandNameCfg, .command = command, .name = "PATH",
                       .value = path);
            g_platform_guard->buf_release(path, g_runs_owner);
        }
    }
    char number[24];
    VerbaLinea named = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&named, run->run, 1u);
    mmgr_line_finish(&named);
    // the number of the run goes in the environment of the step. A command that can reach a window on the tree sees
    // that it belongs to a job, and runs in place
    EMBED_CALL(runner_command_name.command_set, RunnerCommandNameCfg, .command = command, .name = RUN_VARIABLE,
               .value = number);
    *step_began = EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run);
    // the call looks at the run last, and joins the process to it, in one job of the runs. Stop marks the run and then
    // reads it in a job. Thus it either finds the process there or prevents its start
    PlatformProgram spawned;
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    CliRunSpawn spawn = {run, command, &spawned, &err_msg, 0, 0};
    cli_runs_run(run_spawn_job, &spawn);
    if (spawn.stopped)
    {
        return 0;
    }
    const int started = spawn.started;
    if (started)
    {
        run->has_first = 0;
    }
    if (!started)
    {
        mmgr_line_finish(&err_msg);
        char line_text[PATH_MAX_LEN + 32u];
        VerbaLinea could = {line_text, EMBED_SIZEOF(line_text), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "runner-run.could-not-start",
                                               .out = &could,
                                               .names = (const char *const[]){"why"},
                                               .values = (const char *const[]){why},
                                               .count = 1u});
        mmgr_line_finish(&could);
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = run, .text = line_text);
        *has_code = 0;
        return 0;
    }
    EMBED_CALL(cli_runner_run_spawned_internal.run_output_relay, CliRunnerRunSpawnedCtx, .run = run,
               .spawned = &spawned);
    const long long exit_code = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &spawned);
    cli_runs_run(run_unspawned_job, run);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &spawned);
    *has_code = exit_code >= 0LL;
    *code = exit_code;
    return 1;
}

// what a step of a run is: one of the job's own, the program the build made, or the signing of that program
enum
{
    CLI_READY_NOW,
    CLI_READY_CREATED,
    CLI_READY_SIGN
};

// The end of a step. Where the step ran the program of the build, the code reports on that program. The result is 1
// where the run goes on
EMBED_INLINE int cli_after_step(const RunnerRunCtx *args)
{
    int has_code = args->has_code_value;
    long long code = args->code_value;
    int *built = args->built;
    if (args->created_step)
    {
        // the job read out of the run's cell for the advice
        CliRunPinned pinned;
        if (!EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = args->run, .pinned = &pinned))
        {
            return has_code && (code == 0LL);
        }
        const char *const id = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &pinned.catalog,
                                          .text_u32 = pinned.catalog.job[0].id);
        if (args->run->has_first)
        {
            char line[96];
            VerbaLinea line_out = {line, EMBED_SIZEOF(line), 0ULL};
            const double after = args->run->first - args->step_began_value;
            char milliseconds[32];
            VerbaLinea milliseconds_line = {milliseconds, EMBED_SIZEOF(milliseconds), 0ULL};
            mmgr_line_decimal_signed(&milliseconds_line, arith_round_whole(after));
            (void)mmgr_line_finish(&milliseconds_line);
            command_line_message_put(&(MessageCfg){.id = "runner-run.first-output",
                                                   .out = &line_out,
                                                   .names = (const char *const[]){"milliseconds"},
                                                   .values = (const char *const[]){milliseconds},
                                                   .count = 1u});
            mmgr_line_finish(&line_out);
            EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run, .text = line);
        }
        const QuerySink sink = {cli_run_print, args->run};
        EMBED_CALL(executables_root.run_result_advice, ExecutablesRootCfg, .root = args->run->root, .id = id,
                   .has_code = has_code, .code = code, .lines = args->run->lines, .sink = sink);
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    else if (!has_code || (code != 0LL))
    {
        *built = 0;
    }
    return has_code && (code == 0LL);
}

// The commands that sign the program and what each displays, a cell of the temporary tier of one signing
typedef struct
{
    Command commands[4];
    char displayed[4][PATH_MAX_LEN * 4u];
} CliSigning;

// The program the build made signed: each signing command run as a step, then what signing it reported. 1 where the run
// goes on
static int cli_sign_with(const RunnerRunCtx *args, CliSigning *signing)
{
    int *has_code = args->has_code;
    int *built = args->built;
    if (!cli_find_init(args))
    {
        *has_code = 0;
        *built = 0;
        return 0;
    }
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int steps =
        EMBED_CALL(executables_err_msg.sign_steps, ExecutablesErrMsgCfg, .file = args->made->file,
                   .commands = signing->commands, .displayed = signing->displayed, .capacity = 4u, .err_msg = &err_msg);
    if (steps < 0)
    {
        mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run, .text = why);
        *has_code = 0;
        *built = 0;
        return 0;
    }
    int goes = 1;
    int at = 0;
    while (goes && (at < steps))
    {
        double began = 0.0;
        if (EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = args->run) ||
            !EMBED_CALL(cli_step, RunnerRunCtx, .run = args->run, .command = &signing->commands[at],
                        .displayed = signing->displayed[at], .view_out = args->view_out, .has_code = has_code,
                        .code = args->code, .step_began = &began))
        {
            *has_code = EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = args->run) ? *has_code : 0;
            goes = 0;
            break;
        }
        goes = EMBED_CALL(cli_after_step, RunnerRunCtx, .run = args->run, .created_step = 0, .step_began_value = began,
                          .has_code_value = *has_code, .code_value = *args->code, .built = built);
        at += 1;
    }
    if (goes)
    {
        const QuerySink sink = {cli_run_print, args->run};
        EMBED_CALL(executables_table.signature_print, ExecutablesCfg, .file = args->made->file, .sink = sink);
    }
    return goes;
}

// The program the build made signed, its commands in a cell of the temporary tier of this signing. 1 where the run
// goes on
EMBED_INLINE int cli_sign(const RunnerRunCtx *args)
{
    CliSigning *const signing = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*signing), g_runs_owner);
    if (signing == EMBED_NULL)
    {
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run,
                   .text = command_line_message("runner-run.signing-could-not-given"));
        *args->has_code = 0;
        *args->built = 0;
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = signing, .val = 0, .bytes = EMBED_SIZEOF(*signing)});
    const int goes = cli_sign_with(args, signing);
    g_platform_guard->buf_release(signing, g_runs_owner);
    return goes;
}

// The end of a run. The report gives the code of its last step, the pages that it wrote and the program that it made.
// The code gives back its cells and tells each waiter that the run ended
EMBED_INLINE void cli_run_end(const RunnerRunCtx *args)
{
    CliRun *run = args->run;
    const RunEvent end = {RUN_EVENT_END,      run->run,
                          EMBED_NULL,         EMBED_NULL,
                          EMBED_NULL,         args->has_code_value,
                          args->code_value,   EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = run),
                          args->pages_found,  args->pages,
                          args->created_text, EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run)};
    EMBED_CALL(run->sink.emit, EachEventCfg, .context = run->sink.context, .event = &end);
    if (run->job_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(run->job_cell, g_runs_owner);
    }
    run->job_cell = EMBED_NULL;
    run->lines = EMBED_NULL;
    cli_runs_run(run_ended_job, run);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_cli_runs_wake);
}

// The steps of the job of the run that run with its values, into `ready`, each with its type and the place of its step.
// Where the job opens a `program` and the system signs, a sign step goes before the first step that runs the program.
// The result is the count of steps
EMBED_INLINE unsigned int cli_steps_ready(const RunnerRunCtx *args)
{
    // the job read out of the run's cell for the steps' choice
    CliRunPinned pinned;
    if (!EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = args->run, .pinned = &pinned))
    {
        return 0u;
    }
    const Catalog *const catalog = &pinned.catalog;
    const CatalogJob *const job = &catalog->job[0];
    unsigned int (*const ready)[2] = args->ready;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < job->steps; at += 1u)
    {
        const CatalogStep *const step = &catalog->step[job->step_first + at];
        if (EMBED_CALL(runner_command_table.runs, RunnerCommandCfg, .catalog = catalog, .step = step,
                       .values = pinned.values))
        {
            ready[count][0] = (step->program == PROGRAM_CREATED) ? CLI_READY_CREATED : CLI_READY_NOW;
            ready[count][1] = job->step_first + at;
            count += 1u;
        }
    }
    if (args->program && executables_signs())
    {
        unsigned int place = 0u;
        while ((place < count) && (ready[place][0] != CLI_READY_CREATED))
        {
            place += 1u;
        }
        for (unsigned int at = count; at > place; at -= 1u)
        {
            ready[at][0] = ready[at - 1u][0];
            ready[at][1] = ready[at - 1u][1];
        }
        ready[place][0] = CLI_READY_SIGN;
        count += 1u;
    }
    EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    return count;
}

// The step of the job at `step`. Its command goes into `command` and its line into `displayed_out`. A `created_step`
// takes the program of the build, `made`. Then the step runs, and the code reads its end. The result is 1 where the run
// goes on
EMBED_INLINE int cli_job_step(const RunnerRunCtx *args)
{
    CliRun *const run = args->run;
    VerbaLinea displayed = {args->displayed_out, COMMAND_TEXT, 0ULL};
    // the code reads the job out of the cell of the run while it makes the command of the step
    CliRunPinned pinned;
    if (!EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        *args->has_code = 0;
        return 0;
    }
    const CatalogStep *const step = &pinned.catalog.step[args->step];
    int made = 1;
    if (args->created_step)
    {
        made = EMBED_CALL(cli_find_init, RunnerRunCtx, .run = run, .made = args->made);
        if (made)
        {
            EMBED_CALL(executables_values.run_command, ExecutablesValuesCfg, .root = run->root,
                       .file = args->made->file, .values = pinned.values, .system = step->system,
                       .command = args->command, .displayed_verba_linea_pointer = &displayed);
        }
    }
    else
    {
        char why[PATH_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        made = EMBED_CALL(runner_command_table.command, RunnerCommandCfg, .root = run->root, .catalog = &pinned.catalog,
                          .step = step, .values = pinned.values, .command = args->command, .displayed = &displayed,
                          .err_msg = &err_msg);
        if (!made)
        {
            mmgr_line_finish(&err_msg);
            EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = run, .text = why);
        }
    }
    EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    if (!made)
    {
        *args->has_code = 0;
        return 0;
    }
    mmgr_line_finish(&displayed);
    double began = 0.0;
    if (!EMBED_CALL(cli_step, RunnerRunCtx, .run = run, .command = args->command, .displayed = args->displayed_out,
                    .view_out = args->view_out, .has_code = args->has_code, .code = args->code, .step_began = &began))
    {
        *args->built = *args->built && args->created_step;
        return 0;
    }
    return EMBED_CALL(cli_after_step, RunnerRunCtx, .run = run, .created_step = args->created_step,
                      .step_began_value = began, .has_code_value = *args->has_code, .code_value = *args->code,
                      .built = args->built);
}

// the path of the program the build made, `made`, written into `created_out`: from the run's tree where it lies under
// it, else whole
EMBED_INLINE void cli_created_written(const RunnerRunCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->run->root, .cap = POOL_BYTES});
    if (EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->made->file, .other_pointer = args->run->root,
                   .size = length))
    {
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->run->root, .path = args->made->file,
                   .relative_out = args->created_out);
    }
    else
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->created_out,
                          .src = args->made->file,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->made->file, .cap = POOL_BYTES}) + 1u});
    }
}

// A run's steps taken in turn on its thread, its end reported after the last
static void cli_run_steps_within(CliRun *run)
{
    // the job read out of the run's cell for what it opens
    char opens[NAME_MAX_LEN];
    opens[0] = '\0';
    CliRunPinned pinned;
    if (EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = opens, .src = pinned.catalog.job[0].opens, .cap = EMBED_SIZEOF(opens)});
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    // the command of a step and its shown line, in a cell of the run while the step runs. Also the pages that the step
    // wrote, in a cell that the code takes at the end of the step
    typedef struct
    {
        Command command;
        char displayed[COMMAND_TEXT];
    } CliRunCommand;
    CliRunCommand *const run_command = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliRunCommand), g_runs_owner);
    if (run_command == EMBED_NULL)
    {
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = run,
                   .text = command_line_message("runner-run.not-enough-memory-command"));
        EMBED_CALL(cli_run_end, RunnerRunCtx, .run = run, .has_code_value = 0, .code_value = 0LL,
                   .pages_found = EMBED_NULL, .pages = 0u, .created_text = EMBED_NULL);
        return;
    }
    Command *const command = &run_command->command;
    char view_out[PATH_MAX_LEN];
    VerbaLinea named = {view_out, EMBED_SIZEOF(view_out), 0ULL};
    mmgr_line_put(&named, run->root);
    mmgr_line_put(&named, "/build/ui/views/");
    mmgr_line_decimal(&named, process_own(), 1u);
    mmgr_line_ch(&named, '-');
    mmgr_line_decimal(&named, run->run, 1u);
    mmgr_line_finish(&named);
    const int views = cellul.eq(&(CatenaFinitaCfg){.src = opens, .other = "views", .cap = EMBED_SIZEOF(opens)});
    const int program = cellul.eq(&(CatenaFinitaCfg){.src = opens, .other = "program", .cap = EMBED_SIZEOF(opens)});
    if (views)
    {
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = view_out);
    }
    // the steps in turn: the job's own that run with these values, the signing put before the first made program's
    unsigned int ready[CLI_RUN_STEPS + 1u][2];
    const unsigned int count =
        EMBED_CALL(cli_steps_ready, RunnerRunCtx, .run = run, .ready = ready, .program = program);
    int has_code = 1;
    long long code = 0LL;
    int built = 1;
    CliCreated made;
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = EMBED_SIZEOF(made)});
    unsigned int at = 0u;
    int going = 1;
    while (going && (at < count))
    {
        if (EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = run))
        {
            going = 0;
        }
        else if (ready[at][0] == CLI_READY_SIGN)
        {
            going = EMBED_CALL(cli_sign, RunnerRunCtx, .run = run, .made = &made, .view_out = view_out,
                               .has_code = &has_code, .code = &code, .built = &built);
        }
        else
        {
            going = EMBED_CALL(cli_job_step, RunnerRunCtx, .run = run, .step = ready[at][1],
                               .created_step = ready[at][0] == CLI_READY_CREATED, .made = &made, .command = command,
                               .displayed_out = run_command->displayed, .view_out = view_out, .has_code = &has_code,
                               .code = &code, .built = &built);
        }
        at += 1u;
    }
    g_platform_guard->buf_release(run_command, g_runs_owner);
    char (*const pages_found)[PATH_MAX_LEN] =
        views ? g_platform_guard->temporary_buf_alloc((unsigned long long)VIEWS_MAX * PATH_MAX_LEN, g_runs_owner)
              : EMBED_NULL;
    const unsigned int pages = (pages_found != EMBED_NULL)
                                   ? EMBED_CALL(cli_runner_root_internal.run_pages, CliRunnerRootCtx, .root = run->root,
                                                .view_out = view_out, .lines = run->lines, .views = pages_found)
                                   : 0u;
    const int stopped = EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = run);
    if (program && !built && !stopped &&
        EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        // the job read out of the run's cell for the advice
        const QuerySink sink = {cli_run_print, run};
        EMBED_CALL(executables_root.advice, ExecutablesRootCfg,
                   .id = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &pinned.catalog,
                                    .text_u32 = pinned.catalog.job[0].id),
                   .lines = run->lines, .sink = sink);
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    char created_text[PATH_MAX_LEN];
    const int has_created =
        program && built && !stopped && EMBED_CALL(cli_find_init, RunnerRunCtx, .run = run, .made = &made);
    if (has_created)
    {
        EMBED_CALL(cli_created_written, RunnerRunCtx, .run = run, .made = &made, .created_out = created_text);
    }
    EMBED_CALL(cli_run_end, RunnerRunCtx, .run = run, .has_code_value = has_code, .code_value = code,
               .pages_found = (const char (*)[PATH_MAX_LEN])pages_found, .pages = pages,
               .created_text = has_created ? created_text : EMBED_NULL);
    g_platform_guard->buf_release(pages_found, g_runs_owner);
}

static void cli_run_steps(void *context)
{
    // Explicit cast reads the context as the run that the thread takes
    CliRun *const run = (CliRun *)context;
    // No caller waits for the run's thread, and its steps work in cells of the pool. Thus the run holds a pass of the
    // pool, and the close of the pool stops the run first (runs_closed in runner_run.c). Where the pool refuses the
    // pass, the process ends. The run then takes no step. It still marks itself ended in the static places of the runs.
    // Thus a wait on it ends
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        cli_runs_run(run_ended_job, run);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_cli_runs_wake);
        return;
    }
    cli_run_steps_within(run);
    platform_pool_pass_left(&pass);
}

// A run's output and errors carried line by line as they come, each printed and stored, and the pages a
// job wrote found

// What one stream's carrier reads: its run, its pipe, its stream's name, and whether it ended. Also the line that it
// buffers so far, in a cell of the max that a whole carried line holds, and its size
typedef struct
{
    CliRun *run;
    unsigned long long pipe;
    const char *stream;
    int ended;
    char *pending;
    unsigned long long pending_size;
} CliTransport;
// the max bytes of one whole carried line: the call prints a longer one in pieces of this size
#define CLI_TRANSFERRED_LINE (1u << 18u)

static void cli_run_line(const CliRunnerRunStreamCtx *args)
{
    const char *text = args->text;
    const double ms = EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = args->run);
    EMBED_CALL(runner_lines.lines_append, RunnerLinesCfg, .lines = args->run->lines, .text = text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
    if (!args->run->has_first)
    {
        args->run->first = ms;
        args->run->has_first = 1;
    }
    const RunEvent event = {
        RUN_EVENT_LINE, args->run->run, EMBED_NULL, args->stream, text, 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, ms};
    EMBED_CALL(args->run->sink.emit, EachEventCfg, .context = args->run->sink.context, .event = &event);
}

typedef struct
{
    const unsigned char *at;
    const unsigned char *end;
    CliTransport *transport;
    const char *bytes;
    unsigned long long length;
    unsigned long long size;
    const char *root;
    const char *path;
    char (*views)[PATH_MAX_LEN];
    unsigned int *count;
} RunnerLinesCtx;
// the bytes of the UTF-8 sequence at `at` before `end` that is whole and in its shortest form, 0 where none is
EMBED_INLINE unsigned int json_tree_sequence(const RunnerLinesCtx *args)
{
    const unsigned char lead = args->at[0];
    unsigned int bytes;
    if (lead < 0x80u)
    {
        bytes = 1u;
    }
    else if ((lead >= 0xc2u) && (lead <= 0xdfu))
    {
        bytes = 2u;
    }
    else if ((lead >= 0xe0u) && (lead <= 0xefu))
    {
        bytes = 3u;
    }
    else if ((lead >= 0xf0u) && (lead <= 0xf4u))
    {
        bytes = 4u;
    }
    else
    {
        bytes = 0u;
    }
    if ((bytes == 0u) || ((unsigned long long)(args->end - args->at) < bytes))
    {
        return 0u;
    }
    for (unsigned int step = 1u; step < bytes; step += 1u)
    {
        if ((args->at[step] & 0xc0u) != 0x80u)
        {
            return 0u;
        }
    }
    const unsigned char second = (bytes > 1u) ? args->at[1] : 0x80u;
    const int shortest = !((lead == 0xe0u) && (second < 0xa0u)) && !((lead == 0xedu) && (second >= 0xa0u)) &&
                         !((lead == 0xf0u) && (second < 0x90u)) && !((lead == 0xf4u) && (second >= 0x90u));
    return shortest ? bytes : 0u;
}

// One line of a stream printed, without the `\r` and `\n` at its end. Each byte that starts no character becomes
// U+FFFD. The line goes into a cell of its size, with three bytes for each byte that becomes U+FFFD
EMBED_INLINE void cli_line_emit(const RunnerLinesCtx *args)
{
    unsigned long long length = args->length;
    length = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->bytes, .at = length,
                        .set = "\n\r");
    const unsigned long long capacity = (3ULL * length) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_runs_owner);
    if (text == EMBED_NULL)
    {
        return;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    const unsigned char *at = (const unsigned char *)args->bytes;
    const unsigned char *const end = at + length;
    while (at < end)
    {
        const unsigned int size = EMBED_CALL(json_tree_sequence, RunnerLinesCtx, .at = at, .end = end);
        if (size == 0u)
        {
            mmgr_line_put(&line, "\xef\xbf\xbd");
            at += 1;
            continue;
        }
        mmgr_line_put_n(&line, (const char *)at, size);
        at += size;
    }
    mmgr_line_finish(&line);
    EMBED_CALL(cli_runner_run_stream_internal.run_line, CliRunnerRunStreamCtx, .run = args->transport->run,
               .stream = args->transport->stream, .text = text);
    g_platform_guard->buf_release(text, g_runs_owner);
}

// the buffered line, with `size` bytes of `bytes` after it, printed. Where the call buffers no line or holds no buffer,
// it prints from the bytes. Else it prints from the buffer, which holds both, with a line that ends at the latest at
// the max that it holds
EMBED_INLINE void cli_pending_emit(const RunnerLinesCtx *args)
{
    const char *bytes = args->bytes;
    // the line buffers bytes only in a buffer it holds. Thus a size that is not 0 has a buffer
    if ((args->transport->pending_size == 0ULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (args->transport->pending == EMBED_NULL))
    {
        EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = bytes, .length = args->size);
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->transport->pending + args->transport->pending_size,
                            .src = bytes,
                            .bytes = (embed_word)args->size});
    EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = args->transport->pending,
               .length = args->transport->pending_size + args->size);
    args->transport->pending_size = 0ULL;
}

static Wake s_transferred_wake = WAKE_INIT;

// a stream read to its end, with each line printed as it is whole. The call prints a line of CLI_TRANSFERRED_LINE bytes
// where it reached that many with no end
EMBED_INLINE void cli_stream_lines_print(const RunnerLinesCtx *args)
{
    char piece[4096];
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                       .pipe_handle = args->transport->pipe, .piece = piece, .capacity = EMBED_SIZEOF(piece));
        if (got == 0ULL)
        {
            break;
        }
        unsigned long long from = 0ULL;
        for (unsigned long long at = 0ULL; at < got; at += 1ULL)
        {
            const unsigned long long pending_size = args->transport->pending_size + (at + 1ULL - from);
            if ((piece[at] == '\n') || (pending_size == CLI_TRANSFERRED_LINE))
            {
                EMBED_CALL(cli_pending_emit, RunnerLinesCtx, .transport = args->transport, .bytes = piece + from,
                           .size = at + 1ULL - from);
                from = at + 1ULL;
            }
        }
        if ((got > from) && (args->transport->pending != EMBED_NULL))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->transport->pending + args->transport->pending_size,
                                    .src = piece + from,
                                    .bytes = (embed_word)(got - from)});
            args->transport->pending_size += got - from;
        }
        else if (got > from)
        {
            // the call prints as it comes a stream whose cell the pool could not meet
            EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = piece + from,
                       .length = got - from);
        }
    }
    // the line buffers bytes only in a buffer it holds. Thus a size that is not 0 has a buffer
    if ((args->transport->pending_size != 0ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (args->transport->pending != EMBED_NULL))
    {
        EMBED_CALL(cli_pending_emit, RunnerLinesCtx, .transport = args->transport, .bytes = "", .size = 0ULL);
    }
}

// the ring of the jobs that read and write the end of the carrier of each error stream
static JobRing s_transferred_jobs = JOB_RING_INIT(s_transferred_jobs);

// One look at the end of a carrier as a job of the ring: the carrier, and its end as the job ends
typedef struct
{
    CliTransport *transport;
    int ended;
} CliTransportJobEnded;

// the job that marks the carrier ended
static void cli_transport_ended_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    CliTransportJobEnded *const look = (CliTransportJobEnded *)context;
    look->transport->ended = 1;
}

// the job that reads whether the carrier ended
static void cli_transport_ended_read_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    CliTransportJobEnded *const look = (CliTransportJobEnded *)context;
    look->ended = look->transport->ended;
}

static void cli_errors_stream_thread(void *context)
{
    CliTransport *const transport = (CliTransport *)context;
    EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = transport);
    CliTransportJobEnded look = {transport, 1};
    job_ring_run(&s_transferred_jobs, cli_transport_ended_set_job, &look);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_transferred_wake);
}

static void cli_run_output_relay(const CliRunnerRunSpawnedCtx *args)
{
    // the step's two carriers, retained as long as the step goes, each with a cell of the max a line holds
    CliTransport out_transport = {args->run, args->spawned->out, "stdout", 0, EMBED_NULL, 0ULL};
    CliTransport err_transport = {args->run, args->spawned->err, "stderr", 0, EMBED_NULL, 0ULL};
    out_transport.pending = g_platform_guard->temporary_buf_alloc(CLI_TRANSFERRED_LINE, g_runs_owner);
    err_transport.pending = g_platform_guard->temporary_buf_alloc(CLI_TRANSFERRED_LINE, g_runs_owner);
    CliTransport *const out = &out_transport;
    CliTransport *const err = &err_transport;
    Thread errors = {cli_errors_stream_thread, err};
    const int threaded = EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &errors);
    if (!threaded)
    {
        EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = err);
    }
    EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = out);
    // the call reads the wake before the test. Thus an end that comes between the two ends the wait at once
    CliTransportJobEnded look = {err, 0};
    while (threaded)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_transferred_wake);
        job_ring_run(&s_transferred_jobs, cli_transport_ended_read_job, &look);
        if (look.ended)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_transferred_wake, .seen = wake_seen);
    }
    g_platform_guard->buf_release(out_transport.pending, g_runs_owner);
    g_platform_guard->buf_release(err_transport.pending, g_runs_owner);
}

// a path put among the pages where it is in the tree, by its path there, once
static void cli_page_append(const RunnerLinesCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    unsigned int *count = args->count;
    char full[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = full,
                    .capacity = EMBED_SIZEOF(full)) ||
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = full))
    {
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES});
    // A path in the tree goes on past the tree's folder with a byte the system reads between a path's parts. A
    // backslash is one on Windows alone: elsewhere it is a byte of a name, as of a file beside the tree. A full path no
    // longer than the tree's folder is that folder, which is no file
    if (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = full, .other_pointer = root, .size = length) ||
        ((full[length] != '\0') && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
         (cellul.chr(&(CatenaFinitaCfg){
              .src = system_facts()->path_separators, .cap = POOL_BYTES, .byte = full[length]}) == EMBED_NULL)))
    {
        return;
    }
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = full, .relative_out = relative);
    unsigned int place = *count;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->views[at], .other = relative, .cap = POOL_BYTES}))
        {
            return;
        }
    }
    if (*count >= VIEWS_MAX)
    {
        return;
    }
    while ((place > 0u) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = args->views[place - 1u],
                                       .other_pointer = relative) > 0))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->views[place],
            .src = args->views[place - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->views[place - 1u], .cap = POOL_BYTES}) + 1u});
        place -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->views[place],
                            .src = relative,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = relative, .cap = POOL_BYTES}) + 1u});
    *count += 1u;
}

// The .html files of the view folder found
typedef struct
{
    const char *root;
    const char *folder;
    char (*views)[PATH_MAX_LEN];
    unsigned int *count;
} CliPageWalk;

static void cli_page_each(const EachNameIsFolderCfg *args)
{
    const CliPageWalk *const walk = (const CliPageWalk *)args->context;
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}), .byte = '.');
    if (!args->is_folder && (dot != EMBED_NULL) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = dot, .other = ".html", .cap = POOL_BYTES})))
    {
        char path[PATH_MAX_LEN];
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, walk->folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if (mmgr_line_finish(&line) != 0ULL)
        {
            EMBED_CALL(cli_page_append, RunnerLinesCtx, .root = walk->root, .path = path, .views = walk->views,
                       .count = walk->count);
        }
    }
}

static unsigned int cli_run_pages(const CliRunnerRootCtx *args)
{
    const char *root = args->root;
    const RunLines *lines = args->lines;
    char (*views)[PATH_MAX_LEN] = args->views;
    unsigned int count = 0u;
    CliPageWalk walk = {root, args->view_out, views, &count};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->view_out,
               .each = cli_page_each, .context_bytess = &walk);
    const unsigned int lines_count =
        EMBED_CALL(runner_lines_index.lines_count, RunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(runner_lines_index.lines_longest, RunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (lines_count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_runs_owner) : EMBED_NULL;
    for (unsigned int index = 0u; (read != EMBED_NULL) && (index < lines_count); index += 1u)
    {
        (void)EMBED_CALL(runner_lines_index.lines_read, RunnerLinesIndexCfg, .lines_read = lines, .index = index,
                         .out = read, .capacity = longest + 1ULL);
        const char *at = read;
        while (at[0] != '\0')
        {
            at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}), .set = TEXT_WHITE);
            const char *end = at;
            end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                              .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = TEXT_WHITE);
            // the word trimmed of the quotes, commas and colons about it
            const char *from = at;
            const char *to = end;
            while ((from < to) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = "\"',:", .cap = POOL_BYTES, .byte = from[0]}) != EMBED_NULL))
            {
                from += 1;
            }
            while ((to > from) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = "\"',:", .cap = POOL_BYTES, .byte = to[-1]}) != EMBED_NULL))
            {
                to -= 1;
            }
            at = end;
            if (((to - from) < 5) || (memor.cmp(&(MemoriaCfg){.src = to - 5, .other = ".html", .bytes = 5u}) != 0))
            {
                continue;
            }
            char word_text[PATH_MAX_LEN];
            char path[PATH_MAX_LEN];
            VerbaLinea line = {word_text, EMBED_SIZEOF(word_text), 0ULL};
            mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
            if (mmgr_line_finish(&line) == 0ULL)
            {
                continue;
            }
            const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = word_text) != 0ULL;
            if (whole)
            {
                memor.cpy(
                    &(MemoriaCfg){.dst = path,
                                  .src = word_text,
                                  .bytes = cellul.len(&(CatenaFinitaCfg){.src = word_text, .cap = POOL_BYTES}) + 1u});
            }
            else
            {
                EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = word_text, .joined = path);
            }
            EMBED_CALL(cli_page_append, RunnerLinesCtx, .root = root, .path = path, .views = views, .count = &count);
        }
    }
    g_platform_guard->buf_release(read, g_runs_owner);
    return count;
}

// A run started on a thread of its own, waited on, and stopped with all it started

// a free place of the runs taken for a new run, given the next number, and marked used and not stopped. The call runs
// as a job of the runs. The context is where the place goes, EMBED_NULL where every place runs
static void runs_taken_job(void *context)
{
    // Explicit cast reads the context as where the place goes
    CliRun **const taken = (CliRun **)context;
    for (unsigned int at = 0u; (*taken == EMBED_NULL) && (at < RUNNER_RUNS_MAX); at += 1u)
    {
        CliRun *const run = &s_cli_runs[at];
        if (!run->used || run->ended)
        {
            s_cli_next_run += 1ULL;
            run->run = s_cli_next_run;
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
        const CliRun *const run = &s_cli_runs[at];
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
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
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
        const CliRun *const run = &s_cli_runs[at];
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
        CliRun *const run = &s_cli_runs[at];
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

static int cli_run_cells_alloc(const CliRunnerRunCtx *args)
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
        EMBED_SIZEOF(CatalogJob) + ((unsigned long long)extent.params * EMBED_SIZEOF(Param)) +
        ((unsigned long long)extent.steps * EMBED_SIZEOF(CatalogStep)) +
        ((unsigned long long)extent.args * EMBED_SIZEOF(Arg)) +
        ((unsigned long long)extent.lists * EMBED_SIZEOF(unsigned int)) + extent.text + EMBED_SIZEOF(Values) + 64ULL;
    // the job positioned in a cell of this call, then written into the run's movable cell
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_runs_owner);
    if (cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.not-enough-memory-run"));
        return 0;
    }
    // the run's lines are rings over the run place's span of the rings block, where they punch no hole in the
    // persistent tier. The call empties them for this run
    static RunLines s_lines[RUNNER_RUNS_MAX];
    const unsigned long long place = (unsigned long long)(args->run - s_cli_runs);
    RunLines *const lines = &s_lines[place];
    memor.set(&(MemoriaCfg){.dst = lines, .val = 0, .bytes = EMBED_SIZEOF(*lines)});
    unsigned char *const span =
        EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_RUNNER_LINES) + (place * RUN_LINES_SET_BYTES);
    lines->text_bytes = span + RUN_LINES_TEXT_AT;
    lines->line_bytes = (RunnerLine *)(void *)(span + RUN_LINES_LINE_AT);
    unsigned char *at = cell;
    Values *const values = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = EMBED_SIZEOF(Values));
    memor.set(&(MemoriaCfg){.dst = values, .val = 0, .bytes = EMBED_SIZEOF(*values)});
    CatalogJob *const jobs = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = EMBED_SIZEOF(CatalogJob));
    Param *const params = EMBED_CALL(run_part, RunnerStartCtx, .at = &at,
                                     .bytes = (unsigned long long)extent.params * EMBED_SIZEOF(Param));
    CatalogStep *const steps = EMBED_CALL(run_part, RunnerStartCtx, .at = &at,
                                          .bytes = (unsigned long long)extent.steps * EMBED_SIZEOF(CatalogStep));
    Arg *const arguments =
        EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = (unsigned long long)extent.args * EMBED_SIZEOF(Arg));
    unsigned int *const lists = EMBED_CALL(run_part, RunnerStartCtx, .at = &at,
                                           .bytes = (unsigned long long)extent.lists * EMBED_SIZEOF(unsigned int));
    char *const text = EMBED_CALL(run_part, RunnerStartCtx, .at = &at, .bytes = extent.text);
    // the job's text is below an unsigned int's reach, as checked above
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &args->run->catalog, .jobs = jobs, .jobs_max = 1u,
               .params = params, .params_max = extent.params, .steps = steps, .steps_max = extent.steps,
               .request = arguments, .args_max = extent.args, .lists = lists, .lists_max = extent.lists,
               .text_out = text, .text_max = (unsigned int)extent.text);
    const CarcerMovableEntry *const stored = (EMBED_CALL(catalog_from.copy, CatalogFromCfg, .from = args->catalog,
                                                         .index = args->job, .to = &args->run->catalog) != CATALOG_NONE)
                                                 ? g_platform_guard->movable_buf_alloc(bytes, g_runs_owner)
                                                 : EMBED_NULL;
    if (stored != EMBED_NULL)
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
    args->run->catalog.job = EMBED_NULL;
    args->run->catalog.param = EMBED_NULL;
    args->run->catalog.step = EMBED_NULL;
    args->run->catalog.arg = EMBED_NULL;
    args->run->catalog.list = EMBED_NULL;
    args->run->catalog.text = EMBED_NULL;
    g_platform_guard->buf_release(cell, g_runs_owner);
    args->run->lines = lines;
    if (stored == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("runner-start.job-contains-more-than"));
        return 0;
    }
    return 1;
}

static int cli_run_pinned(const CliRunnerRunCtx *args)
{
    CliRunPinned *const pinned = args->pinned;
    const CliRun *const run = args->run;
    pinned->cell = (run->job_cell != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(run->job_bytes, g_runs_owner)
                                                 : EMBED_NULL;
    if (pinned->cell == EMBED_NULL)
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

static void cli_run_unpinned(const CliRunnerRunCtx *args)
{
    g_platform_guard->buf_release(args->pinned->cell, g_runs_owner);
    args->pinned->cell = EMBED_NULL;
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
        VerbaLinea displayed = {cell->displayed, EMBED_SIZEOF(cell->displayed), 0ULL};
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
    CliRun *run = EMBED_NULL;
    cli_runs_run(runs_taken_job, &run);
    if (run == EMBED_NULL)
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
        .cell = run->job_cell, .offset = run->values_at, .src = args->values, .bytes = EMBED_SIZEOF(*args->values)});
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
                            EMBED_NULL,
                            EMBED_NULL,
                            0,
                            0LL,
                            0,
                            EMBED_NULL,
                            0u,
                            EMBED_NULL,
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
    CliRunsStartCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_runs_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_runs_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_runs_owner);
    return done;
}

void runner_runs_wait(const RunnerErrMsgRunNumberCfg *args)
{
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_cli_runs_wake);
        CliRunsLook look = {args->run_number, 0, 0ULL, 0ULL};
        cli_runs_run(runs_going_job, &look);
        if (!look.going)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_cli_runs_wake, .seen = wake_seen);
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
