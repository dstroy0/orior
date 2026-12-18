// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cargo_run.c: a run's Rust tests. That is the targets that the given tests reach, and a cargo test started for each on
// a thread of its own. The code reads the harness's report: each result as the harness prints it, and each failure's
// message and place. Also the first error of a build that failed
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/executables/executables.h"
#include "cargo_report.h"
#include "test_runs_internal.h"
#include "../../../../includes/command_line/cli_internal.h"

// A target that the given tests reach: its first test found, and how many tests it has. Also the tests of it that the
// run asks for, by their places among those found, and whether the run named each one
typedef struct
{
    unsigned int first;
    unsigned int total;
    unsigned int first_at;
    unsigned int count;
    int named;
} CliCargoGroup;
// the longest list of names that a run gives the harness, in characters. Past it a target runs whole, and the code
// reports only the results that the run asked for
#define CLI_CARGO_NAMES_MAX 16000ULL

static CliCargoTests s_tests;
// the run's targets, the tests asked for in their targets' order, and each test's target. That is one take of the run
// sized to the tests found, kept until the run's workers start
static char *s_run_cell;
static CliCargoGroup *s_groups;
static unsigned int *s_order;

// the run's take sized to the tests found: the targets, the order and each test's target after
EMBED_INLINE void run_cell_take(void)
{
    const unsigned long long found = s_tests.count;
    s_run_cell = g_platform_guard->temporary_buf_alloc(found * (sizeof(CliCargoGroup) + (2ULL * sizeof(unsigned int))),
                                                       g_cli_cargo_owner);
    s_groups = (CliCargoGroup *)s_run_cell;
    s_order = (unsigned int *)(s_run_cell + (found * sizeof(CliCargoGroup)));
}

// the run's take given back
EMBED_INLINE void run_cell_release(void)
{
    g_platform_guard->buf_release(s_run_cell, g_cli_cargo_owner);
    s_run_cell = NULL;
    s_groups = NULL;
    s_order = NULL;
}

typedef struct
{
    const CliCargoFound *one;
    const CliCargoFound *other;
    const char *const *supplied;
    unsigned int count;
    const char *text;
    const char *root;
    const CliTestWorker *worker;
    const char *path;
    char *out;
    CliTestWorker *worker_out;
    const char *errors;
    unsigned long long size;
    CliWords *words;
    const CliCargoTarget *target;
    CliTestRun *run;
    const CliCargoGroup *group;
    const char *cargo;
    VerbaLinea *err_msg;
} CargoRunCtx;
// whether two tests found are of one target of one manifest
EMBED_INLINE int run_same_target(const CargoRunCtx *args)
{
    const CliCargoFound *other = args->other;
    return (cellul.eq(
               &(CatenaFinitaCfg){.src = args->one->manifest, .other = other->manifest, .cap = CLI_POOL_BYTES})) &&
           (args->one->target.type == other->target.type) &&
           ((args->one->target.name == NULL) ||
            (cellul.eq(&(CatenaFinitaCfg){
                .src = args->one->target.name, .other = other->target.name, .cap = CLI_POOL_BYTES})));
}

