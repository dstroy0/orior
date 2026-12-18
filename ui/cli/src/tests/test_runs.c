// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runs.c: a run of a tree's tests, started with its Python's and cargo's processes over the machine's cores. The
// call reports what each process receives. The run ends once its processes do, with its coverage and its counts
// reported
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../machine/cores.h"
#include "../../../../includes/executables/executables.h"
#include "test_runs_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

embed_atomic_u32 g_cli_test_stopped;

static CliTestRun *s_runs[CLI_TEST_RUNS];
static CliWake s_runs_wake = CLI_WAKE_INIT;
static CliTestRun *s_going;
static unsigned long long s_last;
static embed_atomic_u64 s_scratch;

// The jobs that read and write the places of the runs, the run that goes, the last number and each run's reports.
// They run one at a time, on a claim and job ring of their own
static CliJobRing s_tests_jobs = CLI_JOB_RING_INIT(s_tests_jobs);

// `run` with `context` run as one job of the tests ring
static void tests_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_tests_jobs, run, context);
}

int cli_test_stop(void)
{
    const int stopped = (EMBED_ATOMIC_LOAD(&g_cli_test_stopped) != 0u);
    return stopped;
}

static const char *cli_test_append_run(const CliTestRunsRunTextCtx *args)
{
    const char *put = "";
    if (args->run->used + args->length + 1ULL <= CLI_TEST_TEXT)
    {
        char *const at = args->run->text + args->run->used;
        memor.cpy(&(MemoriaCfg){.dst = at, .src = args->text, .bytes = args->length});
        at[args->length] = '\0';
        args->run->used += args->length + 1ULL;
        put = at;
    }
    return put;
}

// One call of cli_test_append as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunTextCtx *args;
    const char *result;
} CliTestsJobTestAppend;

// the job of cli_test_append, run by the thread that holds the claim of the tests
static void cli_test_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestAppend *const call = (CliTestsJobTestAppend *)context;
    call->result = cli_test_append_run(call->args);
}

const char *cli_test_append(const CliTestRunsRunTextCtx *args)
{
    CliTestsJobTestAppend call = {args, ""};
    tests_run(cli_test_append_job, &call);
    return call.result;
}

static void cli_test_outcome_count_run(const CliTestRunsRunLengthCtx *args)
{
    args->run->passed +=
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "passed", .cap = CLI_POOL_BYTES})) ? 1ULL : 0ULL;
    args->run->failed +=
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "failed", .cap = CLI_POOL_BYTES})) ? 1ULL : 0ULL;
    args->run->skipped +=
        ((!cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "passed", .cap = CLI_POOL_BYTES})) &&
         (!cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "failed", .cap = CLI_POOL_BYTES})))
            ? 1ULL
            : 0ULL;
}

// One call of cli_test_outcome_count as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
} CliTestsJobTestOutcomeCount;

// the job of cli_test_outcome_count, run by the thread that holds the claim of the tests
static void cli_test_outcome_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTestsJobTestOutcomeCount *const call = (const CliTestsJobTestOutcomeCount *)context;
    cli_test_outcome_count_run(call->args);
}

void cli_test_outcome_count(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestOutcomeCount call = {args};
    tests_run(cli_test_outcome_count_job, &call);
}

static void cli_test_message_set_run(const CliTestRunsRunTextCtx *args)
{
    if (args->run->message[0] == '\0')
    {
        VerbaLinea line = {args->run->message, sizeof(args->run->message), 0ULL};
        mmgr_line_put_n(&line, args->text, args->length);
        mmgr_line_finish(&line);
    }
}

// One call of cli_test_message_set as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunTextCtx *args;
} CliTestsJobTestMessageSet;

// the job of cli_test_message_set, run by the thread that holds the claim of the tests
static void cli_test_message_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTestsJobTestMessageSet *const call = (const CliTestsJobTestMessageSet *)context;
    cli_test_message_set_run(call->args);
}

void cli_test_message_set(const CliTestRunsRunTextCtx *args)
{
    CliTestsJobTestMessageSet call = {args};
    tests_run(cli_test_message_set_job, &call);
}

