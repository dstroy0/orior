// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_run.c: the steps of a job, which run one after another on a thread of their own. The code starts the process
// of each step, carries its lines and reads its exit. It finds, signs and runs the program that a build made. It also
// stops a run with all that the run started
#include "../../../../includes/arith/arith.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../programs/binary.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "runner_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

// The program that the build made. The code finds it one time, from the lines of the steps before. When the code finds
// it, the report tells what it loads and how it compares. The result is 1 with its path in `file`, or 0 with why in
// `why`
typedef struct
{
    int looked;
    int found;
    char file[CLI_PATH_MAX_LEN];
    char why[CLI_PATH_MAX_LEN];
} CliCreated;
// the runs open and the next run's number, each read and written in a job of the runs. Then whether runs share this
// process's console, an atomic word, and the wake over the runs
CliRun g_cli_runs[CLI_RUNS_MAX];
unsigned long long g_cli_next_run;
static embed_atomic_u32 s_attached;
CliWake g_cli_runs_wake = CLI_WAKE_INIT;

// The jobs of the runs, one at a time, on a claim and job ring of their own
static CliJobRing s_runs_jobs = CLI_JOB_RING_INIT(s_runs_jobs);

void cli_runs_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_runs_jobs, run, context);
}

void cli_runs_attach(void)
{
    EMBED_ATOMIC_STORE(&s_attached, 1u);
}

double cli_run_since(const CliRunnerCtx *args)
{
    // the clock that only goes forward, read to the millisecond
    return (double)(cli_clock_milliseconds() - args->run_read->began);
}

typedef struct
{
    const CliRun *run_read;
    CliRun *run;
    const char *text;
    CliCreated *made;
    CliCommand *command;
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
    const char (*pages_found)[CLI_PATH_MAX_LEN];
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
    const CliCommand *command;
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
    const CliCommand *const command = spawn->command;
    spawn->stopped = (EMBED_ATOMIC_LOAD(&run->stopped) != 0u);
    if (spawn->stopped)
    {
        return;
    }
    spawn->started =
        EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = spawn->spawned,
                   .words = command->words.word_text, .folder = command->has_folder ? command->folder : NULL,
                   .settings = command->setting, .count = command->settings,
                   .detached = (EMBED_ATOMIC_LOAD(&s_attached) == 0u), .err_msg = spawn->err_msg);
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
static void cli_run_print(const CliEachLineSizeCfg *args)
{
    const char *text = args->line;
    char line[CLI_PATH_MAX_LEN * 4u];
    VerbaLinea line_out = {line, sizeof(line), 0ULL};
    mmgr_line_put_n(&line_out, text, args->size);
    mmgr_line_finish(&line_out);
    EMBED_CALL(cli_runner_run_stream_internal.run_line, CliRunnerRunStreamCtx, .run = (CliRun *)args->context,
               .stream = "stderr", .text = line);
}