// whether `supplied`, `count` of them, contains `text`
EMBED_INLINE int run_free(const CargoRunCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->supplied[at], .other = args->text, .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the targets that the given tests reach: their count. Each has its given tests, whether the run gives all of its
// tests, and whether the run named each one
static unsigned int run_group(const CargoRunCtx *args)
{
    const char *root = args->root;
    unsigned int count = args->count;
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = root, .tests = &s_tests);
    run_cell_take();
    if (s_run_cell == NULL)
    {
        return 0u;
    }
    unsigned int groups = 0u;
    unsigned int *const group_of = s_order + s_tests.count;
    for (unsigned int at = 0u; at < s_tests.count; at += 1u)
    {
        unsigned int group = 0u;
        while ((group < groups) &&
               !EMBED_CALL(run_same_target, CargoRunCtx, .one = &s_tests.found[s_groups[group].first],
                           .other = &s_tests.found[at]))
        {
            group += 1u;
        }
        if (group == groups)
        {
            s_groups[groups] = (CliCargoGroup){at, 0u, 0u, 0u, 1};
            groups += 1u;
        }
        group_of[at] = group;
        s_groups[group].total += 1u;
    }
    unsigned int positioned = 0u;
    unsigned int group_count = 0u;
    for (unsigned int group = 0u; group < groups; group += 1u)
    {
        CliCargoGroup made = s_groups[group];
        made.first_at = positioned;
        for (unsigned int at = 0u; at < s_tests.count; at += 1u)
        {
            const CliCargoFound *const one = &s_tests.found[at];
            const int by_file =
                EMBED_CALL(run_free, CargoRunCtx, .supplied = args->supplied, .count = count, .text = one->test.file);
            if ((group_of[at] == group) &&
                (EMBED_CALL(run_free, CargoRunCtx, .supplied = args->supplied, .count = count, .text = one->test.id) ||
                 by_file))
            {
                s_order[positioned] = at;
                positioned += 1u;
                made.named = made.named && !by_file;
            }
        }
        made.count = positioned - made.first_at;
        if (made.count > 0u)
        {
            s_groups[group_count] = made;
            group_count += 1u;
        }
    }
    return group_count;
}

unsigned int cli_cargo_targets_free(const CliCargoTestsInputCfg *args)
{
    const unsigned int groups =
        EMBED_CALL(run_group, CargoRunCtx, .root = args->root, .supplied = args->supplied, .count = args->count);
    run_cell_release();
    return groups;
}

// a path that a panic or an error writes, as a path of the tree into `out`, sized for CLI_PATH_MAX_LEN. Where the path
// is not whole, it is from the workspace's folder
EMBED_INLINE void run_tree_path(const CargoRunCtx *args)
{
    const char *path = args->path;
    char full[CLI_PATH_MAX_LEN];
    // a drive with no separator after it is no root
    const unsigned long long top = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = path);
    const int whole = (top != 0ULL) && (top != 2ULL);
    if (whole)
    {
        memor.cpy(&(MemoriaCfg){.dst = full,
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u});
    }
    else
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->worker->workspace, .relative = path,
                   .joined = full);
    }
    EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .root = args->worker->run->root, .path = full,
               .relative_out = args->out);
}

// a line of the harness's own received: the test's name and its outcome, reported where a test of the target is of that
// name
static void run_line(const CliWorkerTextSizeCfg *args)
{
    CliTestWorker *worker = args->worker;
    unsigned long long size = args->size;
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    const char *outcome = NULL;
    if (!EMBED_CALL(cli_cargo_report_line.cargo_result_line, CliCargoReportLineCfg, .line_text = args->text,
                    .size = size, .name = &name, .name_size = &name_size, .outcome = &outcome))
    {
        return;
    }
    CliTestRun *const run = worker->run;
    for (unsigned int at = worker->named; at < worker->named + worker->named_count; at += 1u)
    {
        const CliTestNamed *const test = &run->named[at];
        if ((cellul.len(&(CatenaFinitaCfg){.src = test->full, .cap = CLI_POOL_BYTES}) != name_size) ||
            (memor.cmp(&(MemoriaCfg){.src = test->full, .other = args->text + name, .bytes = name_size}) != 0))
        {
            continue;
        }
        if (EMBED_CALL(cli_test_runs_run_length_internal.test_visit, CliTestRunsRunLengthCtx, .run = run,
                       .worker_u32 = worker->index, .name = args->text + name, .length = name_size, .outcome = outcome))
        {
            EMBED_CALL(cli_test_runs_run_length_internal.test_outcome_count, CliTestRunsRunLengthCtx, .run = run,
                       .outcome = outcome);
        }
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = test->id, .outcome = outcome, .message = "", .message_size = 0ULL, .file = NULL,
                   .line_i64 = -1LL, .seconds = 0.0);
        return;
    }
}