typedef struct
{
    const CliTestRun *run;
    unsigned int worker;
    const char *name;
    unsigned long long length;
    const char *root;
    unsigned int python_count;
    unsigned int rust_count;
    int cover;
    char *python;
    int *pytest;
    VerbaLinea *err_msg;
} TestRunsCtx;
// the place in the run's table where the call receives a process's name, or the empty place that it would take.
// CLI_TEST_SEEN_MAX where the table is full
EMBED_INLINE unsigned int test_seen_position(const TestRunsCtx *args)
{
    unsigned long long hash = 1469598103934665603ULL ^ args->worker;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->name[at]) * 1099511628211ULL;
    }
    for (unsigned int probe = 0u; probe < CLI_TEST_SEEN_MAX; probe += 1u)
    {
        const unsigned int place = (unsigned int)((hash + probe) % CLI_TEST_SEEN_MAX);
        const unsigned long long name_at = args->run->seen_name[place];
        // a name stored is its process's number, the name, and a 0, from one past its place in the texts
        if ((name_at == 0ULL) ||
            (((unsigned char)args->run->seen_text[name_at - 1ULL] == args->worker) &&
             EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->run->seen_text + name_at,
                        .other_pointer = args->name, .size = args->length) &&
             (args->run->seen_text[name_at + args->length] == '\0')))
        {
            return place;
        }
    }
    return CLI_TEST_SEEN_MAX;
}

static int cli_test_visit_run(const CliTestRunsRunLengthCtx *args)
{
    const unsigned int place = EMBED_CALL(test_seen_position, TestRunsCtx, .run = args->run, .worker = args->worker_u32,
                                          .name = args->name, .length = args->length);
    int fresh = 0;
    if ((place < CLI_TEST_SEEN_MAX) && (args->run->seen_name[place] == 0ULL) &&
        (args->run->seen_used + args->length + 2ULL <= CLI_TEST_SEEN_TEXT_MAX))
    {
        args->run->seen_text[args->run->seen_used] = (char)args->worker_u32;
        memor.cpy(&(MemoriaCfg){
            .dst = args->run->seen_text + args->run->seen_used + 1ULL, .src = args->name, .bytes = args->length});
        args->run->seen_text[args->run->seen_used + 1ULL + args->length] = '\0';
        args->run->seen_name[place] = args->run->seen_used + 1ULL;
        args->run->seen_outcome[place] = args->outcome;
        args->run->seen_used += args->length + 2ULL;
        args->run->workers[args->worker_u32].seen_count += 1u;
        fresh = 1;
    }
    return fresh;
}

// One call of cli_test_visit as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
    int result;
} CliTestsJobTestVisit;

// the job of cli_test_visit, run by the thread that holds the claim of the tests
static void cli_test_visit_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestVisit *const call = (CliTestsJobTestVisit *)context;
    call->result = cli_test_visit_run(call->args);
}

int cli_test_visit(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestVisit call = {args, 0};
    tests_run(cli_test_visit_job, &call);
    return call.result;
}

static const char *cli_test_seen_outcome_run(const CliTestRunsRunLengthCtx *args)
{
    const unsigned int place = EMBED_CALL(test_seen_position, TestRunsCtx, .run = args->run, .worker = args->worker_u32,
                                          .name = args->name, .length = args->length);
    const char *const outcome =
        ((place < CLI_TEST_SEEN_MAX) && (args->run->seen_name[place] != 0ULL)) ? args->run->seen_outcome[place] : NULL;
    return outcome;
}

// One call of cli_test_seen_outcome as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
    const char *result;
} CliTestsJobTestSeenOutcome;

// the job of cli_test_seen_outcome, run by the thread that holds the claim of the tests
static void cli_test_seen_outcome_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestSeenOutcome *const call = (CliTestsJobTestSeenOutcome *)context;
    call->result = cli_test_seen_outcome_run(call->args);
}

const char *cli_test_seen_outcome(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestSeenOutcome call = {args, NULL};
    tests_run(cli_test_seen_outcome_job, &call);
    return call.result;
}

int cli_test_seen_any(const CliTestRunsRunLengthCtx *args)
{
    const int any = (args->run->workers[args->worker_u32].seen_count > 0u);
    return any;
}

void cli_test_result_emit(const CliTestRunsOutcomeCtx *args)
{
    VerbaLinea out = {args->worker->event, sizeof(args->worker->event), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"result\",\"run\":");
    mmgr_line_decimal(&out, args->worker->run->number, 1u);
    mmgr_line_put(&out, ",\"outcome\":{\"id\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->id,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&out, ",\"outcome\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &out, .text = args->outcome,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->outcome, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&out, ",\"message\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->message, .length = args->message_size);
    mmgr_line_put(&out, ",\"file\":");
    if (args->file == NULL)
    {
        mmgr_line_put(&out, "null");
    }
    else
    {
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)args->file,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = CLI_POOL_BYTES}));
    }
    mmgr_line_put(&out, ",\"line\":");
    if (args->line_i64 < 0LL)
    {
        mmgr_line_put(&out, "null");
    }
    else
    {
        mmgr_line_decimal(&out, (unsigned long long)args->line_i64, 1u);
    }
    mmgr_line_put(&out, ",\"seconds\":");
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out, .value_f64 = args->seconds);
    mmgr_line_put(&out, "}}");
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(args->worker->run->sink.emit, CliEachJsonSizeCfg, .context = args->worker->run->sink.context,
                   .json = out.out, .size = out.at);
    }
}