EMBED_INLINE void cli_run_print_text(const RunnerRunCtx *args)
{
    EMBED_CALL(cli_run_print, CliEachLineSizeCfg, .context = args->run, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}));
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
    const char *const id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &pinned.catalog,
                                      .text_u32 = pinned.catalog.job[0].id);
    VerbaLinea why = {args->made->why, sizeof(args->made->why), 0ULL};
    args->made->found =
        EMBED_CALL(cli_executables_path.init, CliExecutablesPathCfg, .root = args->run->root, .id = id,
                   .values = pinned.values, .lines = args->run->lines, .path = args->made->file, .err_msg = &why);
    mmgr_line_finish(&why);
    if (args->made->found)
    {
        // the folders of the PATH every step runs with, in the cell the process holds them in
        const CliToolchainsFolders folders = cli_toolchains_run_folders();
        EMBED_CALL(cli_binary_path_orior_path_count.print, CliBinaryPathOriorPathCountCfg, .path = args->made->file,
                   .orior_path = folders.cell, .count = folders.count, .sink = sink);
        EMBED_CALL(cli_executables_root.built_advice, CliExecutablesRootCfg, .root = args->run->root, .id = id,
                   .lines = args->run->lines, .sink = sink);
        EMBED_CALL(cli_executables_table.compare_build, CliExecutablesCfg, .root = args->run->root, .id = id,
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
    CliCommand *command = args->command;
    int *has_code = args->has_code;
    long long *code = args->code;
    double *step_began = args->step_began;
    const CliRunEvent line = {CLI_RUN_EVENT_LINE,
                              run->run,
                              NULL,
                              "command",
                              args->displayed,
                              0,
                              0LL,
                              0,
                              NULL,
                              0u,
                              NULL,
                              EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run)};
    EMBED_CALL(run->sink.emit, CliEachEventCfg, .context = run->sink.context, .event = &line);
    // the job read out of the run's cell for what it opens
    CliRunPinned pinned;
    const int opens_views =
        EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned) &&
        cellul.eq(&(CatenaFinitaCfg){.src = pinned.catalog.job[0].opens, .other = "views", .cap = CLI_POOL_BYTES});
    if (pinned.cell != NULL)
    {
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    if (opens_views)
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->view_out);
        EMBED_CALL(cli_runner_command_name.command_set, CliRunnerCommandNameCfg, .command = command, .name = "VIEW_OUT",
                   .value = args->view_out);
    }
    EMBED_CALL(cli_runner_command_name.command_set, CliRunnerCommandNameCfg, .command = command,
               .name = "PYTHONUNBUFFERED", .value = "1");
    EMBED_CALL(cli_runner_command_name.command_set, CliRunnerCommandNameCfg, .command = command,
               .name = "PYTHONIOENCODING", .value = "utf-8");
    if (!EMBED_CALL(cli_runner_name_command.command_sets, CliRunnerNameCommandCfg, .command_read = command,
                    .name = "PATH"))
    {
        // the PATH every step runs with, in a cell of the temporary tier for the call; the command keeps its own copy
        char *const path = g_platform_guard->temporary_buf_alloc(CLI_PATH_TEXT, g_cli_runs_owner);
        if (path != NULL)
        {
            EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = path,
                       .size = CLI_PATH_TEXT);
            EMBED_CALL(cli_runner_command_name.command_set, CliRunnerCommandNameCfg, .command = command, .name = "PATH",
                       .value = path);
            g_platform_guard->buf_release(path, g_cli_runs_owner);
        }
    }
    char number[24];
    VerbaLinea named = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&named, run->run, 1u);
    mmgr_line_finish(&named);
    // the number of the run goes in the environment of the step. A command that can reach a window on the tree sees
    // that it belongs to a job, and runs in place
    EMBED_CALL(cli_runner_command_name.command_set, CliRunnerCommandNameCfg, .command = command,
               .name = CLI_RUN_VARIABLE, .value = number);
    *step_began = EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run);
    // the call looks at the run last, and joins the process to it, in one job of the runs. Stop marks the run and then
    // reads it in a job. Thus it either finds the process there or prevents its start
    PlatformProgram spawned;
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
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
        char line_text[CLI_PATH_MAX_LEN + 32u];
        VerbaLinea could = {line_text, sizeof(line_text), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "runner-run.could-not-start",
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
    const long long exit_code = EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    cli_runs_run(run_unspawned_job, run);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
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
        const char *const id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &pinned.catalog,
                                          .text_u32 = pinned.catalog.job[0].id);
        if (args->run->has_first)
        {
            char line[96];
            VerbaLinea line_out = {line, sizeof(line), 0ULL};
            const double after = args->run->first - args->step_began_value;
            char milliseconds[32];
            VerbaLinea milliseconds_line = {milliseconds, sizeof(milliseconds), 0ULL};
            mmgr_line_decimal_signed(&milliseconds_line, arith_round_whole(after));
            (void)mmgr_line_finish(&milliseconds_line);
            cli_message_put(&(CliMessageCfg){.id = "runner-run.first-output",
                                             .out = &line_out,
                                             .names = (const char *const[]){"milliseconds"},
                                             .values = (const char *const[]){milliseconds},
                                             .count = 1u});
            mmgr_line_finish(&line_out);
            EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run, .text = line);
        }
        const QuerySink sink = {cli_run_print, args->run};
        EMBED_CALL(cli_executables_root.run_result_advice, CliExecutablesRootCfg, .root = args->run->root, .id = id,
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
    CliCommand commands[4];
    char displayed[4][CLI_PATH_MAX_LEN * 4u];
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
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int steps =
        EMBED_CALL(cli_executables_err_msg.sign_steps, CliExecutablesErrMsgCfg, .file = args->made->file,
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
        EMBED_CALL(cli_executables_table.signature_print, CliExecutablesCfg, .file = args->made->file, .sink = sink);
    }
    return goes;
}