// a failure the harness reported reported where its test is one of the target's received as failed, at the place it
// panicked
static void run_failure_emit(const CliEachNameMessagePathLineCfg *args)
{
    const char *name = args->name;
    const char *message = args->message;
    unsigned long long message_size = args->message_size;
    const char *path = args->path;
    long long line = args->line;
    CliTestWorker *const worker = (CliTestWorker *)args->context;
    CliTestRun *const run = worker->run;
    const char *const seen_outcome =
        EMBED_CALL(cli_test_runs_run_length_internal.test_seen_outcome, CliTestRunsRunLengthCtx, .run = run,
                   .worker_u32 = worker->index, .name = name, .length = args->name_size);
    for (unsigned int at = worker->named;
         (seen_outcome != NULL) &&
         (cellul.eq(&(CatenaFinitaCfg){.src = seen_outcome, .other = "failed", .cap = CLI_POOL_BYTES})) &&
         (at < worker->named + worker->named_count);
         at += 1u)
    {
        const CliTestNamed *const test = &run->named[at];
        if ((cellul.len(&(CatenaFinitaCfg){.src = test->full, .cap = CLI_POOL_BYTES}) != args->name_size) ||
            (memor.cmp(&(MemoriaCfg){.src = test->full, .other = name, .bytes = args->name_size}) != 0))
        {
            continue;
        }
        char file[CLI_PATH_MAX_LEN];
        const char *reported = test->file;
        long long reported_line = (long long)test->line;
        if (path != NULL)
        {
            EMBED_CALL(run_tree_path, CargoRunCtx, .worker = worker, .path = path, .out = file);
            reported = file;
            // a line of a panic counts from 1, and the report counts from 0
            reported_line = (line > 0LL) ? line - 1LL : 0LL;
        }
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = test->id, .outcome = "failed", .message = message, .message_size = message_size,
                   .file = reported, .line_i64 = reported_line, .seconds = 0.0);
        return;
    }
}

// a target that ran no test reports why: its build's first error fails each test given it
EMBED_INLINE void run_build_fail(const CargoRunCtx *args)
{
    CliTestWorker *worker = args->worker_out;
    unsigned long long size = args->size;
    char message[8192];
    char path[CLI_PATH_MAX_LEN];
    long long line = -1LL;
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(cli_cargo_report_size.cargo_build_error, CliCargoReportSizeCfg, .output = args->errors,
                    .size = size, .error = message, .capacity = sizeof(message), .length = &length, .path = path,
                    .line = &line))
    {
        path[0] = '\0';
        line = -1LL;
        EMBED_CALL(cli_cargo_report_size_text.cargo_last_line, CliCargoReportSizeTextCfg, .text = args->errors,
                   .size = size, .none = cli_message("cargo-run.no-tests"), .out_out = message,
                   .capacity = sizeof(message), .length = &length);
    }
    char file[CLI_PATH_MAX_LEN];
    if (path[0] != '\0')
    {
        EMBED_CALL(run_tree_path, CargoRunCtx, .worker = worker, .path = path, .out = file);
    }
    CliTestRun *const run = worker->run;
    for (unsigned int at = worker->named; at < worker->named + worker->named_count; at += 1u)
    {
        EMBED_CALL(cli_test_runs_run_length_internal.test_outcome_count, CliTestRunsRunLengthCtx, .run = run,
                   .outcome = "failed");
        const long long line_from_zero = (line > 0LL) ? line - 1LL : 0LL;
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = run->named[at].id, .outcome = "failed", .message = message, .message_size = length,
                   .file = (path[0] != '\0') ? file : NULL, .line_i64 = (path[0] != '\0') ? line_from_zero : -1LL,
                   .seconds = 0.0);
    }
    EMBED_CALL(cli_test_runs_run_text_internal.test_message_set, CliTestRunsRunTextCtx, .run = run, .text = message,
               .length = length);
}