// the run no more the run that goes, as a job of the tests ring
static void test_unwent_job(void *context)
{
    // Explicit cast reads the context as the run
    const CliTestRun *const run = (const CliTestRun *)context;
    s_going = (s_going == run) ? NULL : s_going;
}

// the run's place given back, as a job of the tests ring
static void test_placed_free_job(void *context)
{
    // Explicit cast reads the context as the run
    const CliTestRun *const run = (const CliTestRun *)context;
    s_runs[run->place] = NULL;
}

// a run ended once each of its threads did. That is its coverage reported, its processes waited for, and its counts and
// what it reports reported. Also its folder taken away, and its place given back
static void test_end(void *context)
{
    CliTestRun *const run = (CliTestRun *)context;
    // each process's reader and the reader of its errors are jobs of the jobs' ring of threads.c, waited on their
    // tickets
    for (unsigned int at = 0u; at < run->worker_count; at += 1u)
    {
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &run->workers[at].thread);
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &run->workers[at].error_thread);
    }
    // No caller waits for the terminator, and its report works in cells, and so the report takes a pass of the pool.
    // Where the pool closed, the process ends, and the run reports nothing
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(cli_test_runs_run_text_internal.test_coverage_emit, CliTestRunsRunTextCtx, .run = run);
    for (unsigned int at = 0u; at < run->worker_count; at += 1u)
    {
        CliTestWorker *const worker = &run->workers[at];
        if (worker->spawned.process != 0ULL)
        {
            (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &worker->spawned);
            EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &worker->spawned);
        }
    }
    const int stopped = (EMBED_ATOMIC_LOAD(&g_cli_test_stopped) != 0u);
    tests_run(test_unwent_job, run);
    char done[CLI_TEST_MESSAGE_MAX_LEN + 512u];
    VerbaLinea out = {done, sizeof(done), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"done\",\"run\":");
    mmgr_line_decimal(&out, run->number, 1u);
    mmgr_line_put(&out, ",\"passed\":");
    mmgr_line_decimal(&out, run->passed, 1u);
    mmgr_line_put(&out, ",\"failed\":");
    mmgr_line_decimal(&out, run->failed, 1u);
    mmgr_line_put(&out, ",\"skipped\":");
    mmgr_line_decimal(&out, run->skipped, 1u);
    mmgr_line_put(&out, ",\"seconds\":");
    EMBED_CALL(cli_json_tree_out_value.json_double, CliJsonTreeOutValueCfg, .out = &out,
               .value_f64 = (double)(cli_clock_milliseconds() - run->started) / 1000.0);
    mmgr_line_put(&out, ",\"message\":");
    const char *const message = stopped ? cli_message("test-runs.stopped") : run->message;
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)message,
               .length = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = CLI_POOL_BYTES}));
    mmgr_line_ch(&out, '}');
    EMBED_CALL(run->sink.emit, CliEachJsonSizeCfg, .context = run->sink.context, .json = out.out, .size = out.at);
    if (run->scratch[0] != '\0')
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = run->scratch);
    }
    tests_run(test_placed_free_job, run);
    platform_pool_pass_left(&pass);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_runs_wake);
}

// the run that goes taken and made none, as a job of the tests ring
static void test_stopped_job(void *context)
{
    // Explicit cast reads the context as where the run goes
    const CliTestRun **const run = (const CliTestRun **)context;
    *run = s_going;
    s_going = NULL;
}

void cli_test_runs_stop(void)
{
    EMBED_ATOMIC_STORE(&g_cli_test_stopped, 1u);
    // the run that goes taken in a job, and its processes ended after it
    const CliTestRun *run = NULL;
    tests_run(test_stopped_job, &run);
    for (unsigned int at = 0u; (run != NULL) && (at < run->worker_count); at += 1u)
    {
        if (run->workers[at].spawned.process != 0ULL)
        {
            EMBED_CALL(cli_cols_internal.spawn_kill, CliColsCtx, .spawned_read = &run->workers[at].spawned);
        }
    }
}