// The program the build made signed, its commands in a cell of the temporary tier of this signing. 1 where the run
// goes on
EMBED_INLINE int cli_sign(const RunnerRunCtx *args)
{
    CliSigning *const signing = g_platform_guard->temporary_buf_alloc(sizeof(*signing), g_cli_runs_owner);
    if (signing == NULL)
    {
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = args->run,
                   .text = cli_message("runner-run.signing-could-not-given"));
        *args->has_code = 0;
        *args->built = 0;
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = signing, .val = 0, .bytes = sizeof(*signing)});
    const int goes = cli_sign_with(args, signing);
    g_platform_guard->buf_release(signing, g_cli_runs_owner);
    return goes;
}

// The end of a run. The report gives the code of its last step, the pages that it wrote and the program that it made.
// The code gives back its cells and tells each waiter that the run ended
EMBED_INLINE void cli_run_end(const RunnerRunCtx *args)
{
    CliRun *run = args->run;
    const CliRunEvent end = {CLI_RUN_EVENT_END,
                             run->run,
                             NULL,
                             NULL,
                             NULL,
                             args->has_code_value,
                             args->code_value,
                             EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = run),
                             args->pages_found,
                             args->pages,
                             args->created_text,
                             EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = run)};
    EMBED_CALL(run->sink.emit, CliEachEventCfg, .context = run->sink.context, .event = &end);
    if (run->job_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(run->job_cell, g_cli_runs_owner);
    }
    run->job_cell = NULL;
    run->lines = NULL;
    cli_runs_run(run_ended_job, run);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &g_cli_runs_wake);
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
    const CliCatalog *const catalog = &pinned.catalog;
    const CliJob *const job = &catalog->job[0];
    unsigned int (*const ready)[2] = args->ready;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < job->steps; at += 1u)
    {
        const CliStep *const step = &catalog->step[job->step_first + at];
        if (EMBED_CALL(cli_runner_command_table.runs, CliRunnerCommandCfg, .catalog = catalog, .step = step,
                       .values = pinned.values))
        {
            ready[count][0] = (step->program == CLI_PROGRAM_CREATED) ? CLI_READY_CREATED : CLI_READY_NOW;
            ready[count][1] = job->step_first + at;
            count += 1u;
        }
    }
    if (args->program && cli_executables_signs())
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
    VerbaLinea displayed = {args->displayed_out, CLI_COMMAND_TEXT, 0ULL};
    // the code reads the job out of the cell of the run while it makes the command of the step
    CliRunPinned pinned;
    if (!EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        *args->has_code = 0;
        return 0;
    }
    const CliStep *const step = &pinned.catalog.step[args->step];
    int made = 1;
    if (args->created_step)
    {
        made = EMBED_CALL(cli_find_init, RunnerRunCtx, .run = run, .made = args->made);
        if (made)
        {
            EMBED_CALL(cli_executables_values.run_command, CliExecutablesValuesCfg, .root = run->root,
                       .file = args->made->file, .values = pinned.values, .system = step->system,
                       .command = args->command, .displayed_verba_linea_pointer = &displayed);
        }
    }
    else
    {
        char why[CLI_PATH_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        made = EMBED_CALL(cli_runner_command_table.command, CliRunnerCommandCfg, .root = run->root,
                          .catalog = &pinned.catalog, .step = step, .values = pinned.values, .command = args->command,
                          .displayed = &displayed, .err_msg = &err_msg);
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
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->run->root, .cap = CLI_POOL_BYTES});
    if (EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->made->file, .other_pointer = args->run->root,
                   .size = length))
    {
        EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .root = args->run->root, .path = args->made->file,
                   .relative_out = args->created_out);
    }
    else
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->created_out,
            .src = args->made->file,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->made->file, .cap = CLI_POOL_BYTES}) + 1u});
    }
}