// a cargo process read until it ends. The code reports each result as the harness prints it, and each failure as the
// process ends. It reports a build that failed for each test given the target
static void run_worker(void *context)
{
    CliTestWorker *const worker = (CliTestWorker *)context;
    EMBED_CALL(cli_test_runs_worker_line_internal.test_lines_read, CliTestRunsWorkerLineCtx, .worker = worker,
               .line_callback = run_line);
    EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_wait, CliTestRunsWorkerLineCtx, .worker = worker);
    // the report of the worker reads its files into cells, and so it takes a pass of the pool. Where the pool closed,
    // the process ends, and the worker reports nothing
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    unsigned long long errors_size = 0ULL;
    unsigned long long seen_size = 0ULL;
    const char *const errors = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                          .path = worker->errors, .size_pointer = &errors_size);
    const char *const seen = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                        .path = worker->seen, .size_pointer = &seen_size);
    EMBED_CALL(cli_cargo_report_size_out.cargo_failures_each, CliCargoReportSizeOutCfg,
               .out = (seen != NULL) ? seen : "", .size = seen_size, .each = run_failure_emit, .context = worker);
    if (!EMBED_CALL(cli_test_runs_run_length_internal.test_seen_any, CliTestRunsRunLengthCtx, .run = worker->run,
                    .worker_u32 = worker->index) &&
        !cli_test_stop())
    {
        EMBED_CALL(run_build_fail, CargoRunCtx, .worker_out = worker, .errors = (errors != NULL) ? errors : "",
                   .size = errors_size);
    }
    EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = errors,
               .size = errors_size);
    EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = seen,
               .size = seen_size);
    platform_pool_pass_left(&pass);
}

// the words that request from Cargo a target alone, put after the words
EMBED_INLINE void run_target_words(const CargoRunCtx *args)
{
    CliWords *words = args->words;
    const char *const program_word = (args->target->type == CLI_CARGO_BIN) ? "--bin" : "--test";
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
               .word_text = (args->target->type == CLI_CARGO_LIB) ? "--lib" : program_word);
    if (args->target->type != CLI_CARGO_LIB)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->target->name);
    }
}

// What one call of run_target_start works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliWords words;
    char path[CLI_PATH_TEXT];
} CliRunTargetStartCell;