// a run's record holds the wake that its workers wait on. Thus the records stay fixed outside the pool, one for each
// run place. There they punch no hole in the persistent tier
static CliTestRun s_places[CLI_TEST_RUNS];

// the first free place of the runs taken into `context`, CLI_TEST_RUNS where every place runs, as a job of the tests
// ring
static void test_placed_job(void *context)
{
    // Explicit cast reads the context as where the place goes
    unsigned int *const at = (unsigned int *)context;
    *at = 0u;
    while ((*at < CLI_TEST_RUNS) && (s_runs[*at] != NULL))
    {
        *at += 1u;
    }
    if (*at < CLI_TEST_RUNS)
    {
        s_runs[*at] = &s_places[*at];
    }
}

// the run given the next number and made the run that goes, as a job of the tests ring
static void test_going_job(void *context)
{
    // Explicit cast reads the context as the run
    CliTestRun *const run = (CliTestRun *)context;
    s_last += 1ULL;
    run->number = s_last;
    s_going = run;
}

// a place for a run taken once one is free, the run a cell given back as it ends, made empty, its number the next. The
// run, or NULL where no capacity for it remains
static CliTestRun *test_run_alloc(void)
{
    CliTestRun *run = NULL;
    unsigned int at = CLI_TEST_RUNS;
    while (at == CLI_TEST_RUNS)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_runs_wake);
        tests_run(test_placed_job, &at);
        if (at == CLI_TEST_RUNS)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_runs_wake, .seen = wake_seen);
        }
    }
    run = &s_places[at];
    run->place = at;
    tests_run(test_going_job, run);
    EMBED_ATOMIC_STORE(&g_cli_test_stopped, 0u);
    run->passed = 0ULL;
    run->failed = 0ULL;
    run->skipped = 0ULL;
    run->message[0] = '\0';
    run->worker_count = 0u;
    run->named_count = 0u;
    run->shares = 0u;
    run->used = 0ULL;
    run->seen_used = 0ULL;
    run->scratch[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = run->seen_name, .val = 0, .bytes = sizeof(run->seen_name)});
    return run;
}

// what is wrong with the given tests before a run starts, reported. 1 where nothing is, with the Python into `python`
// where the caller gives Python's tests. Also whether it has pytest, into `pytest`
EMBED_INLINE int test_check(const TestRunsCtx *args)
{
    const char *root = args->root;
    char *python = args->python;
    int *pytest = args->pytest;
    VerbaLinea *err_msg = args->err_msg;
    if (args->cover && (args->rust_count > 0u))
    {
        mmgr_line_put(err_msg, cli_message("test-runs.coverage-recorded-python-s"));
        return 0;
    }
    char cargo[CLI_PATH_MAX_LEN];
    if ((args->rust_count > 0u) && !EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "rust",
                                               .name = "cargo", .path = cargo, .err_msg = err_msg))
    {
        return 0;
    }
    python[0] = '\0';
    if ((args->python_count > 0u) && !EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(err_msg, cli_message("test-runs.no-python-found-run"));
        return 0;
    }
    *pytest = (python[0] != '\0') && EMBED_CALL(cli_test_runs_python_internal.test_has_pytest, CliTestRunsPythonCtx,
                                                .python = python, .root = root);
    if (args->cover && !*pytest)
    {
        mmgr_line_put(err_msg, cli_message("test-runs.coverage-recorded-run-pytest"));
        return 0;
    }
    return 1;
}