// A run's steps taken in turn on its thread, its end reported after the last
static void cli_run_steps_within(CliRun *run)
{
    // the job read out of the run's cell for what it opens
    char opens[CLI_NAME_MAX_LEN];
    opens[0] = '\0';
    CliRunPinned pinned;
    if (EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = opens, .src = pinned.catalog.job[0].opens, .cap = sizeof(opens)});
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    // the command of a step and its shown line, in a cell of the run while the step runs. Also the pages that the step
    // wrote, in a cell that the code takes at the end of the step
    typedef struct
    {
        CliCommand command;
        char displayed[CLI_COMMAND_TEXT];
    } CliRunCommand;
    CliRunCommand *const run_command = g_platform_guard->temporary_buf_alloc(sizeof(CliRunCommand), g_cli_runs_owner);
    if (run_command == NULL)
    {
        EMBED_CALL(cli_run_print_text, RunnerRunCtx, .run = run,
                   .text = cli_message("runner-run.not-enough-memory-command"));
        EMBED_CALL(cli_run_end, RunnerRunCtx, .run = run, .has_code_value = 0, .code_value = 0LL, .pages_found = NULL,
                   .pages = 0u, .created_text = NULL);
        return;
    }
    CliCommand *const command = &run_command->command;
    char view_out[CLI_PATH_MAX_LEN];
    VerbaLinea named = {view_out, sizeof(view_out), 0ULL};
    mmgr_line_put(&named, run->root);
    mmgr_line_put(&named, "/build/ui/views/");
    mmgr_line_decimal(&named, cli_process_own(), 1u);
    mmgr_line_ch(&named, '-');
    mmgr_line_decimal(&named, run->run, 1u);
    mmgr_line_finish(&named);
    const int views = cellul.eq(&(CatenaFinitaCfg){.src = opens, .other = "views", .cap = sizeof(opens)});
    const int program = cellul.eq(&(CatenaFinitaCfg){.src = opens, .other = "program", .cap = sizeof(opens)});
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
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = sizeof(made)});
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
    g_platform_guard->buf_release(run_command, g_cli_runs_owner);
    char (*const pages_found)[CLI_PATH_MAX_LEN] =
        views ? g_platform_guard->temporary_buf_alloc((unsigned long long)CLI_VIEWS_MAX * CLI_PATH_MAX_LEN,
                                                      g_cli_runs_owner)
              : NULL;
    const unsigned int pages = (pages_found != NULL)
                                   ? EMBED_CALL(cli_runner_root_internal.run_pages, CliRunnerRootCtx, .root = run->root,
                                                .view_out = view_out, .lines = run->lines, .views = pages_found)
                                   : 0u;
    const int stopped = EMBED_CALL(cli_stopping, RunnerRunCtx, .run_read = run);
    if (program && !built && !stopped &&
        EMBED_CALL(cli_runner_run_internal.run_pinned, CliRunnerRunCtx, .run = run, .pinned = &pinned))
    {
        // the job read out of the run's cell for the advice
        const QuerySink sink = {cli_run_print, run};
        EMBED_CALL(cli_executables_root.advice, CliExecutablesRootCfg,
                   .id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &pinned.catalog,
                                    .text_u32 = pinned.catalog.job[0].id),
                   .lines = run->lines, .sink = sink);
        EMBED_CALL(cli_runner_run_internal.run_unpinned, CliRunnerRunCtx, .pinned = &pinned);
    }
    char created_text[CLI_PATH_MAX_LEN];
    const int has_created =
        program && built && !stopped && EMBED_CALL(cli_find_init, RunnerRunCtx, .run = run, .made = &made);
    if (has_created)
    {
        EMBED_CALL(cli_created_written, RunnerRunCtx, .run = run, .made = &made, .created_out = created_text);
    }
    EMBED_CALL(cli_run_end, RunnerRunCtx, .run = run, .has_code_value = has_code, .code_value = code,
               .pages_found = (const char (*)[CLI_PATH_MAX_LEN])pages_found, .pages = pages,
               .created_text = has_created ? created_text : NULL);
    g_platform_guard->buf_release(pages_found, g_cli_runs_owner);
}

void cli_run_steps(void *context)
{
    // Explicit cast reads the context as the run that the thread takes
    CliRun *const run = (CliRun *)context;
    // No caller waits for the run's thread, and its steps work in cells of the pool. Thus the run holds a pass of the
    // pool, and the close of the pool stops the run first (runs_closed in runner_start.c). Where the pool refuses the
    // pass, the process ends. The run then takes no step. It still marks itself ended in the static places of the runs.
    // Thus a wait on it ends
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        cli_runs_run(run_ended_job, run);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &g_cli_runs_wake);
        return;
    }
    cli_run_steps_within(run);
    platform_pool_pass_left(&pass);
}