// run_target_start, working in `cell`
EMBED_INLINE int run_target_start_with(const CargoRunCtx *args, CliRunTargetStartCell *cell)
{
    CliTestRun *run = args->run;
    const char *cargo = args->cargo;
    VerbaLinea *err_msg = args->err_msg;
    if (run->worker_count == CLI_TEST_WORKERS)
    {
        mmgr_line_put(err_msg, cli_message("cargo-run.no-more-processes-run"));
        return 0;
    }
    // A worker reports only the tests that the run names for it. A target whose tests pass the run's room would run
    // tests that no one hears from, and so it does not start
    if (run->named_count + args->group->count > CLI_TEST_NAMED)
    {
        mmgr_line_put(err_msg, cli_message("cargo-run.run-no-room-tests"));
        return 0;
    }
    CliTestWorker *const worker = &run->workers[run->worker_count];
    const CliCargoFound *const first = &s_tests.found[s_order[args->group->first_at]];
    char package[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    char manifest[CLI_PATH_MAX_LEN];
    const embed_word folder_size = cellul.len(&(CatenaFinitaCfg){.src = first->manifest, .cap = CLI_POOL_BYTES}) - 10u;
    VerbaLinea folder_line = {folder, sizeof(folder), 0ULL};
    mmgr_line_put_n(&folder_line, first->manifest, folder_size);
    mmgr_line_finish(&folder_line);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = run->root, .relative = folder, .joined = package);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = run->root, .relative = first->manifest, .joined = manifest);
    EMBED_CALL(cli_cargo_report.cargo_workspace_get, CliCargoReportCfg, .root = run->root, .package = package,
               .workspace = worker->workspace);
    cell->words.count = 0u;
    cell->words.used = 0u;
    cell->words.full = 0;
    const char *const head[3] = {cargo, "test", "--package"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = head[at]);
    }
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
               .word_text = first->package);
    EMBED_CALL(run_target_words, CargoRunCtx, .words = &cell->words, .target = &first->target);
    const char *const middle[5] = {"--no-fail-fast", "--color", "never", "--manifest-path", manifest};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = middle[at]);
    }
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
               .word_text = "--");
    worker->named = run->named_count;
    unsigned long long names = 0ULL;
    for (unsigned int at = 0u; at < args->group->count; at += 1u)
    {
        const CliCargoFound *const one = &s_tests.found[s_order[args->group->first_at + at]];
        run->named[run->named_count] = (CliTestNamed){
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->test.id,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->test.id, .cap = CLI_POOL_BYTES})),
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->test.file,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->test.file, .cap = CLI_POOL_BYTES})),
            one->test.line,
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->full,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->full, .cap = CLI_POOL_BYTES}))};
        run->named_count += 1u;
        names += cellul.len(&(CatenaFinitaCfg){.src = one->full, .cap = CLI_POOL_BYTES});
    }
    worker->named_count = run->named_count - worker->named;
    if ((args->group->count != args->group->total) && (names < CLI_CARGO_NAMES_MAX))
    {
        for (unsigned int at = worker->named; at < run->named_count; at += 1u)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                       .word_text = run->named[at].full);
        }
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = "--exact");
    }
    const char *const tail[3] = {"--show-output", "--color", "never"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = tail[at]);
    }
    if (args->group->named)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = "--include-ignored");
    }
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = cell->path,
               .size = sizeof(cell->path));
    const PlatformSetting settings[2] = {{"PATH", cell->path}, {"CARGO_TERM_COLOR", "never"}};
    worker->run = run;
    worker->index = run->worker_count;
    worker->cargo = 1;
    worker->pytest = 0;
    worker->seen_count = 0u;
    char name[64];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, "cargo-");
    mmgr_line_decimal(&name_line, worker->index, 1u);
    const unsigned long long stem = name_line.at;
    mmgr_line_put(&name_line, ".err");
    mmgr_line_finish(&name_line);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = run->scratch, .relative = name, .joined = worker->errors);
    name_line.at = stem;
    mmgr_line_put(&name_line, ".out");
    mmgr_line_finish(&name_line);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = run->scratch, .relative = name, .joined = worker->seen);
    const int started =
        EMBED_CALL(cli_words_err_msg_internal.spawn_as, CliWordsErrMsgCtx, .priority = PLATFORM_PRIORITY_GUEST,
                   .spawned = &worker->spawned, .words = cell->words.word_text, .folder = package, .settings = settings,
                   .count = 2u, .detached = 1, .err_msg = err_msg);
    run->worker_count += started ? 1u : 0u;
    if (!started)
    {
        return 0;
    }
    EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_start, CliTestRunsWorkerLineCtx, .worker = worker);
    worker->thread = (CliThread){run_worker, worker, PLATFORM_PRIORITY_GUEST, {0}, 0u};
    if (!EMBED_CALL(cli_thread_internal.job_start, CliThreadCtx, .thread = &worker->thread))
    {
        run_worker(worker);
    }
    return 1;
}

// the cargo test of one target started for its given tests, with the words that rust-analyzer gives an editor. A thread
// of its own reads it: 1, or 0 with why given
EMBED_INLINE int run_target_start(const CargoRunCtx *args)
{
    CliRunTargetStartCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_cargo_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = run_target_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_cargo_owner);
    return done;
}

int cli_cargo_workers_start(const CliTestRunsRunInputCtx *args)
{
    char cargo[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "rust", .name = "cargo", .path = cargo,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned int groups =
        EMBED_CALL(run_group, CargoRunCtx, .root = args->run->root, .supplied = args->supplied, .count = args->count);
    int started = 1;
    unsigned int group = 0u;
    while (started && (group < groups))
    {
        started = EMBED_CALL(run_target_start, CargoRunCtx, .run = args->run, .group = &s_groups[group], .cargo = cargo,
                             .err_msg = args->err_msg);
        group += 1u;
    }
    // each worker took its tests' names into the run. The tests found and the run's take go back once every worker
    // starts
    run_cell_release();
    CliCargoPiece *piece = s_tests.pieces;
    while (piece != NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cli_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(s_tests.found, g_cli_cargo_owner);
    s_tests = (CliCargoTests){NULL, 0u, 0u, NULL, 0ULL, 0};
    return started;
}