int cli_test_runs_start(const CliTestRunsRootCfg *args)
{
    const char *root = args->root;
    const char *const *supplied = args->supplied;
    unsigned int count = args->count;
    CliJsonSink sink = args->sink;
    unsigned long long *number = args->number;
    static const char *s_rust[CLI_TEST_NAMED];
    static const char *s_python[CLI_TEST_NAMED];
    // the run records each path relative to the tree, and a window with no tree passes none
    if (root == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("root.no-folder-open"));
        return 0;
    }
    cli_test_runs_stop();
    if (count == 0u)
    {
        mmgr_line_put(args->err_msg, cli_message("test-runs.no-test-given-run"));
        return 0;
    }
    unsigned int rust_count = 0u;
    unsigned int python_count = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = supplied[at]) &&
            (rust_count < CLI_TEST_NAMED))
        {
            s_rust[rust_count] = supplied[at];
            rust_count += 1u;
        }
        else if (!EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = supplied[at]) &&
                 (python_count < CLI_TEST_NAMED))
        {
            s_python[python_count] = supplied[at];
            python_count += 1u;
        }
    }
    char python[CLI_PATH_MAX_LEN];
    int pytest = 0;
    if (!EMBED_CALL(test_check, TestRunsCtx, .root = root, .python_count = python_count, .rust_count = rust_count,
                    .cover = args->cover, .python = python, .pytest = &pytest, .err_msg = args->err_msg))
    {
        return 0;
    }
    CliTestRun *const run = test_run_alloc();
    if (run == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("test-runs.not-enough-memory-run"));
        return 0;
    }
    run->sink = sink;
    memor.cpy(&(MemoriaCfg){.dst = run->root,
                            .src = root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES}) + 1u});
    for (unsigned int at = 0u; at < python_count; at += 1u)
    {
        run->supplied[at] = EMBED_CALL(
            cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run, .text = s_python[at],
            .length = cellul.len(&(CatenaFinitaCfg){.src = s_python[at], .cap = CLI_POOL_BYTES}));
    }
    if (python_count > 0u)
    {
        EMBED_CALL(cli_test_runs_run_count_internal.test_shares, CliTestRunsRunCountCtx, .run = run,
                   .count = python_count, .max = args->parallel ? cli_cores_for_work() : 1u);
    }
    const unsigned int cargo_runs =
        (rust_count > 0u) ? EMBED_CALL(cli_cargo_tests_input_table.cargo_targets_free, CliCargoTestsInputCfg,
                                       .root = root, .supplied = s_rust, .count = rust_count)
                          : 0u;
    const char *const python_runner = pytest ? "pytest" : "unittest";
    char started[512];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"started\",\"run\":");
    mmgr_line_decimal(&out, run->number, 1u);
    mmgr_line_put(&out, ",\"given\":");
    mmgr_line_decimal(&out, python_count + rust_count, 1u);
    mmgr_line_put(&out, ",\"workers\":");
    mmgr_line_decimal(&out, run->shares + cargo_runs, 1u);
    // the runners: the Python one, cargo test, or the two joined by the catalog
    char runner[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea runner_line = {runner, sizeof(runner), 0ULL};
    if ((run->shares > 0u) && (cargo_runs > 0u))
    {
        cli_message_put(&(CliMessageCfg){.id = "test-runs.two-runners",
                                         .out = &runner_line,
                                         .names = (const char *const[]){"first", "second"},
                                         .values = (const char *const[]){python_runner, "cargo test"},
                                         .count = 2u});
    }
    else
    {
        mmgr_line_put(&runner_line, (run->shares == 0u) ? "cargo test" : python_runner);
    }
    mmgr_line_put(&out, ",\"runner\":");
    // Explicit cast reads the text as its bytes, the same width and sign as the quote reads
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)runner, .length = mmgr_line_finish(&runner_line));
    mmgr_line_ch(&out, '}');
    EMBED_CALL(sink.emit, CliEachJsonSizeCfg, .context = sink.context, .json = out.out, .size = out.at);
    char temporary[CLI_PATH_MAX_LEN];
    char name[96];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, "orior-tests-");
    mmgr_line_decimal(&name_line, cli_process_own(), 1u);
    mmgr_line_ch(&name_line, '-');
    mmgr_line_decimal(&name_line, EMBED_ATOMIC_ADD_64(&s_scratch, 1ULL), 1u);
    mmgr_line_finish(&name_line);
    EMBED_CALL(cli_folder_internal.temp_folder, CliFolderCtx, .folder_out = temporary);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = temporary, .relative = name, .joined = run->scratch);
    run->started = cli_clock_milliseconds();
    int going = EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = run->scratch);
    if (!going)
    {
        cli_message_put(&(CliMessageCfg){.id = "test-runs.cannot-make",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"scratch"},
                                         .values = (const char *const[]){run->scratch},
                                         .count = 1u});
        run->scratch[0] = '\0';
    }
    going = going && ((rust_count == 0u) ||
                      EMBED_CALL(cli_test_runs_run_input_internal.cargo_workers_start, CliTestRunsRunInputCtx,
                                 .run = run, .supplied = s_rust, .count = rust_count, .err_msg = args->err_msg));
    going = going && ((python_count == 0u) ||
                      EMBED_CALL(cli_test_runs_run_internal.python_workers_start, CliTestRunsRunCtx, .run = run,
                                 .python = python, .pytest = pytest, .cover = args->cover, .err_msg = args->err_msg));
    // the call stops a run that could not start each of its processes, and it ends as one that stopped
    if (!going)
    {
        cli_test_runs_stop();
    }
    run->terminator = (CliThread){test_end, run};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &run->terminator))
    {
        test_end(run);
    }
    *number = run->number;
    return going;
}
